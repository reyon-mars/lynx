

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
 ***********************************************************/

#include "net/socket_endpoint.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <netinet/in.h>
#include <span>
#include <string_view>
#include <sys/socket.h>
#include <system_error>

namespace lynx::net
{
	/*
	 * Creates an endpoint from presentation-form IP text and a transport port.
	 * The text is validated for the requested address family, then converted
	 * into binary network form so it can be stored independently of native
	 * sockaddr types. The port is retained as an unsigned 16-bit value.
	 *
	 * Empty text, text that is too long for INET6_ADDRSTRLEN, unsupported
	 * address families, embedded null characters, and addresses that do not
	 * match the selected family produce endpoint_error values. Successful
	 * construction stores the requested family and the 16-byte binary address
	 * buffer.
	 */
	std::expected<endpoint, endpoint_error> endpoint::create(const ip_family family,
															 std::string_view ip_addr,
															 const std::uint16_t port) noexcept
	{
		/*
		 * Validate the source text before it is copied into native storage.
		 * INET6_ADDRSTRLEN accommodates the longest supported presentation
		 * address and includes space for the terminating null character.
		 * Requiring ip_addr.size() to be strictly less than this limit ensures
		 * that every accepted string can receive its own terminator.
		 */
		if (ip_addr.empty() || ip_addr.length() >= INET6_ADDRSTRLEN || ip_addr.find('\0') != std::string_view::npos)
		{
			return std::unexpected{endpoint_error::invalid_ip};
		}

		int native_family{};

		switch (family)
		{
		case ip_family::ipv4:
			native_family = AF_INET;
			break;

		case ip_family::ipv6:
			native_family = AF_INET6;
			break;

		default:
			return std::unexpected{endpoint_error::unsupported_family};
		}

		/*
		 * Copy the string_view into a fixed-size C-style character buffer.
		 * inet_pton does not accept a string_view and requires a valid
		 * null-terminated string. The array is initialized with null bytes
		 * first, and the explicit assignment at ip_addr.size() also guarantees
		 * a terminator immediately after the copied text.
		 */
		std::array<char, INET6_ADDRSTRLEN> ip_str{};
		std::ranges::copy(ip_addr, ip_str.begin());
		ip_str[ip_addr.size()] = '\0';

		/*
		 * Convert the presentation address into its binary network representation.
		 * AF_INET writes a 4-byte address and AF_INET6 writes a 16-byte address 
		 * into numeric_ip.
		 *
		 * A return value of 1 confirms a successful conversion. Any other
		 * return value, including 0 for an address-family mismatch or invalid
		 * text and -1 for a native conversion failure, is reported as
		 * endpoint_error::invalid_ip.
		 */

		std::array<std::byte, 16> numeric_ip{};

		if (::inet_pton(native_family, ip_str.data(), numeric_ip.data()) != 1)
		{
			return std::unexpected{endpoint_error::invalid_ip};
		}

		return endpoint{family, numeric_ip, port};
	}

