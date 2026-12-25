// Compares XML read in Rust with pugixml, and the names and the controls of games with the C++ code of MameNames they
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest in the folder of the resources.

#include "es_rust.h"
#include "reference/MameNames.h"
#include "utils/RustText.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	void describe(const pugi::xml_node& node, std::string& out)
	{
		for (const pugi::xml_node& child : node.children())
		{
			if (child.type() != pugi::node_element)
			{
				out += std::string("'") + child.value() + "\x01";
				continue;
			}
			out += std::string("<") + child.name();
			for (const pugi::xml_attribute& attribute : child.attributes())
				out += std::string(" ") + attribute.name() + "=" + attribute.value() + "\x01";

			describe(child, out);
			out += ">";
		}
	}

	bool checkXml(const std::string& text)
	{
		pugi::xml_document document;
		const bool success = document.load_buffer(text.data(), text.size());
		std::string old;
		if (success)
			describe(document, old);

		std::string description;
		CHECK(es_xml_describe(view(text), &description, Utils::RustText::append) == success, text);
		CHECK(description == old, text);
		return success;
	}

	std::string randomText()
	{
		std::string text;
		for (size_t count = generator() % 4; count > 0; --count)
			text += pick({ "a", " ", "\r\n", "\r", "\n", "\t", "&amp;", "&lt;", "&gt;", "&quot;", "&apos;", "&#65;", "&#xe9;", "&#x1F600;", "&#0;", "&#;", "&#x;", "&#xZ;", "&#12", "&amp", "&no;", "&", "]]>", "\xC3\xA9", "\xFF", ">", "/", "=" });

		return text;
	}

	std::string randomAttributes()
	{
		std::string text;
		for (size_t count = generator() % 3; count > 0; --count)
		{
			const std::string quote = pick({ "\"", "'" });
			text += pick({ " ", " ", "\n", "\t " }) + pick({ "id", "name", "a:b", "_x-1.2" }) + pick({ "=", "=", " = " }) + quote + randomText() + pick({ "", "<", quote == "'" ? "\"" : "'" }) + quote;
		}
		return text + pick({ "", "", " " });
	}

	std::string randomElement(int depth)
	{
		const std::string name = pick({ "a", "b", "game", "\xC3\xA9", "x-1" });
		if (generator() % 4 == 0)
			return "<" + name + randomAttributes() + "/>";

		std::string text = "<" + name + randomAttributes() + ">";
		for (size_t count = generator() % 4; count > 0; --count)
			switch (generator() % 6)
			{
			case 0:
				text += "<!--" + pick({ "", "-", "<a>", " x " }) + "-->";
				break;
			case 1:
				text += "<![CDATA[" + pick({ "", "]", "<a>&amp;", "\r\n x\r" }) + "]]>";
				break;
			case 2:
				text += "<?" + pick({ "a", "a b", "xml x='1'", "x ?" }) + "?>";
				break;
			case 3:
				text += depth < 5 ? randomElement(depth + 1) : "";
				break;
			default:
				text += randomText();
				break;
			}

		return text + "</" + name + pick({ "", "", " " }) + ">";
	}

	std::string randomDocument()
	{
		std::string text = pick({ "", "\xEF\xBB\xBF" }) + pick({ "", "<?xml version=\"1.0\"?>\n", "<?xml version='1.0' encoding='latin1'?>", "<?xml encoding = \"ISO-8859-1\" ?>", "<?xml encoding='utf-8'?>", " " });
		text += pick({ "", "", "", "<!DOCTYPE a>", "<!DOCTYPE a [<!ENTITY b \">\"><!-- > -->]>", "<!DOCTYPE a [<![IGNORE[ <![ ]]> ]]> <? > ?>]>" });
		for (size_t count = 1 + generator() % 2; count > 0; --count)
			text += randomElement(0) + pick({ "", "", "\n", "text" });

		return text;
	}

	// As a file of Windows could be: only the letters of ASCII
	std::string widen(const std::string& text, size_t size, bool bigEndian)
	{
		std::string wide;
		for (const char letter : text)
		{
			std::string unit(size, '\0');
			unit[bigEndian ? size - 1 : 0] = static_cast<char>(letter & 0x7F);
			wide += unit;
		}
		return wide;
	}

	void testXml()
	{
		int right = 0;
		for (int i = 0; i < 60000; ++i)
		{
			std::string text = randomDocument();
			right += checkXml(text);
			if (i % 8 == 0)
				checkXml(widen(text, i % 16 ? 2 : 4, i % 32 < 16));

			// damaged
			for (int j = 0; j < 3; ++j)
			{
				std::string damaged = text;
				const size_t place = generator() % damaged.size();
				switch (generator() % 3)
				{
				case 0:
					damaged.resize(place);
					break;
				case 1:
					damaged.erase(place, 1);
					break;
				default:
					damaged[place] = pick({ "<", ">", "/", "!", "?", "'", "\"", "=", "&", "]", "-", " ", "a" })[0];
					break;
				}
				checkXml(damaged);
			}
		}
		CHECK(right > 50000, std::to_string(right));
	}

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	// Asks both for all the roms and games of the two files
	void compareNames(const std::string& roms, const std::string& games)
	{
		Reference::MameNames old(roms, games);
		EsArcade* arcade = es_arcade_open(view(roms), view(games), nullptr, [](void*, EsText file, EsText error)
		    { CHECK(false, Utils::RustText::text(file) + ": " + Utils::RustText::text(error)); });

		std::vector<std::string> names = { "", "unknown" };
		std::vector<std::string> systems = { "arcade", "unknown", "" };
		pugi::xml_document document;
		document.load_file(roms.c_str());
		for (const pugi::xml_node& rom : document.child("roms").children("rom"))
			names.push_back(rom.attribute("id").value());

		document.load_file(games.c_str());
		for (const pugi::xml_node& system : document.child("systems").children("system"))
		{
			systems.push_back(system.attribute("id").value());
			for (const pugi::xml_node& game : system.children("game"))
				for (const char* attribute : { "id", "name" })
					names.push_back(game.attribute(attribute).value());
		}

		const size_t step = names.size() > 5000 ? 97 : 1;   // a rom out of 97 is asked for all systems
		for (size_t i = 0; i < names.size(); ++i)
		{
			const std::string& name = names[i];
			std::string text;
			es_arcade_name(arcade, view(name), &text, Utils::RustText::append);
			CHECK(text == old.getRealName(name), name);
			text.clear();
			es_arcade_clone_of(arcade, view(name), &text, Utils::RustText::append);
			CHECK(text == old.getCloneOf(name), name);
			CHECK(es_arcade_has(arcade, view(name), ES_ARCADE_BIOS | ES_ARCADE_DEVICE) == old.isBiosOrDevice(name), name);
			CHECK(es_arcade_has(arcade, view(name), ES_ARCADE_VERTICAL) == old.isVertical(name), name);

			const std::string longName = pick({ "The ", "", "2 " }) + name + pick({ " (World, 1998)", "", " [b1]", " II" });
			for (size_t j = 0; j < (i % step == 0 ? systems.size() : 1); ++j)
				for (const std::string& game : { name, longName })
				{
					const std::string& system = systems[j];
					const bool isArcade = j == 0;
					CHECK(es_arcade_game_has(arcade, view(game), view(system), isArcade, ES_ARCADE_GUN) == old.isLightgun(game, system, isArcade), game);
					CHECK(es_arcade_game_has(arcade, view(game), view(system), isArcade, ES_ARCADE_WHEEL) == old.isWheel(game, system, isArcade), game);
					CHECK(es_arcade_game_has(arcade, view(game), view(system), isArcade, ES_ARCADE_TRACKBALL) == old.isTrackball(game, system, isArcade), game);
					CHECK(es_arcade_game_has(arcade, view(game), view(system), isArcade, ES_ARCADE_SPINNER) == old.isSpinner(game, system, isArcade), game);
				}
		}
		es_arcade_close(arcade);
	}

	void testNames(const std::string& resources)
	{
		CHECK(checkXml(readFile(resources + "/arcaderoms.xml")) && checkXml(readFile(resources + "/gamesdb.xml")), resources);
		compareNames(resources + "/arcaderoms.xml", resources + "/gamesdb.xml");

		const std::string folder = (std::filesystem::temp_directory_path() / ("es-arcade-parity-" + std::to_string(getpid()))).string();
		std::filesystem::create_directories(folder);
		for (int i = 0; i < 300; ++i)
		{
			const auto id = []() { return " id='" + pick({ "a", "b", "c", "ab", "abc", "a1", "default", "" }) + "'"; };
			std::string roms = "<roms>";
			for (size_t count = generator() % 8; count > 0; --count)
				roms += "<rom" + id() + pick({ "", " name='A &amp; b'", " name='B'", " name=''" }) + pick({ "", " cloneof='a'" }) + pick({ "", " bios='true'", " device='true'", " vert='true'", " vert='false'" }) + "/>";

			std::string games = "<systems>";
			for (const char* system : { "arcade", "nes, snes", "wii" })
			{
				games += std::string("<system id='") + system + "'>";
				for (size_t count = generator() % 8; count > 0; --count)
					games += "<game" + id() + pick({ "", " name='X'", " name='Y'" }) + ">" + pick({ "", "<gun/>", "<wheel/>" }) + pick({ "", "<trackball a='1'/>", "<spinner/>" }) + "</game>";
				games += "</system>";
			}
			std::ofstream(folder + "/roms.xml") << roms << "</roms>";
			std::ofstream(folder + "/games.xml") << games << "</systems>";
			compareNames(folder + "/roms.xml", folder + "/games.xml");
		}
		std::filesystem::remove_all(folder);
	}
}

int main(int argc, char** argv)
{
	testXml();
	testNames(argc > 1 ? argv[1] : "resources");

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
