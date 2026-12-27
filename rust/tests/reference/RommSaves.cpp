// The C++ code that es-utils/src/romm_saves.rs and romm_sessions.rs replaced: the parts of RommSaveLayout,
// RommSaveLayoutZip and RommPlaySessions that do not touch the disk or the network.
#include "reference/RommSaves.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>

namespace old_romm
{
	const std::vector<SaveRule>& saveRules()
	{
		static const std::vector<SaveRule> rules = {
			// RetroArch: /userdata/saves/<system>
			{ "libretro", "{{system}}", { ".srm", ".sav", ".rtc", ".dsv", ".eep", ".sra", ".fla", ".mpk", ".mcr", ".brm", ".bkr", ".bcr" }, false },
			{ "retroarch", "{{system}}", { ".srm", ".sav", ".rtc", ".dsv", ".eep", ".sra", ".fla", ".mpk", ".mcr", ".brm", ".bkr", ".bcr" }, false },
			{ "melonds", "nds", { ".sav" }, false },
			{ "mame", "mame/nvram", {}, true },
		};

		return rules;
	}

	std::string slotText(const std::string& pattern, const std::string& romName, const std::string& slot)
	{
		int n = Utils::String::toInteger(slot);
		std::string text = Utils::String::replace(pattern, "{{romfilename}}", romName);
		text = Utils::String::replace(text, "{{slot}}", n == 0 ? "" : std::to_string(n));
		text = Utils::String::replace(text, "{{slot0}}", std::to_string(n));
		text = Utils::String::replace(text, "{{slot00}}", Utils::String::padLeft(std::to_string(n), 2, '0'));
		text = Utils::String::replace(text, "{{slot2d}}", Utils::String::padLeft(std::to_string(n), 2, '0'));
		return text;
	}

	std::string libretroCoreName(const std::string& core)
	{
		// Batocera's renamed cores (other builds such as genesisplusgx-wide keep their name)
		static const std::map<std::string, std::string> renamed = {
			{ "genesisplusgx", "genesis_plus_gx" },
			{ "mupen64plus-next", "mupen64plus_next" },
			{ "pce", "mednafen_pce" },
			{ "pce_fast", "mednafen_pce_fast" },
			{ "pcfx", "mednafen_pcfx" },
			{ "vb", "mednafen_vb" },
			{ "beetle-saturn", "mednafen_saturn_hw" },
			{ "mame078plus", "mame2003_plus" },
			{ "imame4all", "mame2000" },
			{ "fbalpha", "fbalpha2012" },
			{ "pocketsnes", "snes9x2002" },
			{ "snes9x_next", "snes9x2010" },
			{ "vba-m", "vbam" },
			{ "bsnes_hd", "bsnes_hd_beta" },
		};

		auto it = renamed.find(core);
		return it == renamed.cend() ? core : it->second;
	}

