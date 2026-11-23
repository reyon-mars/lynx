#include "net/socket_endpoint.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <netinet/in.h>
#include <string_view>
#include <sys/socket.h>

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

namespace lynx::net
{
	/*
	 * Creates an endpoint from a textual IP address and port.
	 * The IP address must fit the supported text buffer and must match
	 * the selected IPv4 or IPv6 address family. Unsupported families and
	 * syntactically invalid addresses return their corresponding error.
	 */
	std::expected<endpoint, endpoint_error> endpoint::create(const ip_family family,
															 std::string_view ip,
															 const uint16_t port)
	{
		/*
		 * Reject empty addresses and strings that cannot fit in the
		 * native presentation buffer, including room for a null terminator.
		 */
		if (ip.empty() || ip.length() >= INET6_ADDRSTRLEN)
		{
			return std::unexpected{endpoint_error::invalid_ip};
		}

		/*
		 * Copy the textual address into a null-terminated native buffer
		 * because inet_pton expects a C-style string.
		 */
		std::array<char, INET6_ADDRSTRLEN> ip_str{};
		std::ranges::copy(ip, ip_str.begin());
		ip_str[ip.size()] = '\0';

		std::array<std::byte, 16> numeric_ip{};

		int native_family{};

		/*
		 * Translate the portable address family into its native socket constant.
		 */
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
		 * Convert the presentation-form address to binary network form.
		 * A result other than one means the text is not valid for native_family.
		 */
		if (::inet_pton(native_family, ip_str.data(), numeric_ip.data()) != 1)
		{
			return std::unexpected{endpoint_error::invalid_ip};
		}

		return endpoint{family, numeric_ip, port};
	}

    

} // namespace lynx::net