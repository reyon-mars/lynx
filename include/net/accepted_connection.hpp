#pragma once

#include "net/socket_endpoint.hpp"

namespace lynx::net
{
	class socket;

	struct accepted_connection
	{
		socket sock;
		endpoint peer;
	};
} // namespace lynx::net