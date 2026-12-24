// Compares the rules for the BIOS files, the saves and the play sessions of RomM with the C++ code they replaced
// (reference/), on made-up data. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/RommSaves.h"
#include "romm/RommBiosData.h"
#include "utils/RustTexts.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

// What the tested code needs from the rest of ES
namespace Utils::FileSystem
{
	std::string getExtension(const std::string& path, bool withPoint)
	{
		const size_t dot = path.find_last_of('.');
		return dot == std::string::npos ? "" : path.substr(dot + (withPoint ? 0 : 1));
	}
}   // namespace Utils::FileSystem

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::texts;
	using Utils::RustText::view;
	using Utils::RustText::views;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string joined(size_t most, std::initializer_list<const char*> list)
	{
		std::string result;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			result += pick(list);
		return result;
	}

	std::string md5()
	{
		return pick({ "0123456789abcdef0123456789abcdef", "0123456789ABCDEF0123456789ABCDEF", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "AAaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "aaaa", "gggggggggggggggggggggggggggggggg", "" });
	}

	std::string biosLine()
	{
		if (generator() % 4 == 0)
			return pick({ "> snes", "> nes", " >  nes", "> ", ">", "> two words ", "", "No missing bios" });
		std::string line = pick({ "MISSING ", "MISSING ", "MISSING ", "UNTESTED ", "  MISSING  ", "\tMISSING ", "" });
		line += generator() % 3 == 0 ? pick({ "-", "- -", "or" }) : md5();
		while (generator() % 3 == 0)
			line += pick({ " or ", " or ", "  or ", " ", " or or " }) + md5();
		return line + joined(3, { " bios/a.bin", " a", " ", "  b.ROM", " or", "\r" });
	}

	std::string describe(const std::vector<Romm::MissingBios>& files)
	{
		std::string result;
		for (const auto& file : files)
		{
			result += file.system + "|" + file.path;
			for (const std::string& sum : file.md5s)
				result += "|" + sum;
			result += "\n";
		}
		return result;
	}

	size_t compareBios()
	{
		std::vector<std::string> lines(generator() % 12);
		for (std::string& line : lines)
			line = biosLine();
		const auto missing = Romm::parseBiosReport(lines);
		CHECK(describe(missing) == describe(old_romm::parseBiosReport(lines)), describe(missing));

		std::vector<Romm::FirmwareRecord> files(generator() % 6);
		for (auto& file : files)
		{
			file.system = pick({ "snes", "nes", "two words", "" });
			file.fileName = pick({ "a.bin", "A.BIN", "b.rom", "a", "b.rom or", "" });
			file.md5 = md5();
		}
		size_t found = 0;
		for (const auto& file : missing)
		{
			const auto* match = Romm::matchFirmware(file, files);
			CHECK(match == old_romm::matchFirmware(file, files), describe({ file }));
			found += match != nullptr ? 1 : 0;
		}
		return found;
	}

	void compareRules()
	{
		for (const char* emulator : { "libretro", "retroarch", "melonds", "mame", "dolphin", "", "libretro2" })
		{
			old_romm::SaveRule expected{ "", "", {}, false };
			for (const auto& rule : old_romm::saveRules())
				if (std::string(rule.emulator) == emulator)
					expected = rule;
			std::string folder;
			std::string description;
			const auto set = [](void* out, const EsRommSaveRule* rule) noexcept
			{
				auto& result = *static_cast<std::string*>(out);
				result = text(rule->folder) + (rule->isFolder ? "/" : "");
				for (const std::string& extension : texts(rule->extensions))
					result += "|" + extension;
			};
			es_romm_save_rule(view(emulator), view("snes"), &description, set);
			std::string old = std::string(expected.folder) == "{{system}}" ? "snes" : expected.folder;
			old += expected.folderSave ? "/" : "";
			for (const std::string& extension : expected.extensions)
				old += "|" + extension;
			CHECK(description == old, emulator);
		}
		for (const char* core : { "genesisplusgx", "genesisplusgx-wide", "mupen64plus-next", "pce", "pce_fast", "pcfx", "vb", "beetle-saturn", "mame078plus", "imame4all", "fbalpha", "pocketsnes", "snes9x_next", "vba-m", "bsnes_hd", "snes9x", "" })
			CHECK(text(es_romm_core_name(view(core))) == old_romm::libretroCoreName(core), core);
	}

	void compareStateName()
	{
		const std::string pattern = joined(5, { "{{romfilename}}", "{{slot}}", "{{slot0}}", "{{slot00}}", "{{slot2d}}", ".state", "_", "{{other}}", "{" });
		const std::string game = pick({ "Game", "Game (USA).sfc", "\xC3\xA9", "{{slot0}}", "" });
		const std::string slot = pick({ "0", "1", "9", "10", "123", "", "auto", "-1" });
		std::string name;
		es_romm_state_name(view(pattern), view(game), view(slot), &name, append);
		CHECK(name == old_romm::slotText(pattern, game, slot), pattern + " " + game + " " + slot);
	}

	size_t compareSaveName()
	{
		const std::string stem = pick({ "Game", "Game...", "a b", "\xC3\xA9" });
		std::vector<std::string> extensions = { ".srm", ".sav", ".rtc" };
		extensions.resize(generator() % 4);
		const bool isFolder = generator() % 2 == 0;
		const std::string name = joined(5, { "a", "Game", "/", "..", "../", ".srm", ".SRM", ".sav", ".rtc", ".zip", "\\", ".", "\xC3\x89" });
		const std::vector<EsText> items = views(extensions);
		const EsRommSave save{ view(stem), { items.data(), items.size() }, isFolder };

		std::string single;
		es_romm_save_name(&save, view(name), false, &single, append);
		CHECK(single == old_romm::singleName(stem, extensions, isFolder, name), name);

		std::string member;
		es_romm_save_name(&save, view(name), true, &member, append);
		const std::string old = old_romm::memberName(stem, extensions, isFolder, name);
		if (!old.empty())
			CHECK(member == old, name);
		else if (isFolder)
			// a name with ".." in it was left out, even if it did not leave the folder
			CHECK(member.empty() || (member == name && name.find("..") != std::string::npos && ("/" + name + "/").find("/../") == std::string::npos && name[0] != '/' && name.find('\\') == std::string::npos), name);
		else
			// the file has the name of the game, so the name in the archive does not matter
			CHECK(member.empty() || member.starts_with(stem + "."), name);
		return old.empty() ? 0 : 1;
	}

	void compareArchive(const std::string& folder)
	{
		std::vector<std::pair<std::string, std::string>> members;
		std::vector<EsText> names;
		std::vector<EsText> paths;
		for (size_t count = generator() % 6; count > 0; --count)
		{
			const std::string path = folder + "/" + std::to_string(count);
			std::string data(generator() % 3000, 'x');
			for (char& byte : data)
				byte = static_cast<char>(generator());
			std::ofstream(path, std::ios::binary) << data;
			members.emplace_back(joined(3, { "a", "b/", ".srm", "\xC3\xA9" }), path);
		}
		for (const auto& [name, path] : members)
		{
			names.push_back(view(name));
			paths.push_back(view(path));
		}
		std::string archive;
		std::string old;
		CHECK(es_romm_save_pack({ names.data(), names.size() }, { paths.data(), paths.size() }, &archive, append), "an archive");
		CHECK(old_romm::writeZip(members, old) && archive == old, "an archive");
	}

	void testUnreadableFile(const std::string& folder)
	{
		const std::string path = folder + "/missing";
		const EsText name = view("a");
		const EsText file = view(path);
		std::string archive;
		CHECK(!es_romm_save_pack({ &name, 1 }, { &file, 1 }, &archive, append) && archive.empty(), path);
	}

	size_t compareSessions()
	{
		std::string file;
		for (size_t count = generator() % 6; count > 0; --count)
		{
			const long long start = static_cast<long long>(generator() % 5000000000ULL) - 100000000;
			file += pick({ "", "", " ", "x", "-", "+" }) + std::to_string(generator() % 50) + pick({ " ", " ", "\t", "  ", "", "," }) + std::to_string(start) + " " + std::to_string(start + static_cast<long long>(generator() % 100000) - 1000) + pick({ "\n", "\n", " 5\n", "\r\n", "x\n", "\n\n" });
		}
		std::vector<EsRommSession> sessions;
		const auto add = [](void* out, const EsRommSession* session) noexcept
		{ static_cast<std::vector<EsRommSession>*>(out)->push_back(*session); };
		es_romm_sessions_read(view(file), &sessions, add);

		const std::vector<old_romm::Session> old = old_romm::readSessions(file);
		std::string text;
		for (const auto& session : old)
			text += std::to_string(session.romId) + " " + std::to_string(session.start) + " " + std::to_string(session.end) + "\n";
		std::string written;
		es_romm_sessions_write({ sessions.data(), sessions.size() }, false, &written, append);
		CHECK(written == text, file);

		std::string request;
		es_romm_sessions_write({ sessions.data(), sessions.size() }, true, &request, append);
		CHECK(request == old_romm::sessionsBody(old), request);
		return old.size();
	}
}   // namespace

int main()
{
	std::string folder = (std::filesystem::temp_directory_path() / "es-romm-saves-XXXXXX").string();
	if (mkdtemp(folder.data()) == nullptr)
		return 1;

	compareRules();
	size_t firmware = 0;
	size_t names = 0;
	size_t sessions = 0;
	for (int i = 0; i < 20000; ++i)
	{
		firmware += compareBios();
		compareStateName();
		names += compareSaveName();
		sessions += compareSessions();
	}
	for (int i = 0; i < 1000; ++i)
		compareArchive(folder);
	testUnreadableFile(folder);
	std::filesystem::remove_all(folder);

	CHECK(firmware > 1000 && names > 1000 && sessions > 10000, "too few right cases");
	std::printf("%zu BIOS files found, %zu names of saves, %zu sessions\n", firmware, names, sessions);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
