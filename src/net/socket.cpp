
/**********************************************************
 *  ____   ___   ____ _  _______ _____                    *
 * / ___| / _ \ / ___| |/ / ____|_   _|                   *
 * \___ \| | | | |   | ' /|  _|   | |                     *
 *  ___) | |_| | |___| . \| |___  | |                     *
 * |____/ \___/ \____|_|\_\_____| |_|                     *
 *                                                        *
 * Socket descriptor implementation and operations.       *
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
#include <unistd.h>
#include <utility>

namespace lynx::net
{

	/*
	 * Replaces the owned descriptor with "new_fd", closing the 
	 * previous descriptor if it is valid.                         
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
	 * Closes the owned descriptor through RAII cleanup.    
	 * Move operations invalidate the source descriptor.    
	 */
	socket::~socket()
	{
		reset();
	}

	/*
	 * Creates a socket using the supplied configuration.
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
	 * Converts the address to native form and binds the     
	 * socket to that local endpoint.                        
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
	 * Switches the socket into passive listening mode.      
	 * Backlog controls the pending connection queue size.   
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
	 * Blocks until an incoming connection arrives, then    
	 * creates a socket that owns the accepted descriptor.  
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

	/********************************************************
	 * Sends all remaining bytes in a loop. Interrupted      *
	 * writes are retried; other failures return an error.   *
	 ********************************************************/
	std::expected<std::size_t, socket_error> socket::send(std::span<const std::byte> data) noexcept
	{
		std::size_t total_sent{0};

		while (total_sent < data.size())
		{
			auto remaining{data.subspan(total_sent)};

			auto sent{::send(sock_fd, remaining.data(), remaining.size(), MSG_NOSIGNAL)};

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

	/********************************************************
	 * Performs one blocking receive operation. An empty     *
	 * buffer returns zero without calling the OS.           *
	 ********************************************************/
	std::expected<std::size_t, socket_error> socket::receive(std::span<std::byte> buffer) noexcept
	{
		if (buffer.empty())
		{
			return std::size_t{0};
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