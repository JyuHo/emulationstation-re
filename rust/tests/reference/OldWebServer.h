#pragma once

// The C++ code of the web server that was ported to Rust: the file manager, the home page and the files of the resources.
// Its connections were the ones of httplib.

#include "resources/ResourceManager.h"

#include <string>

namespace httplib
{
	class Server;
}

namespace OldWebServer
{
	extern std::string rootFolder;   // of the file manager

	ResourceData resourceFile(const std::string& path);   // given by the test
	void registerRoutes(httplib::Server& server);
}   // namespace OldWebServer
