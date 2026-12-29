#pragma once
// What the old and the new fonts ask of ES in fonts_parity_tests.cpp: the files, the settings, and a graphics card that
// writes what it is asked in a journal.

#include "es_rust_fonts.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace FontWorld
{
	struct Settings
	{
		std::set<std::string> missing;   // files of ES
		std::string folder;              // that has two folders with pictures of a theme
		int screenWidth = 1920;
		bool isBetweenPixels = false;
		bool isFromRight = false;
		bool isFull = false;   // the card has no more memory
	};
	inline Settings settings;

	inline bool hasFile(const std::string& path)
	{
		if (settings.missing.count(path) != 0)
			return false;
		return std::filesystem::exists(path.rfind(":/", 0) == 0 ? ES_RESOURCES + path.substr(1) : path);
	}

	inline const std::string& file(const std::string& path)
	{
		static std::map<std::string, std::string> files;
		const auto [it, isNew] = files.try_emplace(path);
		if (isNew)
		{
			std::ifstream stream(path.rfind(":/", 0) == 0 ? ES_RESOURCES + path.substr(1) : path, std::ios::binary);
			it->second.assign(std::istreambuf_iterator<char>(stream), {});
		}
		return it->second;
	}

	inline std::vector<std::string> folders()
	{
		return { settings.folder + "/first", settings.folder + "/second" };
	}

	inline unsigned int hash(const void* data, size_t length)
	{
		unsigned int value = 2166136261u;
		for (size_t i = 0; i < length; ++i)
			value = (value ^ static_cast<const unsigned char*>(data)[i]) * 16777619u;
		return value;
	}

	// The pictures of the letters. Some cannot be opened, others are not read yet
	inline bool isPicture(const std::string& path)
	{
		return path.find("fr.png") == std::string::npos;
	}

	inline bool isRead(const std::string& path)
	{
		return path.find("it.png") == std::string::npos;
	}

	inline std::pair<float, float> pictureSize(const std::string& path)
	{
		const std::string name = std::filesystem::path(path).filename().string();
		return { static_cast<float>(hash(name.data(), name.size()) % 300 + 1), static_cast<float>(hash(name.data(), name.size()) / 300 % 200 + 1) };
	}

	struct Card
	{
		std::vector<std::string> journal;
		std::map<uint32_t, std::string> pages;   // the names of those that were used
		std::map<uint32_t, int> sides;
		uint32_t last = 0;
		int named = 0;
		bool isReloading = false;

		// A page is named when it is first used: the old code made some that it did not keep
		std::string name(uint32_t id)
		{
			if (id == 0)
				return "none";
			auto it = pages.find(id);
			if (it == pages.end())
				it = pages.emplace(id, "page " + std::to_string(++named) + " of " + std::to_string(sides.count(id) != 0 ? sides[id] : -1)).first;
			return it->second;
		}

		uint32_t create(int side)
		{
			if (settings.isFull)
				return 0;
			sides[++last] = side;
			if (isReloading)
				name(last);
			return last;
		}

		void destroy(uint32_t id)
		{
			if (pages.count(id) != 0)
				journal.push_back("destroy " + pages[id]);
			sides.erase(id);
		}

		void bind(uint32_t id)
		{
			if (id != 0)   // nothing is drawn with no page
				journal.push_back("bind " + name(id));
		}

		void update(uint32_t id, int x, int y, int width, int height, const uint8_t* pixels)
		{
			if (width > 0 && height > 0)
				journal.push_back("update " + name(id) + ", " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(width) + "x" + std::to_string(height) + " " + std::to_string(hash(pixels, static_cast<size_t>(width) * height)));
		}

		void setMatrix(const float* matrix)
		{
			std::string line = "matrix";
			for (int i = 0; i < 16; ++i)
				line += " " + std::to_string(matrix[i]);
			journal.push_back(line);
		}

		void draw(const std::vector<EsVertex>& corners, const std::string& shader, bool isChanged)
		{
			unsigned int all = 0;
			for (const EsVertex& corner : corners)
				all = all * 31 + hash(&corner, offsetof(EsVertex, cornerRadius) + sizeof(float));
			std::string line = "draw " + std::to_string(corners.size()) + " " + std::to_string(all) + (isChanged ? " changed " : " ") + shader;
			for (size_t i = 0; i < std::min<size_t>(corners.size(), 60); i += 5)
				line += " " + std::to_string(corners[i].place[0]) + "," + std::to_string(corners[i].place[1]) + ":" + std::to_string(corners[i].color);
			journal.push_back(line);
		}
	};
	inline Card* card = nullptr;   // the one of the code that runs
}   // namespace FontWorld
