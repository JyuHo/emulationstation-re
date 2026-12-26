// The C++ side of the matches. The rules are tested in rust/es-utils/src/versus*.rs.

#include "es_rust.h"
#include "versus/VersusMatch.h"

#include <cstdio>
#include <iostream>
#include <string>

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

static const char* const DEFINITION = R"({"format":1,"id":"kof98","name":"KOF","system":"arcade","core":"fbneo",
	"games":["kof98","kof98h"],"wins":[{"address":"a868","space":"ram"},{"address":"a869","space":"ram"}],"target":3,
	"humans":[{"address":"fdb7","space":"ram","value":1},{"address":"fdb6","space":"ram","value":1}]})";

static void testDefinition()
{
	std::string error;
	const auto versus = Versus::read(DEFINITION, error);
	CHECK(versus != nullptr && error.empty());
	if (versus == nullptr)
		return;
	CHECK(versus->id == "kof98" && versus->name == "KOF" && versus->system == "arcade" && versus->core == "fbneo" && !versus->isCoop);
	CHECK((versus->games() == std::vector<std::string>{ "kof98", "kof98h" }));

	const auto coop = Versus::read(R"({"format":1,"id":"mslugx","mode":"coop","system":"arcade","core":"fbneo","games":["mslugx"]})", error);
	CHECK(coop != nullptr && coop->isCoop);

	CHECK(Versus::read("{}", error) == nullptr);
	CHECK(!error.empty());
}

static void testCode()
{
	const auto code = VersusCode::read(" 7k3f 9qmt");
	CHECK(code && code->text == "7K3F-9QMT" && code->password == "7K3F9QMT");
	CHECK(!VersusCode::read("7K3F"));
	const auto created = VersusCode::create();
	const auto same = created ? VersusCode::read(created->text) : std::nullopt;
	CHECK(created && same && same->password == created->password);
}

static void testHostName()
{
	const std::string code = "7K3F-9QMT";
	std::string name;
	es_versus_host_name({ reinterpret_cast<const uint8_t*>("Ken"), 3 }, { reinterpret_cast<const uint8_t*>(code.data()), code.size() }, { 0x0a2b, 0xfffe },
	    &name, [](void* out, const uint8_t* data, size_t length) noexcept
	    { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); });
	CHECK(name == "Ken #7K3F0a2bfffe");
}

static void testRelay()
{
	CHECK(readVersusRelay("status=OK\ntunnel_addr=europe-west1.relay.retroarch.com\ntunnel_port=55435\n") == "europe-west1.relay.retroarch.com|55435");
	CHECK(readVersusRelay("status=ERROR\n").empty());
	CHECK(readVersusRelay("tunnel_addr=a\"b\ntunnel_port=55435\n").empty());
	CHECK(readVersusRelay("tunnel_addr=a.org\ntunnel_port=x\n").empty());
}

int main()
{
	testRelay();
	testDefinition();
	testCode();
	testHostName();
	if (failures == 0)
		std::puts("versus tests passed");
	return failures == 0 ? 0 : 1;
}
