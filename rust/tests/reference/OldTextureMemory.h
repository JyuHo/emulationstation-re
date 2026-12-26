#pragma once
// The C++ code that es-utils/src/texture_memory.rs replaced: parts of TextureData.cpp, TextureDataLoad.cpp and
// TextureDataManager.cpp. The texts only have the letters of ASCII here.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace OldTextureMemory
{
	enum class MemoryUsageType { Allocated, VRAM, RAM, Estimated };

	inline std::string toLower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return text;
	}

	inline std::string getExtension(const std::string& path)
	{
		const size_t dot = path.rfind('.');
		return dot == std::string::npos ? "" : path.substr(dot);
	}

	inline bool isVideo(const std::string& path)
	{
		const std::string ext = toLower(getExtension(path));
		return ext == ".mp4" || ext == ".avi" || ext == ".mkv" || ext == ".webm";
	}

	struct Texture
	{
		std::string mPath;
		int width, height;
		bool mDataRGBA, mTextureID, mMipmapped, mReloadable, mIsExternalDataRGBA, mLinear, mTile, mRequired;

		size_t bytes(bool accountForMipmaps) const
		{
			size_t w = std::max(width, 0), h = std::max(height, 0), size = w * h * 4;
			while (accountForMipmaps && size > 0 && (w > 1 || h > 1))
			{
				w = std::max<size_t>(1, w / 2);
				h = std::max<size_t>(1, h / 2);
				size += w * h * 4;
			}
			return size;
		}

		bool useMipmaps() const
		{
			return mReloadable && !mIsExternalDataRGBA && mLinear && !mTile &&
			    !isVideo(mPath) && (width >= 256 || height >= 256);
		}

		size_t getMemoryUsage(MemoryUsageType type) const
		{
			bool accountForMipmaps = mMipmapped;
			if (type == MemoryUsageType::Estimated && !accountForMipmaps)
				accountForMipmaps = useMipmaps();

			const size_t baseSize = bytes(false);
			const size_t textureSize = bytes(accountForMipmaps);

			if (type == MemoryUsageType::RAM)
				return mDataRGBA ? baseSize : 0;
			if (type == MemoryUsageType::VRAM)
				return mTextureID ? textureSize : 0;
			if (type == MemoryUsageType::Estimated)
				return textureSize;
			return mTextureID ? textureSize : (mDataRGBA ? baseSize : 0);
		}

		bool isLoaded() const { return mDataRGBA || mTextureID; }
	};

	inline std::vector<size_t> cleanup(const std::vector<Texture>& textures, MemoryUsageType type, size_t size, size_t max)
	{
		std::vector<size_t> released;
		if (size < max)
			return released;

		for (size_t i = textures.size(); i-- > 0;)
		{
			const Texture& tex = textures[i];
			if (!tex.mReloadable || tex.mRequired || !tex.isLoaded())
				continue;

			auto textureSize = tex.getMemoryUsage(type);
			if (textureSize == 0)
				continue;

			released.push_back(i);

			size -= textureSize;
			if (size <= max)
				break;
		}
		return released;
	}

	inline int toInteger(const std::string& string)
	{
		const char* str = string.c_str();
		while (*str == ' ')
			str++;

		bool neg = false;
		if (*str == '-')
		{
			neg = true;
			++str;
		}
		else if (*str == '+')
			++str;

		int64_t value = 0;
		for (; *str && *str != '.' && *str != ' ' && *str != '\r' && *str != '\n'; str++)
		{
			if (*str < '0' || *str > '9')
				return 0;

			value *= 10;
			value += *str - '0';
		}
		return static_cast<int>(neg ? -value : value);
	}

	struct Source
	{
		std::string kind, path;
		int subImageIndex;
	};

	inline Source source(const std::string& mPath)
	{
		std::string ext = toLower(getExtension(mPath));

		if (ext == ".cbz")
			return { "cbz", mPath, -1 };
		if (ext == ".pdf")
			return { "pdf", mPath, -1 };
		if (isVideo(mPath))
			return { "video", mPath, -1 };

		std::string path = mPath;
		int subImageIndex = -1;

		if (ext.find(',') != std::string::npos)
		{
			auto idx = path.rfind(',');
			subImageIndex = toInteger(mPath.substr(idx + 1));
			path = mPath.substr(0, idx);
		}
		return { ext == ".svg" ? "svg" : "picture", path, subImageIndex };
	}

	// The name of the first page
	inline std::string cover(const std::vector<std::string>& names)
	{
		std::vector<std::string> files;
		for (const auto& file : names)
			if (toLower(getExtension(file)) == ".jpg" && file.rfind("__", 0) != 0)
				files.push_back(file);

		std::sort(files.begin(), files.end(), [](const std::string& a, const std::string& b) { return toLower(a) < toLower(b); });
		return files.empty() ? "" : files[0];
	}
}   // namespace OldTextureMemory
