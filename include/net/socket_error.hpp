#pragma once

/*************************************************************************
 *  ____   ___   ____ _  _______ _____   _____ ____  ____   ___  ____    *
 * / ___| / _ \ / ___| |/ / ____|_   _| | ____|  _ \|  _ \ / _ \|  _ \   *
 * \___ \| | | | |   | ' /|  _|   | |   |  _| | |_) | |_) | | | | |_) |  *
 *  ___) | |_| | |___| . \| |___  | |   | |___|  _ <|  _ <| |_| |  _ <   *
 * |____/ \___/ \____|_|\_\_____| |_|   |_____|_| \_\_| \_\\___/|_| \_\  *
 *                                                                       *
 *************************************************************************/

#include <cstdint>
#include <expected>
#include <system_error>

namespace lynx::net
{

	/*
	 * Identifies the socket operation associated with an   
	 * error.                                               
	 */
	enum class socket_operation : std::uint8_t
	{
		create,
		bind,
		listen,
		accept,
		send,
		receive
	};

	/*
	 * Describes a failed socket operation, including the  
	 * system error code and operation category.            
	 */
	struct socket_error
	{
		std::error_code code;
		socket_operation operation;
	};

	/*
	 * Creates a socket_error for a failed socket operation.
	 *
	 * error is expected to contain an errno value. It is stored as a
	 * std::error_code in the generic system category and paired with operation
	 * so callers can identify both what failed and why it failed.
	 */
	[[nodiscard]] inline std::unexpected<socket_error> make_error(socket_operation operation, int os_error_no) noexcept
	{
		return std::unexpected{socket_error{std::error_code{os_error_no, std::generic_category()}, operation}};
	}
} // namespace lynx::net