// Archive side of a RomM save: the packer writes a stored zip whose central directory is stable, so
// that the same files always give the same hash, and the placer extracts an archive without letting
// a name escape the save folder.
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Romm
{
	// False if the file cannot be read to its end: an empty save must not take the place of the one of the server
	static bool readWhole(const std::string& path, std::string& bytes)
	{
		bytes.clear();
		FILE* file = fopen(path.c_str(), "rb");
		if (file == nullptr)
			return false;

		std::array<char, 16384> buffer{};
		size_t size = 0;
		while ((size = fread(buffer.data(), 1, buffer.size(), file)) > 0)
			bytes.append(buffer.data(), size);

		const bool complete = ferror(file) == 0;
		fclose(file);
		return complete;
	}

	// --- Stored zip ------------------------------------------------------------------------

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

	bool RommSaveLayout::writeZip(const std::vector<std::pair<std::string, std::string>>& members, std::string& bytes)
	{
		auto sorted = members;
		std::sort(sorted.begin(), sorted.end());

		std::string central;
		bytes.clear();

		// Fixed date: same files, same hash
		const unsigned dosTime = 0, dosDate = (0 << 9) | (1 << 5) | 1;   // NOLINT(bugprone-signed-bitwise)

		for (auto& member : sorted)
		{
			std::string data;
			if (!readWhole(member.second, data) || data.size() >= 0xFFFFFFFFULL)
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

	bool RommSaveLayout::packSave(const SaveLayout& layout, const LocalSaveUnit& unit, std::string& bytes)
	{
		if (!unit.hasSave())
			return false;

		if (unit.saveFiles.size() == 1 && !layout.saveIsFolder)
		{
			return readWhole(unit.saveFiles[0], bytes) && !bytes.empty();   // readLocal takes no empty file
		}

		return writeZip(detail::saveMembers(layout, unit), bytes);
	}

	// Never outside the target folder
	static bool safeMember(const std::string& name)
	{
		// ".." is a folder only when it is alone: it can be in the name of a game
		return !name.empty() && name[0] != '/' && ("/" + name + "/").find("/../") == std::string::npos && name.find('\\') == std::string::npos;
	}

	bool RommSaveLayout::placeSave(const SaveLayout& layout, const std::string& downloaded, const std::string& shape, const std::string& serverFileName)
	{
		if (!layout.hasSave())
			return false;

		Utils::FileSystem::createDirectory(layout.saveDir);

		if (shape == "SINGLE" || shape.empty())
		{
			std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(serverFileName));
			if (layout.saveIsFolder || std::find(layout.saveExtensions.cbegin(), layout.saveExtensions.cend(), ext) == layout.saveExtensions.cend())
				ext = layout.saveExtensions.empty() ? "" : layout.saveExtensions[0];

			if (ext.empty())
				return false;

			std::string target = Utils::FileSystem::combine(layout.saveDir, layout.saveStem + ext);
			return Utils::FileSystem::exists(downloaded, false) && Utils::FileSystem::renameFile(downloaded, target, true);
		}

		Utils::Zip::ZipFile zip;
		if (!zip.load(downloaded))
			return false;

		std::string root = layout.saveIsFolder ? Utils::FileSystem::combine(layout.saveDir, layout.saveStem) : layout.saveDir;
		Utils::FileSystem::createDirectory(root);

		for (auto& name : zip.namelist())
		{
			if (Utils::String::endsWith(name, "/") || !safeMember(name))
				continue;

			// Renamed after this rom
			std::string target = name;
			if (!layout.saveIsFolder)
			{
				std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(name));
				if (std::find(layout.saveExtensions.cbegin(), layout.saveExtensions.cend(), ext) == layout.saveExtensions.cend())
					continue;

				target = layout.saveStem + ext;
			}

			std::string full = Utils::FileSystem::combine(root, target);
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(full));
			const std::string part = full + ".romm-part";
			if (!zip.extract(name, part, true) || !Utils::FileSystem::renameFile(part, full, true))
			{
				Utils::FileSystem::removeFile(part);
				return false;
			}
		}

		return true;
	}

	void RommSaveLayout::backup(const SaveLayout& layout, const LocalSaveUnit& unit, const std::string& dir)
	{
		(void)layout;
		if (unit.empty())
			return;

		Utils::FileSystem::createDirectory(dir);

		std::vector<std::string> files = unit.saveFiles;
		for (auto& state : unit.states)
		{
			files.push_back(state.second.path);
			if (!state.second.screenshot.empty())
				files.push_back(state.second.screenshot);
		}

		for (auto& file : files)
			Utils::FileSystem::copyFile(file, Utils::FileSystem::combine(dir, Utils::FileSystem::getFileName(file)));
	}
}   // namespace Romm