	/*
	 * Creates an endpoint from a native sockaddr_storage structure and
	 * explicitly supplied address length.
	 *
	 * The structure's ss_family field determines whether it contains an
	 * IPv4 sockaddr_in or IPv6 sockaddr_in6 value. len is checked before
	 * reading the corresponding fields so incomplete structures and
	 * mismatched lengths cannot be interpreted as valid endpoints.
	 *
	 * On success, the address is copied into the portable 16-byte array,
	 * and the network-order port is converted to host byte order. Unknown
	 * address families and structures shorter than their required layout
	 * return endpoint_error values instead of a partially decoded endpoint.
	 */
	std::expected<endpoint, endpoint_error> endpoint::create(const sockaddr_storage& storage, socklen_t len) noexcept
	{
		if (len < (offsetof(sockaddr_storage, ss_family) + sizeof(storage.ss_family)) || len > sizeof(storage))
		{
			return std::unexpected{endpoint_error::invalid_address_len};
		}
		/*
		 * Initialize the portable endpoint fields before examining storage.
		 * These defaults ensure that no address, family, or port value escapes
		 * the switch statement undecoded or uninitialized.
		 */
		endpoint::ip_family family{};
		std::array<std::byte, 16> ip{};
		std::uint16_t port{};

		/*
		 * Decode storage according to its native address family. Each branch
		 * validates the supplied length, copies only the relevant native fields,
		 * and writes the portable endpoint representation.
		 */
		switch (storage.ss_family)
		{
		case AF_INET:
		{
			/*
			 * Verify that len covers the complete IPv4 sockaddr_in structure
			 * before copying storage or reading sin_addr and sin_port.
			 */
			if (len < sizeof(sockaddr_in))
			{
				return std::unexpected{endpoint_error::invalid_address_len};
			}

			family = ip_family::ipv4;

			sockaddr_in addr{};
			std::memcpy(&addr, &storage, sizeof(addr));

			/*
			 * Copy the 32-bit in_addr bytes without interpreting or changing
			 * their network-order representation. The endpoint's 16-byte buffer
			 * is intentionally retained as a fixed-size container, so an IPv4
			 * address occupies the first four bytes and the remaining bytes stay
			 * zero-initialized.
			 *
			 * Convert sin_port from network byte order to host byte order before
			 * storing it in the portable uint16_t port field.
			 */
			std::memcpy(ip.data(), &addr.sin_addr, sizeof(addr.sin_addr));

			port = ntohs(addr.sin_port);

			break;
		}

		case AF_INET6:
		{
			/*
			 * Verify that len covers the complete IPv6 sockaddr_in6 structure
			 * before copying storage or reading sin6_addr and sin6_port.
			 */
			if (len < sizeof(sockaddr_in6))
			{
				return std::unexpected{endpoint_error::invalid_address_len};
			}

			family = ip_family::ipv6;

			sockaddr_in6 addr{};
			std::memcpy(&addr, &storage, sizeof(addr));

			/*
			 * Copy all 16 bytes of sin6_addr directly into the endpoint's address
			 * buffer. IPv6 address bytes are already in the network representation
			 * required by subsequent native conversion and formatting operations.
			 *
			 * Convert sin6_port from network byte order to host byte order before
			 * storing it in the portable uint16_t port field.
			 */
			std::memcpy(ip.data(), &addr.sin6_addr, sizeof(addr.sin6_addr));

			port = ntohs(addr.sin6_port);

			break;
		}

		default:
		{
			/*
			 * sockaddr_storage families outside the supported IPv4 and IPv6
			 * branches cannot be decoded safely into this endpoint representation.
			 */
			return std::unexpected{endpoint_error::unsupported_family};
		}
		}

		return endpoint{family, ip, port};
	}

	/*
	 * Converts this portable endpoint into a native sockaddr structure.
	 *
	 * out is cleared before it is populated so every byte that is not
	 * initialized by the selected address-family branch remains at its
	 * zero-initialized value. The endpoint family determines whether the
	 * result is a native sockaddr_in or sockaddr_in6 structure.
	 *
	 * IPv4 copies the 32-bit address and converts the port to network byte
	 * order before storing it in sockaddr_in. IPv6 performs the equivalent
	 * operation for the 128-bit address and sockaddr_in6 port field. On
	 * macOS, the native sin_len or sin6_len field is set to the exact
	 * structure size.
	 *
	 * A positive return value is the size of the populated sockaddr_in or
	 * sockaddr_in6 structure. Unsupported or invalid endpoint families
	 * leave out zero-initialized and return zero.
	 */
	socklen_t endpoint::to_native(sockaddr_storage& out) const noexcept
	{
		/*
		 * Zero the destination before the family-specific branch writes a
		 * native structure over it. This prevents stale or partially set
		 * bytes from remaining in the sockaddr_storage result.
		 */
		std::memset(&out, 0, sizeof(out));

		switch (family)
		{
		case ip_family::ipv4:
		{
			/*
			 * Initialize the IPv4 structure with AF_INET, convert the endpoint
			 * port from host to network byte order, and on macOS record the
			 * complete native sockaddr_in size in sin_len.
			 */
			sockaddr_in addr{
#if defined(__APPLE__)
				.sin_len = sizeof(addr),
#endif
				.sin_family = AF_INET,
				.sin_port = htons(port),
			};

			/*
			 * Copy only the 32-bit IPv4 address. The remaining bytes in the
			 * endpoint's fixed 16-byte address buffer belong to the portable
			 * representation and are not part of sockaddr_in.
			 */
			std::memcpy(&addr.sin_addr, ip.data(), sizeof(addr.sin_addr));

			std::memcpy(&out, &addr, sizeof(addr));

			/*
			 * Return the exact native structure length for callers that use
			 * the result as a socklen_t passed to socket APIs.
			 */
			return sizeof(addr);
		}

		case ip_family::ipv6:
		{
			/*
			 * Initialize the IPv6 structure with AF_INET6, convert the endpoint
			 * port from host to network byte order, and on macOS record the
			 * complete native sockaddr_in6 size in sin6_len.
			 */
			sockaddr_in6 addr{
#if defined(__APPLE__)
				.sin6_len = sizeof(addr),
#endif
				.sin6_family = AF_INET6,
				.sin6_port = htons(port)};

			/*
			 * Copy all 16 bytes of the endpoint address into sin6_addr. The
			 * source already uses network byte order from create().
			 */
			std::memcpy(&addr.sin6_addr, ip.data(), sizeof(addr.sin6_addr));

			std::memcpy(&out, &addr, sizeof(addr));

			return sizeof(addr);
		}

		default:
			/*
			 * Unsupported families cannot be represented by a native
			 * sockaddr_in or sockaddr_in6 structure and are reported as zero.
			 */
			return 0;
		}
	}

