
/**********************************************************
 *  ____   ___   ____ _  _______ _____                    *
 * / ___| / _ \ / ___| |/ / ____|_   _|                   *
 * \___ \| | | | |   | ' /|  _|   | |                     *
 *  ___) | |_| | |___| . \| |___  | |                     *
 * |____/ \___/ \____|_|\_\_____| |_|                     *
 *                                                        *
 * Socket descriptor ownership and network operations.     *
 **********************************************************/

#include "net/socket.hpp"
#include "net/socket_config.hpp"
#include "net/socket_endpoint.hpp"
#include "net/socket_error.hpp"
#include <cerrno>
#include <cstddef>
#include <expected>
#include <span>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace lynx::net
{

	/*
	 * Replaces the native operating-system descriptor owned by this socket.
	 *
	 * The member sock_fd represents either a valid descriptor or
	 * invalid_socket_fd. If this socket owns a valid descriptor, reset first
	 * closes that descriptor, making the descriptor unavailable to the socket
	 * wrapper and allowing the operating-system implementation to reuse it.
	 * It then assigns new_fd, whose default at call sites is
	 * invalid_socket_fd.
	 *
	 * This function performs resource management only. It does not report
	 * close() failures and therefore has a noexcept guarantee. This behavior
	 * is appropriate for destructors, move assignment, and other cleanup
	 * paths where no error result can safely be returned. It is also important
	 * that callers do not use this socket while it has been reset to the
	 * invalid descriptor state.
	 */
	void socket::reset(const socket_handle new_fd) noexcept
	{
		if (sock_fd >= 0)
		{
			::close(sock_fd);
		}
		sock_fd = new_fd;
	}

	/*
	 * Releases the native descriptor owned by this socket as it is destroyed.
	 * The destructor delegates all descriptor cleanup to reset().
	 */
	socket::~socket()
	{
		reset();
	}

	/*
	 * Creates a native socket from the supplied socket configuration.
	 *
	 * The address family, communication type, and protocol are converted
	 * explicitly to their native integer representations and passed to the
	 * operating-system socket() function. A negative or platform-invalid
	 * descriptor means that creation failed. errno is read immediately after
	 * the call so that no intervening operation can replace it.
	 *
	 * On success, the integer descriptor is passed to the private socket
	 * constructor, which establishes exclusive RAII ownership. 
	 * On failure, the function returns a socket_error associated with
	 * socket_operation::create and the captured errno.
	 */
	std::expected<socket, socket_error> socket::create(const socket_config& config) noexcept
	{
		const auto fd{::socket(static_cast<int>(config.domain),
							   static_cast<int>(config.type),
							   static_cast<int>(config.protocol))};
		if (static_cast<socket_handle>(fd) == invalid_socket_fd)
		{
			const int error{errno};
			return make_socket_error(socket_operation::create, error);
		}
		return socket{fd};
	};

	/*
	 * Associates this socket with a local endpoint by performing bind().
	 *
	 * The endpoint is converted into the platform-native sockaddr_storage
	 * representation.
	 * A successful bind is a void result. A failure immediately captures
	 * errno and converts it into a socket_error for socket_operation::bind,
	 * preserving both the operation context and the underlying system error.
	 */
	std::expected<void, socket_error> socket::bind(const endpoint& ep) noexcept
	{
		sockaddr_storage addr{};
		const socklen_t addr_len{ep.to_native(addr)};

		if (::bind(sock_fd, reinterpret_cast<const sockaddr*>(&addr), addr_len) < 0)
		{
			const int error{errno};
			return make_socket_error(socket_operation::bind, error);
		}
		return {};
	}

	/*
	 * Changes the socket into passive listening mode.
	 *
	 * Calling listen() prepares a bound socket to accept incoming connection
	 * requests. The backlog parameter is a hint for the operating system's
	 * maximum pending-connection queue. The exact queue behavior and upper
	 * limits depend on the platform, so backlog may not be treated as an exact
	 * allocation or a limit on all connections associated with the socket.
	 *
	 * If listen() succeeds, the socket may subsequently call accept(). If it
	 * fails, errno is captured at once and returned as a socket_error with
	 * socket_operation::listen.
	 */
	std::expected<void, socket_error> socket::listen(int backlog) noexcept
	{
		if (::listen(sock_fd, backlog) < 0)
		{
			const int error{errno};
			return make_socket_error(socket_operation::listen, error);
		}
		return {};
	}

	/*
	 * Waits for and accepts the next incoming connection.
	 *
	 * accept() is a blocking operating-system call when no pending connection
	 * is available. On success, it creates a distinct native descriptor for
	 * the established connection and writes peer address information into
	 * client_addr. client_len is initialized to the storage capacity and is
	 * updated by accept() with the number of bytes written.
	 *
	 * The accepted descriptor is immediately wrapped in a socket object so
	 * ownership is acquired even if subsequent conversion or construction
	 * fails. endpoint::create() translates the native peer address and length
	 * into the library's endpoint representation. A conversion failure is
	 * reported using socket_operation::accept and the endpoint error code.
	 *
	 * On success, accepted_connection owns both the accepted socket and peer
	 * endpoint. On failure from accept() itself, errno is captured and
	 * returned through a socket_error associated with the accept operation.
	 */
	std::expected<accepted_connection, socket_error> socket::accept() noexcept
	{
		sockaddr_storage client_addr{};
		socklen_t client_len{sizeof(client_addr)};

		int client_fd{::accept(sock_fd, reinterpret_cast<sockaddr*>(&client_addr), &client_len)};

		if (client_fd == invalid_socket_fd)
		{
			const int error{errno};
			return make_socket_error(socket_operation::accept, error);
		}

		auto new_socket{socket(client_fd)};
		auto client_endpoint{endpoint::create(client_addr, client_len)};

		if (!client_endpoint)
		{
			return make_socket_error(socket_operation::accept, client_endpoint.error());
		}

		return accepted_connection{.sock{std::move(new_socket)}, .peer{std::move(*client_endpoint)}};
	}

	/*
	 * Sends as much of the supplied byte span as required to complete the send.
	 *
	 * A call to the native send() function is allowed to transmit fewer bytes
	 * than the remaining span. The function maintains total_sent and advances
	 * a subspan after every successful transfer, repeating until all bytes
	 * have been delivered or an error occurs.
	 * 
	 * If send() is interrupted by EINTR, the loop retries the remaining data
	 * rather than returning a transient failure.
	 *
	 * A valid successful result reports the exact number of bytes transmitted.
	 * A non-EINTR send failure captures errno immediately and returns a
	 * socket_error associated with socket_operation::send. Partial delivery is
	 * therefore not exposed as a successful result; callers receive no byte
	 * count on this failure path.
	 *
	 * An empty input span completes successfully with a byte count of zero
	 * and does not invoke the native send() function.
	 */
	std::expected<std::size_t, socket_error> socket::send(std::span<const std::byte> data) noexcept
	{
		std::size_t total_sent{0};

		while (total_sent < data.size())
		{
			auto remaining{data.subspan(total_sent)};

			auto sent{::send(sock_fd, remaining.data(), remaining.size(), 0)};

			if (sent < 0)
			{
				if (errno == EINTR)
				{
					continue;
				}
				const int error{errno};
				return make_socket_error(socket_operation::send, error);
			}

			total_sent += static_cast<size_t>(sent);
		}
		return std::size_t{total_sent};
	}

	/*
	 * Attempts one blocking receive operation into the supplied byte buffer.
	 *
	 * The buffer must contain at least one byte. An empty span is rejected
	 * before recv() is called and produces a socket_error with
	 * std::errc::invalid_argument and socket_operation::receive. This avoids
	 * calling the operating system with a meaningless receive region.
	 *
	 * recv() writes at most buffer.size() bytes and reports the actual count
	 * in bytes_read. For a stream socket, a result of zero means that the
	 * remote peer has performed orderly shutdown and no more bytes will arrive
	 * in the input stream.
	 *
	 * The function repeats recv() if EINTR indicates that a signal interrupted
	 * the call. This retry does not replace the original buffer or alter the
	 * receive position. Any receive failure other than EINTR captures errno
	 * immediately and returns a socket_error associated with
	 * socket_operation::receive.
	 */
	std::expected<std::size_t, socket_error> socket::receive(std::span<std::byte> buffer) noexcept
	{
		if (buffer.empty())
		{
			return std::unexpected{
				socket_error{make_error_code(std::errc::invalid_argument), socket_operation::receive}};
		}

		auto bytes_read{::recv(sock_fd, buffer.data(), buffer.size(), 0)};

		while (bytes_read < 0)
		{
			const int error{errno};

			switch (error)
			{
			case EINTR:
			{
				bytes_read = ::recv(sock_fd, buffer.data(), buffer.size(), 0);
				break;
			}
			default:
			{
				return make_socket_error(socket_operation::receive, error);
			}
			}
		}
		return std::size_t{static_cast<size_t>(bytes_read)};
	}
} // namespace lynx::net