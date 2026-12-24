// The C++ code that es-utils/src/state_names.rs replaced: SaveStateConfigRegex, SaveStateConfigTokens, and the names
// that SaveState and SaveStateRepository made.
#include "reference/StateNames.h"

#include "utils/StringUtil.h"

namespace old_state_names
{
	static std::string stateTokenPattern(const std::string& token)
	{
		if (token == "3dsprogramid")
			return "([0-9A-Fa-f]{16})";
		if (token == "crc")
			return "([0-9A-Fa-f]{8})";
		if (token == "slot")
			return "($|[0-9]+)";
		if (token == "slot0")
			return "([0-9]+)";
		if (token == "slot00" || token == "slot2d")
			return "([0-9]{2})";

		// Names ES extracts from the ROM or the game: the rom file stem, PCSX2's
		// serial, DuckStation's serial, PPSSPP's disc prefix, Mupen64Plus' prefix
		// or header name, Dolphin's game ID.
		if (token == "romfilename" || token == "gamekey" || token == "ps2serial" || token == "ps1serial" ||
		    token == "pspprefix" || token == "n64prefix" || token == "n64name" || token == "dolphinid")
			return "(.*)";

		return "";
	}

	static std::string escapeRegex(const std::string& text)
	{
		std::string result;
		for (char c : text)
		{
			if (std::string("\\^$.|?*+()[]{}").find(c) != std::string::npos)
				result += '\\';
			result += c;
		}
		return result;
	}

	// A pattern is literal text with {{token}} placeholders. Literal text is
	// escaped so a file name containing a dot or a bracket cannot change the
	// expression; an unknown token is kept literally, as the old layouts did.
	std::regex buildStateRegex(const std::string& pattern)
	{
		std::string result = "^";
		size_t pos = 0;

		while (pos < pattern.size())
		{
			const size_t start = pattern.find("{{", pos);
			if (start == std::string::npos)
			{
				result += escapeRegex(pattern.substr(pos));
				break;
			}

			result += escapeRegex(pattern.substr(pos, start - pos));

			const size_t end = pattern.find("}}", start + 2);
			if (end == std::string::npos)
			{
				result += escapeRegex(pattern.substr(start));
				break;
			}

			const std::string token = pattern.substr(start + 2, end - start - 2);
			const std::string regex = stateTokenPattern(token);
			result += regex.empty() ? escapeRegex(pattern.substr(start, end + 2 - start)) : regex;

			pos = end + 2;
		}

		result.push_back('$');
		return std::regex(result);
	}

	std::string replaceGameTokens(std::string pattern, const std::string& rom, const std::string& extra)
	{
		pattern = Utils::String::replace(pattern, "{{romfilename}}", rom);
		pattern = Utils::String::replace(pattern, "{{gamekey}}", rom);
		pattern = Utils::String::replace(pattern, "{{ps2serial}}", rom);
		pattern = Utils::String::replace(pattern, "{{ps1serial}}", rom);
		pattern = Utils::String::replace(pattern, "{{pspprefix}}", rom);
		pattern = Utils::String::replace(pattern, "{{n64prefix}}", rom);
		pattern = Utils::String::replace(pattern, "{{n64name}}", rom);
		pattern = Utils::String::replace(pattern, "{{3dsprogramid}}", rom);
		pattern = Utils::String::replace(pattern, "{{dolphinid}}", rom);
		return Utils::String::replace(pattern, "{{crc}}", extra);
	}

	std::string replaceSlotTokens(std::string ret, int slot)
	{
		if (slot < 0) 
		{
			// only for the default behavior !?
			ret = Utils::String::replace(ret, "{{slot}}", ".auto");
			ret = Utils::String::replace(ret, "{{slot0}}", ".auto");
			ret = Utils::String::replace(ret, "{{slot00}}", ".auto");
			ret = Utils::String::replace(ret, "{{slot2d}}", ".auto");
		}
		else 
		{
			ret = Utils::String::replace(ret, "{{slot}}", slot == 0 ? "" : std::to_string(slot));
			ret = Utils::String::replace(ret, "{{slot0}}", std::to_string(slot));
			ret = Utils::String::replace(ret, "{{slot00}}", Utils::String::padLeft(std::to_string(slot), 2, '0'));
			ret = Utils::String::replace(ret, "{{slot2d}}", Utils::String::padLeft(std::to_string(slot), 2, '0'));	
		}
		return ret;
	}
}   // namespace old_state_names