	/*
	 * Formats this endpoint as an IP-address-and-port string in out.
	 *
	 * The result has the conventional IPv4 form "address:port" and the
	 * conventional IPv6 form "[address]:port". IPv6 brackets keep the
	 * colon-separated address unambiguous when it is followed by a port.
	 *
	 * The caller supplies the output storage as a span. The function verifies
	 * that the span is large enough for the address, separator characters,
	 * and the maximum decimal representation of the 16-bit port before any
	 * text is written. On success, it returns a string_view whose bounds
	 * cover only the formatted characters, excluding unused trailing capacity.
	 *
	 * Unsupported endpoint families, undersized buffers, native address
	 * conversion failures, and integer-formatting failures are reported
	 * through endpoint_error rather than producing a partial string.
	 */
	std::expected<std::string_view, endpoint_error> endpoint::format_to_str(std::span<char> out) const noexcept
	{

		if (out.empty())
		{
			return std::unexpected{endpoint_error::buffer_too_small};
		}

		/*
		 * Initialize family-dependent conversion and sizing fields. The base
		 * value reserves room for the port digits, while each family branch
		 * adds its address text and required separators. The IPv6 flag controls
		 * the opening and closing bracket output.
		 */
		int native_family{};
		std::size_t required_buffer_size{MAX_PORT_DIGITS};
		std::size_t ip_buffer_size{static_cast<std::size_t>(INET_ADDRSTRLEN)};
		bool is_ipv6{false};

		switch (family)
		{
		case ip_family::ipv4:
		{
			/*
			 * AF_INET selects the 32-bit address conversion path. Besides the
			 * colon separator, reserve INET_ADDRSTRLEN bytes. This includes
			 * the longest presentation-form IPv4 address and its terminator.
			 */
			native_family = AF_INET;
			required_buffer_size += (static_cast<std::size_t>(INET_ADDRSTRLEN) + 1);
			break;
		}

		case ip_family::ipv6:
		{
			/*
			 * AF_INET6 selects the 128-bit address conversion path. Reserve
			 * room for two brackets and the colon separator, plus the
			 * INET6_ADDRSTRLEN bytes that include the longest address and
			 * its terminating null.
			 */
			native_family = AF_INET6;
			required_buffer_size += (static_cast<std::size_t>(INET6_ADDRSTRLEN) + 3);
			ip_buffer_size = static_cast<std::size_t>(INET6_ADDRSTRLEN);
			is_ipv6 = true;
			break;
		}

		default:
		{
			/*
			 * No native inet_ntop conversion exists for unsupported families.
			 */
			return std::unexpected{endpoint_error::unsupported_family};
		}
		}

		/*
		 * The size check includes every required separator and address byte,
		 * not merely the text written to this point. This prevents inet_ntop,
		 * bracket formatting, or std::to_chars from overflowing out.
		 */
		if (out.size() < required_buffer_size)
		{
			return std::unexpected{endpoint_error::buffer_too_small};
		}

		char* cursor{out.data()};

		/*
		 * IPv6 starts with an opening bracket. The cursor is advanced so
		 * inet_ntop writes the address immediately after that bracket.
		 */
		if (is_ipv6)
		{
			*cursor = '[';
			cursor++;
		}

		/*
		 * inet_ntop converts the stored binary address into presentation form
		 * using the native family and the exact address buffer capacity.
		 * Failure indicates that the native conversion could not be completed.
		 */
		if (!::inet_ntop(native_family, ip.data(), cursor, static_cast<socklen_t>(ip_buffer_size)))
		{
			return std::unexpected{endpoint_error::conversion_failed};
		}

		cursor += std::strlen(cursor);

		/*
		 * Close an IPv6 bracket, then append the colon that separates the
		 * formatted address from the decimal port.
		 */
		if (is_ipv6)
		{
			*cursor = ']';
			cursor++;
		}

		*cursor = ':';
		cursor++;

		/*
		 * Format the 16-bit port with std::to_chars. The final supplied
		 * character slot is excluded as a safety boundary, although the
		 * explicit null terminator is written below after successful
		 * conversion.
		 */
		const auto [ptr, ec]{std::to_chars(cursor, out.data() + out.size() - 1, port)};

		if (ec != std::errc{})
		{
			return std::unexpected{endpoint_error::conversion_failed};
		}

		cursor = ptr;
		*cursor = '\0';

		return std::string_view{out.data(), static_cast<std::size_t>(cursor - out.data())};
	}

} // namespace lynx::net