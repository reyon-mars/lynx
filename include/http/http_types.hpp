#pragma once

/*************************************************************
 *  _   _ _____ _____ ____    _______   ______  _____ ____   *
 * | | | |_   _|_   _|  _ \  |_   _\ \ / /  _ \| ____/ ___|  *
 * | |_| | | |   | | | |_) |   | |  \ V /| |_) |  _| \___ \  *
 * |  _  | | |   | | |  __/    | |   | | |  __/| |___ ___) | *
 * |_| |_| |_|   |_| |_|       |_|   |_| |_|   |_____|____/  *
 *                                                           *
 * Shared enumerations and structures for HTTP message data. *
 *************************************************************/

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace lynx::http
{

	/*
	 * Separates HTTP/1.x message-line fields and header lines.
	 *
	 * This two-character sequence consists of a carriage return followed by a
	 * line feed. It is also used between the header section and message body.
	 */
	constexpr std::string_view CRLF{"\r\n"};

	/*
	 * Identifies the HTTP method in a request.
	 *
	 * UNKNOWN represents an absent, unsupported, or not-yet-parsed method.
	 * The remaining enumerators correspond to the method names supported by
	 * the parser and message model.
	 */
	enum class method : std::uint8_t
	{
		UNKNOWN,
		GET,
		HEAD,
		POST,
		PUT,
		DELETE,
		CONNECT,
		OPTIONS,
		TRACE,
		PATCH,
		QUERY,
	};

	/*
	 * Contains the number of method enumerators.
	 *
	 * This value also determines the size of the lookup table in method_str().
	 * It must be updated whenever method is extended or reordered.
	 */
	constexpr std::size_t method_type_count{11};

	/*
	 * Returns the textual, wire-format name for a method.
	 *
	 * The returned string view refers to static storage and performs no
	 * allocation. The caller must provide a value within the declared method
	 * range; passing an out-of-range value is undefined array access.
	 */
	[[nodiscard]] constexpr std::string_view method_str(method method_) noexcept
	{
		static const std::array<std::string_view, method_type_count> method_strings{"UNKNOWN",
																					"GET",
																					"HEAD",
																					"POST",
																					"PUT",
																					"DELETE",
																					"CONNECT",
																					"OPTIONS",
																					"TRACE",
																					"PATCH",
																					"QUERY"};
		return method_strings[static_cast<std::size_t>(method_)];
	}

	/*
	 * Identifies an HTTP protocol version.
	 *
	 * invalid represents an unknown or not-yet-parsed version. The remaining
	 * enumerators cover HTTP/0.9 through HTTP/3.0.
	 */
	enum class version : std::uint8_t
	{
		invalid,
		http_0_9,
		http_1_0,
		http_1_1,
		http_2,
		http_3,
	};

	/*
	 * Contains the number of version enumerators.
	 *
	 * This value determines the size of the lookup table in version_str().
	 * It must be updated whenever version is extended or reordered.
	 */
	constexpr std::size_t version_type_count{6};

	/*
	 * Returns the textual, wire-format name for a protocol version.
	 *
	 * The returned string view refers to static storage and performs no
	 * allocation. The caller must provide a value within the declared version
	 * range; passing an out-of-range value is undefined array access.
	 */
	[[nodiscard]] constexpr std::string_view version_str(version version_) noexcept
	{
		static const std::array<std::string_view, version_type_count> version_strings{"INVALID",
																					  "HTTP/0.9",
																					  "HTTP/1.0",
																					  "HTTP/1.1",
																					  "HTTP/2.0",
																					  "HTTP/3.0"};
		return version_strings[static_cast<std::size_t>(version_)];
	}

	/*
	 * Holds the fields from an HTTP request line.
	 *
	 * uri_ is a non-owning view of the request target. It remains valid only
	 * while the underlying text remains alive. Default construction leaves
	 * method_ and version_ at their first enumerator values and uri_ empty.
	 */
	struct request_line
	{
		http::method method_{};
		std::string_view uri_{};
		http::version version_{};
	};

	/*
	 * Holds the fields from an HTTP response status line.
	 *
	 * reason_phrase_ is a non-owning view of the associated status phrase.
	 * Default construction leaves version_ invalid and status_code_ at zero;
	 * reason_phrase_ does not refer to backing storage until initialized.
	 */
	struct status_line
	{
		http::version version_{};
		std::uint16_t status_code_{};
		std::string_view reason_phrase_{};
	};

	/*
	 * Stores HTTP header names and values as parallel view sequences.
	 *
	 * The name_ and value_ elements at the same index form one header pair.
	 * All views are non-owning, so the backing text must remain alive while
	 * the vectors are in use. The vectors do not imply any ordering policy.
	 */
	struct headers
	{
		std::vector<std::string_view> name_{};
		std::vector<std::string_view> value_{};
	};

	/*
	 * Provides non-owning binary storage for an HTTP message body.
	 *
	 * std::span<std::byte> preserves byte-oriented access without interpreting
	 * body contents as text or allocating or owning memory.
	 */
	using http_body = std::span<std::byte>;

} // namespace lynx::http