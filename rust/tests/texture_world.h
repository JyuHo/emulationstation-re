#pragma once
// What the pictures of texture_store_parity_tests.cpp are read from and shown on: a small graphics card for the old code
// and another one for the new code, that write what they are asked.

#include "reference/OldPictures.h"

#include "es_rust_textures.h"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace TextureWorld
{
	struct World
	{
		EsPixels screen = { 640, 480 };
		bool savesMemory = true;
		bool isAsync = true;
		int maxMemory = 1;   // in MB
		bool isCardFull = false;
	};
	inline World world;
	inline std::string home;

	inline std::string hash(const uint8_t* pixels, EsPixels size)
	{
		return std::to_string(std::hash<std::string_view>()({ reinterpret_cast<const char*>(pixels), (size_t)size.width * size.height * 4 }));
	}

	struct Card
	{
		std::vector<std::string> log;
		std::map<uint32_t, EsPixels> textures;
		uint32_t next = 1;

		void write(const std::string& line) { log.push_back(line); }

		uint32_t create(const EsNewTexture& texture, const uint8_t* pixels)
		{
			write("create " + std::to_string(texture.size.width) + "x" + std::to_string(texture.size.height) + (texture.isSmooth ? " smooth" : "") +
			    (texture.isRepeated ? " repeated" : "") + (texture.hasSmallerCopies ? " copies " : " ") + hash(pixels, texture.size));
			if (world.isCardFull)
				return 0;
			textures[next] = texture.size;
			return next++;
		}
		void update(uint32_t id, EsPixels size, const uint8_t* pixels)
		{
			const EsPixels old = textures.at(id);
			write("update " + std::to_string(id) + (old.width == size.width && old.height == size.height ? " " : " WRONG SIZE ") + hash(pixels, size));
		}
		void bind(uint32_t id) { write("bind " + std::to_string(id) + (id == 0 || textures.count(id) > 0 ? "" : " UNKNOWN")); }
		void destroy(uint32_t id) { write("destroy " + std::to_string(id) + (textures.erase(id) > 0 ? "" : " UNKNOWN")); }
	};
	inline Card oldCard;
	inline Card newCard;

	// What the threads read, in any order
	struct Reads
	{
		std::string name;
		std::mutex mutex;
		std::vector<std::string> log;

		void write(const std::string& line)
		{
			std::lock_guard<std::mutex> lock(mutex);
			log.push_back(line);
		}
	};
	inline Reads oldReads{ "old" };
	inline Reads newReads{ "new" };

	inline std::string resourcePath(const std::string& path) { return path.rfind(":/", 0) == 0 ? home + "/resources" + path.substr(1) : path; }

	// A picture is "P width height"
	inline unsigned char* decode(Reads& reads, const unsigned char* data, size_t size, size_t& width, size_t& height, const MaxSizeInfo* maxSize, Vector2i* own, int index)
	{
		int w = 0;
		int h = 0;
		const std::string file(reinterpret_cast<const char*>(data), size);
		const bool isRead = sscanf(file.c_str(), "P %d %d", &w, &h) == 2;
		reads.write("decode " + file + " " + std::to_string(index) + " in " + std::to_string(maxSize->x()) + "x" + std::to_string(maxSize->y()) + (maxSize->externalZoom() ? " covers" : ""));
		if (!isRead)
			return nullptr;
		const Vector2i kept = OldPictures::getRasterOutputSize(Vector2i(w, h), maxSize, Vector2i(world.screen.width, world.screen.height));
		*own = Vector2i(w, h);
		width = kept.x();
		height = kept.y();
		auto* pixels = new unsigned char[width * height * 4];
		for (size_t y = 0; y < height; ++y)
			memset(pixels + y * width * 4, static_cast<int>(y * 7 + index), width * 4);
		return pixels;
	}

	inline bool saveVideoPicture(Reads& reads, const std::string& video, const std::string& to)
	{
		reads.write("video " + video);
		if (video.find("broken") != std::string::npos)
			return false;
		std::ofstream(to) << "P 320 200";
		return true;
	}

	// The path of the picture of a page
	inline std::string documentPage(Reads& reads, const std::string& document, int page, int dpi)
	{
		static std::atomic<int> number{ 0 };
		reads.write("page " + std::to_string(page) + " of " + document + " at " + std::to_string(dpi));
		if (document.find("broken") != std::string::npos)
			return "";
		const std::string path = home + "/" + reads.name + std::to_string(++number) + ".ppm";
		std::ofstream(path) << "P " << dpi << " " << dpi * 2;
		return path;
	}

	using Archive = std::vector<std::pair<std::string, std::string>>;
	inline std::map<std::string, Archive> archives;   // read only, once the threads are started
}   // namespace TextureWorld
