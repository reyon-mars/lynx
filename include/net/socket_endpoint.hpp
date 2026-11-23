#pragma once

/***********************************************************
 *  ____   ___   ____ _  _______ _____                     *
 * / ___| / _ \ / ___| |/ / ____|_   _|                    *
 * \___ \| | | | |   | ' /|  _|   | |                      *
 *  ___) | |_| | |___| . \| |___  | |                      *
 * |____/ \___/ \____|_|\_\_____| |_|                      *
 *  _____ _   _ ____  ____   ___ ___ _   _ _____           *
 * | ____| \ | |  _ \|  _ \ / _ \_ _| \ | |_   _|          *
 * |  _| |  \| | | | | |_) | | | | ||  \| | | |            *
 * | |___| |\  | |_| |  __/| |_| | || |\  | | |            *
 * |_____|_| \_|____/|_|    \___/___|_| \_| |_|            *
 *                                                         *
 * endpoint stores an IP address and port for socket use.  *
 * It validates and converts addresses between native and  *
 * presentation forms for IPv4 and IPv6.                   *
 ***********************************************************/

#include <arpa/inet.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <netinet/in.h>
#include <span>
#include <string_view>
#include <sys/socket.h>
#include <type_traits>

namespace lynx::net
{
	/*
	 * Enumerates validation and conversion failures that endpoint
	 * operations can report.
	 */
	enum class endpoint_error : std::uint8_t
	{
		invalid_ip,
		unsupported_family,
		buffer_too_small
	};

	/*
	 * Stores a network address and transport port independently of native
	 * socket structures. The stored address supports both IPv4 and IPv6,
	 * allowing it to be converted to or formatted from native representations.
	 */
	class endpoint
	{
	public:
		/*
		 * Identifies the address family represented by an endpoint.
		 */
		enum class ip_family : std::uint8_t
		{
			none,
			ipv4,
			ipv6
		};

		/*
		 * Creates an endpoint for the requested address family by validating
		 * the text IP address and numeric port. The result contains an
		 * endpoint_error when the address family or input values are invalid.
		 */
		[[nodiscard]] static std::expected<endpoint, endpoint_error> create(ip_family family,
																			std::string_view ip,
																			const std::uint16_t port);

		/*
		 * Creates an endpoint from a native sockaddr_storage structure.
		 * len must include the actual storage size of the address, allowing
		 * the address family and binary address fields to be extracted safely.
		 */
		[[nodiscard]] static std::expected<endpoint, endpoint_error> create(const sockaddr_storage& storage,
																			socklen_t len) noexcept;

		/*
		 * Writes the endpoint to native socket-address storage and returns
		 * the exact structure length needed by socket APIs. out is populated
		 * with the matching IPv4 or IPv6 sockaddr representation.
		 */
		[[nodiscard]] socklen_t to_native(sockaddr_storage& out) const noexcept;

		/*
		 * Formats the endpoint's IP address into the caller-provided buffer.
		 * The returned string_view references out and remains valid only while
		 * the buffer remains unchanged.
		 */
		[[nodiscard]] std::string_view format_to_str(std::span<char> out) const noexcept;

	private:
		/*
		 * Constructs an endpoint from already validated address data.
		 */
		constexpr endpoint(const ip_family family,
						   const std::array<std::byte, 16>& ip,
						   const std::uint16_t port) noexcept
			: family(family), ip(ip), port(port)
		{
		}

		/*
		 * Stores the endpoint's address family.
		 */
		ip_family family{ip_family::none};

		/*
		 * Stores the binary IP address in 16-byte network representation.
		 * IPv4 addresses occupy the first four bytes.
		 */
		std::array<std::byte, 16> ip{};

		/*
		 * Stores the network endpoint's transport port.
		 */
		std::uint16_t port{};
	};

	/*
	 * Verifies that endpoint remains copyable by value with no hidden
	 * runtime lifetime or indirection requirements.
	 */
	static_assert(std::is_trivially_copyable_v<endpoint>);

} // namespace lynx::net