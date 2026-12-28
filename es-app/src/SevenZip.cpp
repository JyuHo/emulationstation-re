// Runs the program of 7-Zip. It can be missing, and an archive can be damaged: neither may give the hash of an empty file.
#include "SevenZip.h"

#include "utils/StringUtil.h"
#include "utils/md5.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <sys/wait.h>
#include <unistd.h>

namespace SevenZip
{
	std::string command()
	{
		const char* path = std::getenv("PATH");
		const auto folders = Utils::String::split(path != nullptr ? path : "", ':', true);

		for (const char* name : { "7zr", "7z", "7za" })
			for (const auto& folder : folders)
				if (access((folder + "/" + name).c_str(), X_OK) == 0)
					return name;

		return "7zr";
	}

	std::string md5(const std::string& archive)
	{
		FILE* output = popen((command() + " x -so " + Utils::String::shellQuote(archive) + " 2>/dev/null").c_str(), "r");
		if (output == nullptr)
			return "";

		MD5 md5;
		std::array<char, 65536> buffer;
		size_t total = 0;
		while (const size_t length = fread(buffer.data(), 1, buffer.size(), output))
		{
			md5.update(buffer.data(), length);
			total += length;
		}

		const int status = pclose(output);
		if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 || total == 0)
			return "";

		md5.finalize();
		return md5.hexdigest();
	}

	std::string crc32(const std::string& archive)
	{
		FILE* output = popen((command() + " l -slt " + Utils::String::shellQuote(archive) + " 2>/dev/null").c_str(), "r");
		if (output == nullptr)
			return "";

		std::string text;
		std::array<char, 4096> buffer;
		while (const size_t length = fread(buffer.data(), 1, buffer.size(), output))
			text.append(buffer.data(), length);

		if (pclose(output) != 0)
			return "";

		// The line of a folder or of an empty file has no value
		const std::string title = "CRC = ";
		for (const auto& line : Utils::String::split(text, '\n', true))
			if (Utils::String::startsWith(line, title) && line.size() >= title.size() + 8)
				return line.substr(title.size(), 8);

		return "";
	}

	bool isKnownHash(const std::string& md5)
	{
		return !md5.empty() && Utils::String::toLower(md5) != "d41d8cd98f00b204e9800998ecf8427e";
	}
}   // namespace SevenZip
