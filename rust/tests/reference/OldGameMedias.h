#pragma once
#ifndef ES_REFERENCE_OLD_GAME_MEDIAS_H
#define ES_REFERENCE_OLD_GAME_MEDIAS_H

// The C++ code of FileData that es-utils/src/game_medias.rs replaced: findLocalArt, isPngFile, and what getImagePath,
// getThumbnailPath, hasAnyMedia and getFileMedias asked about a file. The names of the files are given by the test.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace old_medias
{
	using Exists = std::function<bool(const std::string&)>;

	inline std::string extension(const std::string& path)
	{
		const std::string name = path.substr(path.rfind('/') + 1);
		const size_t point = name.rfind('.');
		std::string text = point == std::string::npos ? "" : name.substr(point);
		std::ranges::transform(text, text.begin(), [](unsigned char c)
		    { return c < 128 ? (char)std::tolower(c) : (char)c; });
		return text;
	}

	inline bool isImage(const std::string& path)
	{
		const std::string ext = extension(path);
		return ext == ".jpg" || ext == ".png" || ext == ".jpeg" || ext == ".gif" || ext == ".webp";
	}

	inline bool isAudio(const std::string& path)
	{
		static const std::vector<std::string> audio = { ".mp3", ".wav", ".ogg", ".flac", ".mod", ".xm", ".stm", ".s3m", ".far", ".it", ".669", ".mtm", ".opus" };
		return std::ranges::find(audio, extension(path)) != audio.cend();
	}

	inline std::string findLocalArt(const std::string& startPath, const std::string& displayName, const std::string& type, const std::vector<std::string>& exts, const Exists& exists)
	{
		for (const auto& ext : exts)
		{
			std::string path = startPath;
			path += "/images/";
			path += displayName;

			if (!type.empty())
			{
				path += '-';
				path += type;
			}

			path += ext;

			if (exists(path))
				return path;

			if (type == "video")
			{
				path = startPath;
				path += "/videos/";
				path += displayName;
				path += '-';
				path += type;
				path += ext;

				if (exists(path))
					return path;

				path = startPath + "/videos/" + displayName + ext;
				if (exists(path))
					return path;
			}
		}

		return "";
	}

	inline bool isPngFile(const std::string& path)
	{
		static const char signature[] = { '\x89', 'P', 'N', 'G', '\r', '\n', '\x1a', '\n' };
		char header[sizeof(signature)];
		std::ifstream file(path, std::ios::binary);
		return file.read(header, sizeof(header)) && std::equal(header, header + sizeof(header), signature);
	}

	inline bool isOwnPicture(const std::string& path, const std::string& system)
	{
		auto romExt = extension(path);
		return romExt == ".png" || (system == "pico8" && romExt == ".p8" && isPngFile(path));
	}

	// The end of getImagePath in the image viewer, when the pictures of ES are there
	inline std::string viewedImage(const std::string& path, bool hasPdfHandler)
	{
		if (!hasPdfHandler && extension(path) == ".pdf")
			return ":/pdf.jpg";
		if (isAudio(path))
			return ":/mp3.jpg";
		return path;
	}

	inline bool hasOtherMedia(const std::vector<std::string>& files, const Exists& exists)
	{
		for (const auto& path : files)
		{
			if (path.empty())
				continue;
			if (isImage(path))
				continue;
			if (exists(path))
				return true;
		}
		return false;
	}

	inline std::vector<std::string> getFileMedias(const std::vector<std::string>& files, const Exists& exists)
	{
		std::vector<std::string> ret;
		for (const auto& path : files)
		{
			if (path.empty())
				continue;
			if (!isImage(path))
				continue;
			if (exists(path))
				ret.push_back(path);
		}
		return ret;
	}
}   // namespace old_medias

#endif   // ES_REFERENCE_OLD_GAME_MEDIAS_H
