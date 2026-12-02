#pragma once

/*************************************************************
 *  _   _ _____ _____ ____    _______   ______  _____ ____   *
 * | | | |_   _|_   _|  _ \  |_   _\ \ / /  _ \| ____/ ___|  *
 * | |_| | | |   | | | |_) |   | |  \ V /| |_) |  _| \___ \  *
 * |  _  | | |   | | |  __/    | |   | | |  __/| |___ ___) | *
 * |_| |_| |_|   |_| |_|       |_|   |_| |_|   |_____|____/  *
 *                                                           *
 *     Shared types for HTTP request and response data.      *
 *************************************************************/

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace lynx::http
{

	inline constexpr std::string_view crlf{"\r\n"};

	enum class method : std::uint8_t
	{
		INVALID,
		GET,
		HEAD,
		POST,
		PUT,
		DELETE,
		OPTIONS,
	};

	

	constexpr bool is_valid_method(http::method mthd)
	{
		switch (mthd)
		{
		case method::GET:
		case method::HEAD:
		case method::POST:
		case method::PUT:
		case method::DELETE:
		case method::OPTIONS:
			return true;

		case method::INVALID:
			return false;
		}
		return false;
	}
	inline constexpr std::array<std::string_view, 7> method_strings{
		"INVALID",
		"GET",
		"HEAD",
		"POST",
		"PUT",
		"DELETE",
		"OPTIONS",
	};

	[[nodiscard]] constexpr std::string_view method_str(method method_) noexcept
	{

		return method_strings[static_cast<std::size_t>(method_)];
	}

	enum class version : std::uint8_t
	{
		invalid,
		http_1_0,
		http_1_1,
	};

	inline constexpr std::array<std::string_view, 3> version_strings{
		"INVALID",
		"HTTP/1.0",
		"HTTP/1.1",
	};

	[[nodiscard]] constexpr std::string_view version_str(version vers) noexcept
	{
		return version_strings[static_cast<std::size_t>(vers)];
	}

	struct request_line
	{
		http::method http_method{};
		std::string_view req_target{};
		http::version http_version{};
	};

	struct status_line
	{
		http::version http_version{};
		std::uint16_t resp_status_code{};
		std::string_view resp_reason_phrase{};
	};

	struct header_field
	{
		std::string_view name{};
		std::string_view value{};
	};

	using headers_view = std::span<const http::header_field>;

	using body_view = std::span<const std::byte>;

} // namespace lynx::http