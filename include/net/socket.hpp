#pragma once

/********************************************************
 *          ____   ___   ____ _  _______ _____          *
 *         / ___| / _ \ / ___| |/ / ____|_   _|         *
 *         \___ \| | | | |   | ' /|  _|   | |           *
 *          ___) | |_| | |___| . \| |___  | |           *
 *         |____/ \___/ \____|_|\_\_____| |_|           *
 *                                                      *
 * socket owns an operating-system socket descriptor.   *
 * It closes the descriptor automatically and transfers *
 * ownership when moved; copying is not allowed.        *
 ********************************************************/

#include "net/socket_config.hpp"
#include "net/socket_endpoint.hpp"
#include "net/socket_error.hpp"
#include <cerrno>
#include <cstddef>
#include <expected>
#include <span>
#include <type_traits>
#include <utility>

namespace lynx::net
{
	using socket_handle = int;

	inline constexpr socket_handle invalid_socket_fd{-1};

	/*
	 * Forward declaration for the result of accept(). The complete definition
	 * owns both the accepted socket descriptor and the remote endpoint.
	 */
	struct accepted_connection;

	/*
	 * Owns a native socket descriptor and manages its lifetime.
	 *
	 * Move operations transfer ownership; copy operations are prohibited
	 * because one descriptor must never be owned by two socket objects.
	 * Destroying a socket closes its descriptor, and no operation is allowed
	 * to outlive the socket object that owns the descriptor.
	 */
	class socket
	{
	private:
		/*
		 * Stores the native descriptor owned by this object.
		 *
		 * A value of invalid_socket_fd indicates that no descriptor is owned.
		 */
		socket_handle sock_fd{invalid_socket_fd};

		/*
		 * Constructs a socket from an existing native descriptor.
		 *
		 * The private constructor establishes ownership after socket creation
		 * or after the operating system returns an accepted descriptor.
		 */
		explicit socket(int fd) noexcept : sock_fd(static_cast<socket_handle>(fd))
		{
		}

		/*
		 * Closes the currently owned descriptor, if it is valid, and replaces
		 * it with new_fd. The default argument releases ownership. This operation
		 * does not query or report close() errors because it is noexcept.
		 */
		void reset(const socket_handle new_fd = invalid_socket_fd) noexcept;

	public:
		/*
		 * Releases the native descriptor, if this object still owns one.
		 * Once destroyed, the object cannot be used again.
		 */
		~socket();

		/*
		 * Moves the native descriptor into this object and immediately
		 * invalidates the source descriptor to prevent duplicate ownership
		 * and double-close behavior.
		 */
		socket(socket&& other) noexcept : sock_fd(std::exchange(other.sock_fd, invalid_socket_fd))
		{
		}

		/*
		 * Replaces this object's descriptor with the descriptor owned by
		 * other. The existing descriptor is closed before ownership transfer,
		 * and other is left with invalid_socket_fd.
		 */
		socket& operator=(socket&& other) noexcept
		{
			if (this != &other)
			{
				reset(std::exchange(other.sock_fd, invalid_socket_fd));
			}
			return *this;
		}

		/*
		 * Creates a native socket with the configured address family,
		 * communication type, and protocol. The returned socket owns the
		 * new descriptor. On failure, the result describes the create operation
		 * and the operating-system error.
		 */
		[[nodiscard]] static std::expected<socket, socket_error> create(const socket_config& config) noexcept;

		/*
		 * Associates this socket with the supplied local endpoint.
		 * On failure, the result identifies the bind operation and includes
		 * the operating-system error.
		 */
		[[nodiscard]] std::expected<void, socket_error> bind(const endpoint& ep) noexcept;

		/*
		 * Marks the socket as passive and enables it to accept incoming
		 * connections. backlog specifies the maximum number of connections
		 * waiting to be accepted.
		 */
		[[nodiscard]] std::expected<void, socket_error> listen(int backlog = SOMAXCONN) noexcept;

		/*
		 * Waits for an incoming connection and returns the accepted socket
		 * and remote peer endpoint. On failure, the result identifies the
		 * accept operation and includes the operating-system error.
		 */
		[[nodiscard]] std::expected<accepted_connection, socket_error> accept() noexcept;

		/*
		 * Sends the supplied byte sequence and reports the number of bytes
		 * transmitted on success. On failure, the result identifies the send
		 * operation and includes the operating-system error. Partial sends are
		 * continuation events rather than a successful delivery of the full span.
		 */
		[[nodiscard]] std::expected<std::size_t, socket_error> send(std::span<const std::byte> data) noexcept;

		/*
		 * Attempts to receive bytes into the supplied buffer and reports the
		 * number of bytes received on success. This is a blocking receive
		 * operation. An empty buffer returns an invalid_argument error without
		 * calling the operating system. Interrupted calls are retried.
		 */
		[[nodiscard]] std::expected<std::size_t, socket_error> receive(std::span<std::byte> buffer) noexcept;

		/*
		 * Reports whether this object owns a descriptor with a valid
		 * operating-system descriptor value.
		 */
		[[nodiscard]] bool valid() const noexcept
		{
			return sock_fd >= 0;
		}

		[[nodiscard]] constexpr socket_handle get_socket_fd() const noexcept
		{
			return sock_fd;
		}
	};

	/*
	 * Represents a successful accept() operation.
	 *
	 * sock owns the newly accepted native descriptor, while peer contains
	 * the endpoint information of the remote connection.
	 */
	struct accepted_connection
	{
		socket sock;
		endpoint peer;
	};
	static_assert(!std::is_copy_constructible_v<socket>);
} // namespace lynx::net