	static std::string readBinaryFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		std::ostringstream data;
		data << file.rdbuf();
		return data.str();
	}

	static void put16(std::string& s, unsigned v)
	{
		s += (char)(v & 0xFF);          // NOLINT(bugprone-signed-bitwise)
		s += (char)((v >> 8) & 0xFF);   // NOLINT(bugprone-signed-bitwise)
	}
	static void put32(std::string& s, unsigned v)
	{
		put16(s, v & 0xFFFF);           // NOLINT(bugprone-signed-bitwise)
		put16(s, (v >> 16) & 0xFFFF);   // NOLINT(bugprone-signed-bitwise)
	}

	bool writeZip(const std::vector<std::pair<std::string, std::string>>& members, std::string& bytes)
	{
		auto sorted = members;
		std::sort(sorted.begin(), sorted.end());

		std::string central;
		bytes.clear();

		// Fixed date: same files, same hash
		const unsigned dosTime = 0, dosDate = (0 << 9) | (1 << 5) | 1;   // NOLINT(bugprone-signed-bitwise)

		for (auto& member : sorted)
		{
			std::string data = readBinaryFile(member.second);
			if (data.size() >= 0xFFFFFFFFULL)
				return false;

			unsigned crc = Utils::Zip::ZipFile::computeCRC(0, data.data(), data.size());
			unsigned offset = (unsigned)bytes.size();
			const std::string& name = member.first;

			put32(bytes, 0x04034b50);
			put16(bytes, 20);
			put16(bytes, 0x0800);
			put16(bytes, 0);
			put16(bytes, dosTime);
			put16(bytes, dosDate);
			put32(bytes, crc);
			put32(bytes, (unsigned)data.size());
			put32(bytes, (unsigned)data.size());
			put16(bytes, (unsigned)name.size());
			put16(bytes, 0);
			bytes += name;
			bytes += data;

			put32(central, 0x02014b50);
			put16(central, 20);
			put16(central, 20);
			put16(central, 0x0800);
			put16(central, 0);
			put16(central, dosTime);
			put16(central, dosDate);
			put32(central, crc);
			put32(central, (unsigned)data.size());
			put32(central, (unsigned)data.size());
			put16(central, (unsigned)name.size());
			put16(central, 0);
			put16(central, 0);
			put16(central, 0);
			put16(central, 0);
			put32(central, 0);
			put32(central, offset);
			central += name;
		}

		unsigned centralOffset = (unsigned)bytes.size();
		bytes += central;
		put32(bytes, 0x06054b50);
		put16(bytes, 0);
		put16(bytes, 0);
		put16(bytes, (unsigned)sorted.size());
		put16(bytes, (unsigned)sorted.size());
		put32(bytes, (unsigned)central.size());
		put32(bytes, centralOffset);
		put16(bytes, 0);
		return true;
	}

	bool safeMember(const std::string& name)
	{
		return !name.empty() && name[0] != '/' && name.find("..") == std::string::npos && name.find('\\') == std::string::npos;
	}

	std::string singleName(const std::string& stem, const std::vector<std::string>& extensions, bool isFolder, const std::string& serverFileName)
	{
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(serverFileName));
		if (isFolder || std::find(extensions.cbegin(), extensions.cend(), ext) == extensions.cend())
			ext = extensions.empty() ? "" : extensions[0];
		return ext.empty() ? "" : stem + ext;
	}

	std::string memberName(const std::string& stem, const std::vector<std::string>& extensions, bool isFolder, const std::string& name)
	{
		if (Utils::String::endsWith(name, "/") || !safeMember(name))
			return "";
		if (isFolder)
			return name;
		const std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(name));
		return std::find(extensions.cbegin(), extensions.cend(), ext) == extensions.cend() ? "" : stem + ext;
	}

	std::vector<Session> readSessions(const std::string& text)
	{
		std::vector<Session> sessions;
		for (auto& line : Utils::String::split(text, '\n', true))
		{
			Session s;
			if (sscanf(line.c_str(), "%d %lld %lld", &s.romId, &s.start, &s.end) == 3 && s.romId > 0 && s.end > s.start)
				sessions.push_back(s);
		}
		return sessions;
	}

	std::string isoUtc(long long t)
	{
		time_t tt = (time_t)t;
		struct tm tmv;
#ifdef WIN32
		gmtime_s(&tmv, &tt);
#else
		gmtime_r(&tt, &tmv);
#endif
		char buf[32];
		strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmv);
		return buf;
	}

	std::string sessionsBody(const std::vector<Session>& queue)
	{
		std::string body = "{\"sessions\":[";
		for (size_t i = 0; i < queue.size(); i++)
		{
			const Session& s = queue[i];
			if (i > 0)
				body += ',';

			body += "{\"rom_id\":" + std::to_string(s.romId) +
			    ",\"start_time\":\"" + isoUtc(s.start) + "\"" +
			    ",\"end_time\":\"" + isoUtc(s.end) + "\"" +
			    ",\"duration_ms\":" + std::to_string((s.end - s.start) * 1000LL) + "}";
		}
		return body + "]}";
	}
}   // namespace old_romm
