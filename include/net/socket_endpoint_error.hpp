#pragma once

/***********************************************************************************************************************
 *  ____   ___   ____ _  _______ _____   _____ _   _ ____  ____   ___ ___ _   _ _____   _____ ____  ____   ___  ____   *
 * / ___| / _ \ / ___| |/ / ____|_   _| | ____| \ | |  _ \|  _ \ / _ \_ _| \ | |_   _| | ____|  _ \|  _ \ / _ \|  _ \  *
 * \___ \| | | | |   | ' /|  _|   | |   |  _| |  \| | | | | |_) | | | | ||  \| | | |   |  _| | |_) | |_) | | | | |_) | *
 *  ___) | |_| | |___| . \| |___  | |   | |___| |\  | |_| |  __/| |_| | || |\  | | |   | |___|  _ <|  _ <| |_| |  _ <  *
 * |____/ \___/ \____|_|\_\_____| |_|   |_____|_| \_|____/|_|    \___/___|_| \_| |_|   |_____|_| \_\_| \_\\___/|_| \_\ *
 *                                                                                                                     *
 ***********************************************************************************************************************/

#include <cstdint>
#include <string>
#include <system_error>
#include <type_traits>

namespace lynx::net
{
	/*
	 * Identifies outcomes from endpoint validation and conversion operations.
	 *
	 * success: indicates no error. 
     * invalid_ip: identifies invalid or family-mismatched IP text.
     * invalid_address_len: identifies a native address length that cannot be read safely.
     * unsupported_family: identifies a family other than IPv4 or IPv6.
     * buffer_too_small: identifies insufficient caller-provided output storage.
	 * conversion_failed: identifies a failed native or textual conversion.
	 * These values can be represented as std::error_code using the
	 * endpoint error category.
	 */
	enum class endpoint_error : std::uint8_t
	{
		success,
		invalid_ip,
		invalid_address_len,
		unsupported_family,
		buffer_too_small,
		conversion_failed,
	};

	/*
	 * Provides the standard-library error category for endpoint_error values.
	 * The category has the stable name "lynx.net.endpoint"
     * The message()function maps each recognized value to a human-readable 
     * description and returns a fallback description for unrecognized integer 
     * values.
	 */
	class endpoint_category_impl final : public std::error_category
	{
	public:
		const char* name() const noexcept override
		{
			return "lynx.net.endpoint";
		}
		std::string message(int value) const override
		{
			switch (static_cast<endpoint_error>(value))
			{
			case endpoint_error::success:
				return "Success";
			case endpoint_error::invalid_ip:
				return "invalid IP address text";
			case endpoint_error::invalid_address_len:
				return "invalid address length";
			case endpoint_error::unsupported_family:
				return "unsupported address family";
			case endpoint_error::buffer_too_small:
				return "output buffer too small";
			case endpoint_error::conversion_failed:
				return "address conversion failed";
			}
			return "unknown endpoint error";
		}
	};

	/*
	 * Returns the process-wide error category used when constructing
	 * std::error_code values from endpoint_error.
	 */
	inline const std::error_category& endpoint_category() noexcept
	{
		static const endpoint_category_impl instance{};
		return instance;
	}

	/*
	 * Converts an endpoint_error value into a std::error_code associated
	 * with endpoint_category().
	 */
	[[nodiscard]] inline std::error_code make_error_code(endpoint_error error) noexcept
	{
		return std::error_code{static_cast<int>(error), endpoint_category()};
	}

} // namespace lynx::net

namespace std
{
	/*
	 * Enables implicit std::error_code construction from endpoint_error using
	 * the lynx::net endpoint error category.
	 */
	template <>
	struct is_error_code_enum<lynx::net::endpoint_error> : true_type
	{
	};
} // namespace std