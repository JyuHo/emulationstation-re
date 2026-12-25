// The C++ side of the check of the files. The rules are tested in rust/es-utils/src/versus_files.rs.

#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/Versus.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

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

static void testFiles()
{
	std::string error;
	const auto versus = Versus::read(R"({"format":1,"id":"mslugx","mode":"coop","system":"arcade","core":"fbneo","games":["mslugx"],
		"files":{"250-p1.p1":"81f1f60b"},"bios":{"name":"neogeo","files":{"sfix.sfix":"c2ea0cfd"}}})",
	    error);
	CHECK(versus != nullptr);
	if (versus == nullptr)
		return;
	CHECK(Utils::RustText::text(es_versus_info(versus->get()).bios) == "neogeo");

	std::vector<std::string> absent;
	const auto check = [&](const char* game)
	{ return es_versus_check(versus->get(), Utils::RustText::view(game), Utils::RustText::view("/nowhere"), &absent, Utils::RustText::addItem); };
	CHECK(check("/nowhere/mslugx.zip") == EsVersusFiles::Damaged);
	CHECK(check("/nowhere/mslugx.7z") == EsVersusFiles::Right);
	const std::string path = "versus-tests-" + std::to_string(getpid()) + ".zip";
	std::ofstream(path, std::ios::binary) << std::string("PK\5\6", 4) + std::string(18, '\0');   // an empty archive
	CHECK(check(path.c_str()) == EsVersusFiles::Different);
	CHECK(absent == std::vector<std::string>{ "250-p1.p1" });
	std::remove(path.c_str());
}

int main()
{
	testFiles();
	if (failures == 0)
		std::puts("versus files tests passed");
	return failures == 0 ? 0 : 1;
}
