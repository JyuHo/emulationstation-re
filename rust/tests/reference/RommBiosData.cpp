// The C++ code that es-utils/src/romm_bios.rs replaced.
#include "reference/RommSaves.h"

#include "utils/StringUtil.h"

#include <cctype>

namespace old_romm
{
	static bool isMd5(const std::string& s)
	{
		if (s.size() != 32)
			return false;

		for (char c : s)
			if (!isxdigit((unsigned char)c))
				return false;

		return true;
	}

	static std::string fileNameOf(const std::string& path)
	{
		size_t slash = path.find_last_of("/\\");
		return slash == std::string::npos ? path : path.substr(slash + 1);
	}

	std::vector<MissingBios> parseBiosReport(const std::vector<std::string>& lines)
	{
		std::vector<MissingBios> ret;
		std::string system;

		for (const auto& raw : lines)
		{
			std::string line = Utils::String::trim(raw);
			if (line.empty())
				continue;

			if (Utils::String::startsWith(line, "> "))
			{
				system = Utils::String::trim(line.substr(2));
				continue;
			}

			if (system.empty())
				continue;   // "No missing bios", messages printed before any system

			std::vector<std::string> tokens = Utils::String::split(line, ' ', true);
			if (tokens.size() < 3 || tokens[0] != "MISSING")
				continue;

			MissingBios bios;
			bios.system = system;

			// "-" or "md5" or "md5 or md5 [or md5...]"
			size_t i = 1;
			if (tokens[1] == "-")
				i = 2;
			else
			{
				while (i < tokens.size() && isMd5(tokens[i]))
				{
					bios.md5s.push_back(Utils::String::toLower(tokens[i]));
					i++;

					if (i < tokens.size() && tokens[i] == "or" && i + 1 < tokens.size() && isMd5(tokens[i + 1]))
						i++;
					else
						break;
				}
			}

			// The path is the rest of the line (it can contain spaces)
			std::string path;
			for (; i < tokens.size(); i++)
				path += (path.empty() ? "" : " ") + tokens[i];

			if (path.empty())
				continue;

			bios.path = path;
			ret.push_back(bios);
		}

		return ret;
	}

	const FirmwareRecord* matchFirmware(const MissingBios& missing, const std::vector<FirmwareRecord>& firmware)
	{
		std::string fileName = Utils::String::toLower(fileNameOf(missing.path));
		const FirmwareRecord* anyChecksumMatch = nullptr;

		for (auto& f : firmware)
		{
			if (!missing.md5s.empty())
			{
				// The checksum decides: prefer the same file name, but any platform will do
				for (auto& md5 : missing.md5s)
				{
					if (Utils::String::toLower(f.md5) == md5)
					{
						if (Utils::String::toLower(f.fileName) == fileName)
							return &f;

						if (anyChecksumMatch == nullptr)
							anyChecksumMatch = &f;
					}
				}
			}
			else if (f.system == missing.system && Utils::String::toLower(f.fileName) == fileName)
				return &f;
		}

		return anyChecksumMatch;
	}
}   // namespace old_romm
