#pragma once
#ifndef ES_REFERENCE_OLD_GAME_HASHES_H
#define ES_REFERENCE_OLD_GAME_HASHES_H

// The C++ code that es-utils/src/game_hashes.rs replaced: ApiSystem::getMD5 and ApiSystem::getCRC32, with the functions of
// SevenZip.cpp. When 7-Zip could not read an archive, getMD5 also tried to extract it with the same program: this
// second try could not give more, and is not here.

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/HexDigest.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

namespace old_hashes
{
	inline std::string command()
	{
		const char* path = std::getenv("PATH");
		const auto folders = Utils::String::split(path != nullptr ? path : "", ':', true);

		for (const char* name : { "7zr", "7z", "7za" })
			for (const auto& folder : folders)
				if (access((folder + "/" + name).c_str(), X_OK) == 0)
					return name;

		return "7zr";
	}

	inline std::string sevenZipMd5(const std::string& archive)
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

	inline std::string sevenZipCrc32(const std::string& archive)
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

		const std::string title = "CRC = ";
		for (const auto& line : Utils::String::split(text, '\n', true))
			if (Utils::String::startsWith(line, title) && line.size() >= title.size() + 8)
				return line.substr(title.size(), 8);

		return "";
	}

	inline std::string extension(const std::string& path)
	{
		const size_t name = path.rfind('/') + 1;
		const size_t point = path.rfind('.');
		return point == std::string::npos || point < name ? "" : path.substr(point);
	}

	inline std::string onlyFile(Utils::Zip::ZipFile& file)
	{
		std::string romName;
		for (const auto& name : file.namelist())
		{
			if (extension(name) != ".txt" && !Utils::String::endsWith(name, "/"))
			{
				if (!romName.empty())
					return "";

				romName = name;
			}
		}
		return romName;
	}

	inline std::string getMD5(const std::string& fileName, bool fromZipContents)
	{
		const std::string ext = Utils::String::toLower(extension(fileName));
		if (ext == ".zip" && fromZipContents)
		{
			Utils::Zip::ZipFile file;
			if (file.load(fileName))
			{
				const std::string romName = onlyFile(file);
				if (!romName.empty())
					return file.getFileMd5(romName);
			}
		}

		if (fromZipContents && ext == ".7z")
		{
			const std::string md5 = sevenZipMd5(fileName);
			if (!md5.empty())
				return md5;
		}

		uint8_t digest[16];
		return es_md5_file(reinterpret_cast<const uint8_t*>(fileName.data()), fileName.size(), digest) ? Utils::hexDigest(digest) : "";
	}

	inline std::string getCRC32(const std::string& fileName, bool fromZipContents)
	{
		const std::string ext = Utils::String::toLower(extension(fileName));
		if (ext == ".7z" && fromZipContents)
		{
			const std::string crc = sevenZipCrc32(fileName);
			if (!crc.empty())
				return crc;
		}
		else if (ext == ".zip" && fromZipContents)
		{
			Utils::Zip::ZipFile file;
			if (file.load(fileName))
			{
				const std::string romName = onlyFile(file);
				if (!romName.empty())
					return file.getFileCrc(romName);
			}
		}

		uint32_t crc = 0;
		return es_file_crc32(Utils::RustText::view(fileName), &crc) ? Utils::String::toHexString(crc) : "";
	}
}   // namespace old_hashes

#endif   // ES_REFERENCE_OLD_GAME_HASHES_H
