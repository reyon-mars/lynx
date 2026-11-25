#pragma once

/*************************************************************
 *   _   _ _____ _____   _______  ______ _____ ____ _____    *
 *  | \ | | ____|_   _| | ____\ \/ / ___| ____|  _ \_   _|   *
 *  |  \| |  _|   | |   |  _|  \  / |   |  _| | |_) || |     *
 *  | |\  | |___  | |   | |___ /  \ |___| |___|  __/ | |     *
 *  |_| \_|_____| |_|   |_____/_/\_\____|_____|_|    |_|     *
 *                                                           *
 *  Network exception with an application-level message.     *
 *************************************************************/

#include <stdexcept>
#include <string>

namespace lynx::net
{
	/*
	 * Reports an exceptional network or socket operation failure.
	 *
	 * net_except derives from std::runtime_error so callers can catch
	 * detailed network failures with the existing exception interface.
	 * The supplied message is preserved as the exception description and
	 * is returned by what() for logging or diagnostics.
	 */
	class net_except : public std::runtime_error
	{
	public:
		/*
		 * Constructs a network exception from an application-level message.
		 * Passing the message to std::runtime_error stores it as the base
		 * exception description.
		 */
		explicit net_except(const std::string& message) : std::runtime_error(message)
		{
		}

		/*
		 * Constructs a network exception from a C-style message without
		 * requiring the caller to create an owning std::string.
		 */
		explicit net_except(const char* message) : std::runtime_error(message)
		{
		}
	};
} // namespace lynx::net