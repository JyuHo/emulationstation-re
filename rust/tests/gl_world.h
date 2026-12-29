#pragma once
// Two fake cards (gl_card.h) where the old drawing and the one in Rust do the same things, and the rest of ES for them:
// for gl_parity_tests.cpp and frames_parity_tests.cpp.

#include "gl_card.h"
#include "reference/OldGl.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>

namespace fs = std::filesystem;

namespace Es
{
	std::vector<std::string> log;
	EsGlScreen screen;
	fs::path folder;

	std::string resourcePath(const std::string& path)
	{
		return path.compare(0, 2, ":/") == 0 ? (folder / path.substr(2)).string() : path;
	}
	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}
	bool readResource(const std::string& path, std::string& content)
	{
		if (!fs::is_regular_file(resourcePath(path)))
			return false;
		content = readFile(resourcePath(path));
		return true;
	}
	std::string resolve(const std::string& path, const std::string& folder)
	{
		return path.compare(0, 2, "./") == 0 ? folder + path.substr(1) : path;
	}
}   // namespace Es

namespace Renderer
{
	bool transparentWindow = false;
}

namespace GlWorld
{
	int failures = 0;
	std::mt19937 generator(20261228);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool once(int in) { return below(in) == 0; }

	template <typename List>
	auto& any(List& list) { return list[below(static_cast<int>(std::size(list)))]; }

	using Renderer::GL3Renderer;
	using Renderer::Rect;
	using Renderer::Vertex;
	using Utils::RustText::text;
	using Utils::RustText::view;

	GL3Renderer* old = nullptr;
	EsGl* const now = es_gl_new();
	Card oldCard, newCard;

	void append(void* out, const uint8_t* data, size_t length) { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); }

	const EsGlFunctions FUNCTIONS = {
		[](EsGlLevel level, EsText line)
		{ Es::log.push_back(std::to_string(static_cast<int>(level)) + ' ' + text(line)); },
		[](EsGlScreen* screen)
		{ *screen = Es::screen; },
		[](EsText path, void* out, EsAppend add)
		{
			std::string content;
			const bool isThere = Es::readResource(text(path), content);
			add(out, view(content).data, content.size());
			return isThere;
		},
		[](EsText path, void* out, EsAppend add)
		{
			const std::string full = Es::resourcePath(text(path));
			add(out, view(full).data, full.size());
		},
		[](EsText path, EsText folder, void* out, EsAppend add)
		{
			const std::string full = Es::resolve(text(path), text(folder));
			add(out, view(full).data, full.size());
		}
	};

	std::vector<std::string> takeLog()
	{
		std::vector<std::string> lines = std::exchange(Es::log, {});
		// The number of rectangles for each drawing is not written the same way
		std::erase_if(lines, [](const std::string& line)
		    { return line.find("performance counters") != std::string::npos; });
		return lines;
	}

	void show(const char* title, const std::vector<std::string>& a, const std::vector<std::string>& b)
	{
		for (size_t i = 0; i < std::max(a.size(), b.size()); ++i)
		{
			const std::string first = i < a.size() ? a[i] : "(nothing)";
			const std::string second = i < b.size() ? b[i] : "(nothing)";
			if (first != second)
			{
				printf("  %s %zu\n    C++  %s\n    Rust %s\n", title, i, first.substr(0, 1500).c_str(), second.substr(0, 1500).c_str());
				return;
			}
		}
	}

	void check(bool isRight, const char* what)
	{
		if (!isRight)
		{
			++failures;
			printf("FAILED %s\n", what);
		}
	}

	size_t drawings = 0, troubles = 0;

	// Does the same thing with both
	template <typename Old, typename New>
	auto both(const std::string& what, Old doOld, New doNew)
	{
		card = &oldCard;
		const auto before = doOld();
		const auto oldLog = takeLog();
		card = &newCard;
		const auto after = doNew();
		const auto newLog = takeLog();
		const bool isSame = before == after && oldLog == newLog && oldCard.events == newCard.events;
		if (!isSame && ++failures <= 5)
		{
			printf("FAILED %s (seed %u)%s\n", what.c_str(), oldCard.seed, before == after ? "" : ": another result");
			show("log", oldLog, newLog);
			show("event", oldCard.events, newCard.events);
			if (what == "end")
				printf("  left by C++  %s\n  left by Rust %s\n", oldCard.left().c_str(), newCard.left().c_str());
		}
		for (const std::string& event : newCard.events)
		{
			drawings += event.compare(0, 5, "draw ") == 0;
			if (event.compare(0, 4, "BAD ") == 0 && ++failures <= 5)
				printf("FAILED %s: %s\n", what.c_str(), event.c_str());
		}
		troubles += newLog.size();
		oldCard.events.clear();
		newCard.events.clear();
		return after;
	}

	template <typename Old, typename New>
	void run(const std::string& what, Old doOld, New doNew)
	{
		both(
		    what, [&]
		    { doOld(); return 0; },
		    [&]
		    { doNew(); return 0; });
	}
}   // namespace GlWorld

// Of the old drawing
void Renderer::drawRect(float x, float y, float w, float h, unsigned int color)
{
	Vertex vertices[4];
	const unsigned int converted = convertColor(color);
	vertices[0] = { { x, y }, { 0.0f, 0.0f }, converted };
	vertices[1] = { { x, y + h }, { 0.0f, 0.0f }, converted };
	vertices[2] = { { x + w, y }, { 0.0f, 0.0f }, converted };
	vertices[3] = { { x + w, y + h }, { 0.0f, 0.0f }, converted };
	GlWorld::old->bindTexture(0);
	GlWorld::old->drawTriangleStrips(vertices, 4);
}
