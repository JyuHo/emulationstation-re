// Compares the picture viewer and the choice of a file in Rust with the C++ code they replaced: GuiImageViewerZoom.cpp,
// GuiImageViewerDocuments.cpp, ApiSystemPdf.cpp, GuiSystemInformation.cpp and GuiFileBrowser.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	std::vector<EsText> views(const std::vector<std::string>& texts)
	{
		std::vector<EsText> result;
		std::transform(texts.begin(), texts.end(), std::back_inserter(result), view);
		return result;
	}

	std::string extension(const std::string& path)
	{
		const EsText found = es_path_extension(view(path), true);
		return std::string(reinterpret_cast<const char*>(found.data), found.length);
	}

	std::string lower(std::string text)
	{
		text.resize(es_text_lower(reinterpret_cast<uint8_t*>(text.data()), text.size()));
		return text;
	}

	float easeOutCubic(const float _t)
	{
		float f = 1.01f * std::clamp((float)(1 - pow(1 - _t, 3)), 0.0f, 1.0f);
		return f >= 1.0 ? 1.0 : f;
	}

	void checkZoom()
	{
		const float size[] = { static_cast<float>(1 + below(4000)) / 3.0f, static_cast<float>(1 + below(4000)) / 3.0f };
		const float screen[] = { static_cast<float>(320 + below(3000)), static_cast<float>(200 + below(2000)) };
		const EsZoom from = { static_cast<float>(1 + below(300)) / 100.0f, { static_cast<float>(below(101)) / 100.0f, static_cast<float>(below(101)) / 100.0f } };

		// runAnimation
		float toScale = (int)screen[0] / size[0];
		float toOrigin[] = { from.origin[0], from.origin[1] };
		float imgHeight = size[1] * toScale;
		if (imgHeight > (int)screen[1])
		{
			toOrigin[0] = 0.5;
			toOrigin[1] = (int)screen[1] / imgHeight / 2.0;
		}
		else
			toScale = (int)screen[1] / size[1];
		const EsZoom to = es_zoom_filling(&from, &size, &screen);
		check(to.scale == toScale && to.origin[0] == toOrigin[0] && to.origin[1] == toOrigin[1], "zoom at the opening");

		const float time = static_cast<float>(below(1001)) / 1000.0f;
		const float cubic = easeOutCubic(time);
		const EsZoom between = es_zoom_towards(&from, &to, time);
		check(between.scale == from.scale * (1.0f - cubic) + toScale * cubic && between.origin[0] == from.origin[0] * (1.0f - cubic) + toOrigin[0] * cubic &&
		        between.origin[1] == from.origin[1] * (1.0f - cubic) + toOrigin[1] * cubic,
		    "animation of the opening");

		const float difference = static_cast<float>(below(400) - 200) / 100.0f;
		float scale = from.scale + difference;
		if (scale < 0.01)
			scale = 0.01;
		EsZoom zoom = from;
		es_zoom_grow(&zoom, difference);
		check(zoom.scale == scale, "zoom");

		const int x = below(200) - 100;
		const int y = below(200) - 100;
		const float dx = x / (float)(size[0] * scale);
		const float dy = y / (float)(size[1] * scale);
		es_zoom_drag(&zoom, &size, x, y);
		check(zoom.origin[0] == from.origin[0] + dx && zoom.origin[1] == from.origin[1] + dy, "move with the mouse");
	}

	std::string name()
	{
		static const char* PARTS[] = { "a", "B", "é", "Page 1", "page 10", "__", ".", "..", " ", "z" };
		static const char* ENDS[] = { ".jpg", ".JPG", ".pdf", ".cbz", ".mp4", ".mkv", ".gif", ".svg", ".zip", ".avi", ".webm", ":", "" };
		std::string result = std::string(PARTS[below(std::size(PARTS))]) + (below(4) == 0 ? "/" : "");
		return result + PARTS[below(std::size(PARTS))] + ENDS[below(std::size(ENDS))];
	}

	void checkPages()
	{
		std::vector<std::string> names;
		for (int i = below(12); i > 0; --i)
			names.push_back(name());

		std::vector<std::string> old;
		for (const auto& file : names)
			if (lower(extension(file)) == ".jpg" && file.rfind("__", 0) != 0 && ("/" + file + "/").find("/../") == std::string::npos)
				old.push_back(file);
		std::stable_sort(old.begin(), old.end(), [](const std::string& a, const std::string& b)
		    { return lower(a) < lower(b); });

		std::vector<size_t> pages;
		const auto files = views(names);
		es_comic_pages({ files.data(), files.size() }, &pages, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		check(std::equal(old.begin(), old.end(), pages.begin(), pages.end(), [&](const std::string& page, size_t place)
		          { return names.at(place) == page; }),
		    "pages of a comic book");
	}

	// Utils::String::split of the lines of the tools
	std::vector<std::string> split(const std::string& text, bool removeEmpty)
	{
		std::vector<std::string> parts(1);
		for (const char letter : text)
		{
			if (letter == ':')
				parts.emplace_back();
			else
				parts.back() += letter;
		}
		if (removeEmpty)
			std::erase(parts, "");
		return parts;
	}

	std::string line()
	{
		static const char* PARTS[] = { "NETWORK IP ADDRESS", " 12", " ", ":", ":", "       3 ", "x", "CPU" };
		std::string result;
		for (int i = below(6); i > 0; --i)
			result += PARTS[below(std::size(PARTS))];
		return result;
	}

	void checkTools()
	{
		std::vector<std::string> lines;
		for (int i = below(5); i > 0; --i)
			lines.push_back(below(3) == 0 ? "Pages:" + std::string(below(9), ' ') + std::to_string(below(200)) : line());
		const auto texts = views(lines);

		// getPdfPageCount
		int count = -1;
		for (const auto& text : lines)
		{
			const auto parts = split(text, true);
			if (parts.size() == 2 && parts[0] == "Pages" && count < 0)
				count = std::atoi(parts[1].c_str());
		}
		check(es_pdf_page_count({ texts.data(), texts.size() }) == static_cast<size_t>(std::max(count, 0)), "number of pages of a PDF");

		// GuiSystemInformation
		using Rows = std::vector<std::pair<std::string, std::string>>;
		Rows old, found;
		for (const auto& text : lines)
		{
			const auto tokens = split(text, false);
			if (tokens.size() < 2)
				continue;
			std::string vname;
			for (size_t i = 1; i < tokens.size(); i++)
			{
				if (i > 1)
					vname += tokens.at(0).find("NETWORK IP ADDRESS") ? ':' : ' ';
				vname += tokens.at(i);
			}
			old.emplace_back(tokens.at(0), vname);
		}
		es_system_information({ texts.data(), texts.size() }, &found, [](void* out, EsText name, EsText value)
		    { static_cast<Rows*>(out)->emplace_back(std::string(reinterpret_cast<const char*>(name.data), name.length), std::string(reinterpret_cast<const char*>(value.data), value.length)); });
		check(old == found, "information on the computer");
	}

	struct Entry
	{
		size_t place;
		EsBrowserKind kind;
		bool operator==(const Entry&) const = default;
	};

	void checkBrowser()
	{
		enum
		{
			IMAGES = 1,
			MANUALS = 2,
			VIDEO = 4,
			DIRECTORY = 8,
			FILES = 16
		};
		std::vector<std::string> names;
		std::vector<EsBrowserFile> files;
		for (int i = below(12); i > 0; --i)
			names.push_back("/folder/" + name());
		for (const auto& path : names)
			files.push_back({ view(path), below(2) == 0, below(5) == 0 });
		const std::set<std::string> mExtensions = below(2) == 0 ? std::set<std::string>() : std::set<std::string>{ ".zip", ".jpg" };
		const int mTypes = below(3) == 0 ? DIRECTORY : below(256);

		// navigateTo. The extensions in uppercase are now accepted too
		std::vector<size_t> order(files.size());
		for (size_t i = 0; i < order.size(); ++i)
			order[i] = i;
		std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b)
		    { return es_text_compare_ignore_case(es_path_file_name(files[a].path), es_path_file_name(files[b].path)) < 0; });
		std::vector<Entry> old;
		for (const size_t place : order)
			if (files[place].isFolder && !files[place].isHidden)
				old.push_back({ place, names[place].back() == ':' ? ES_BROWSER_DRIVE : ES_BROWSER_FOLDER });
		for (const size_t place : order)
		{
			if (mTypes == DIRECTORY || files[place].isFolder || files[place].isHidden)
				continue;

			const std::string ext = lower(extension(names[place]));
			int icon = -1;
			if ((mTypes & IMAGES) == IMAGES)
				if (ext == ".jpg" || ext == ".png" || ext == ".gif" || ext == ".svg")
					icon = ES_BROWSER_IMAGE;
			if ((mTypes & MANUALS) == MANUALS)
				if (ext == ".pdf" || ext == ".cbz")
					icon = ES_BROWSER_DOCUMENT;
			if ((mTypes & VIDEO) == VIDEO)
				if (ext == ".mp4" || ext == ".avi" || ext == ".mkv" || ext == ".webm")
					icon = ES_BROWSER_VIDEO;
			if ((mTypes & FILES) == FILES && (mExtensions.empty() || mExtensions.count(ext)))
				icon = ES_BROWSER_DOCUMENT;
			if (icon != -1)
				old.push_back({ place, static_cast<EsBrowserKind>(icon) });
		}

		std::vector<Entry> now;
		const std::vector<std::string> chosen(mExtensions.begin(), mExtensions.end());
		const auto extensions = views(chosen);
		es_browser_entries({ files.data(), files.size() }, static_cast<uint8_t>(mTypes), { extensions.data(), extensions.size() }, &now, [](void* out, size_t place, EsBrowserKind kind)
		    { static_cast<std::vector<Entry>*>(out)->push_back({ place, kind }); });
		check(old == now, "files to choose, types " + std::to_string(mTypes));
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
	{
		checkZoom();
		checkPages();
		checkBrowser();
		checkTools();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
