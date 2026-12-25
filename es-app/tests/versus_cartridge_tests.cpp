// The C++ side of the game of a console. The rules are tested in rust/es-utils/src/versus_cartridge.rs.

#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/Versus.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

static int failures = 0;

#define CHECK(condition)                                                                 \
	do                                                                                   \
	{                                                                                    \
		if (!(condition))                                                                \
		{                                                                                \
			std::cerr << __FILE__ << ":" << __LINE__ << ": " << #condition << std::endl; \
			failures++;                                                                  \
		}                                                                                \
	} while (false)

static void testCartridge()
{
	std::string error;
	const auto versus = Versus::read(R"({"format":1,"id":"sor","mode":"coop","system":"megadrive","core":"genesis_plus_gx",
		"games":["Streets of Rage"],"cartridge":{"name":"Streets.md","size":4,"crc":"232b318c"}})",
	    error);
	CHECK(versus != nullptr);
	if (versus == nullptr)
		return;
	CHECK(versus->cartridge == "Streets.md");

	const std::string path = "versus-cartridge-" + std::to_string(getpid()) + ".bin";
	const auto check = [&](const char* content)
	{
		std::ofstream(path, std::ios::binary) << content;
		return es_versus_check(versus->get(), Utils::RustText::view(path), {}, nullptr, [](void*, const uint8_t*, size_t) {});
	};
	CHECK(check("game") == EsVersusFiles::Right);   // its name does not matter
	CHECK(check("Game") == EsVersusFiles::Different);
	CHECK(check("game two") == EsVersusFiles::Different);
	std::remove(path.c_str());
}

int main()
{
	testCartridge();
	if (failures == 0)
		std::puts("versus cartridge tests passed");
	return failures == 0 ? 0 : 1;
}
