// Compares the keyboard on the screen in Rust with the C++ code it replaced: GuiKeyboardLayout.cpp.
// Built with -DES_TESTS=ON, run with ctest and the path of kblayout.svg.

#include "es_rust.h"
#include "reference/OldScreenKeyboard.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(size_t limit)
	{
		return static_cast<int>(generator() % limit);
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

	void checkMoves()
	{
		for (int y = 0; y < static_cast<int>(kbLayout.size()); ++y)
		{
			for (int x = 0; x < static_cast<int>(kbLayout[y].size()); ++x)
			{
				const std::string& key = kbLayout[y][x];
				const EsKeyPlace place = { static_cast<size_t>(x), static_cast<size_t>(y) };
				const EsText name = es_keyboard_key(place);
				check(std::string(reinterpret_cast<const char*>(name.data), name.length) == key, "the key " + key);
				if (key.empty())
					continue;

				const OldPlace found = oldFind(key);
				const EsKeyPlace foundNow = es_keyboard_find(view(key));
				check(static_cast<int>(foundNow.x) == found.x && static_cast<int>(foundNow.y) == found.y, "the place of " + key);

				for (const EsKeyboardMove move : { EsKeyboardMove::Left, EsKeyboardMove::Right, EsKeyboardMove::Up, EsKeyboardMove::Down })
				{
					const OldPlace before = oldMove({ x, y }, static_cast<int>(move));
					const EsKeyPlace now = es_keyboard_move(place, move);
					check(static_cast<int>(now.x) == before.x && static_cast<int>(now.y) == before.y,
					    "from " + key + " in the direction " + std::to_string(static_cast<int>(move)));
				}
			}
		}
	}

	std::set<std::string> someKeys(int count)
	{
		std::set<std::string> keys;
		while (count-- > 0)
		{
			const auto& row = kbLayout[below(kbLayout.size())];
			keys.insert(row[below(row.size())]);
		}
		keys.erase("");
		return keys;
	}

	void checkPicture(const std::string& svg)
	{
		const std::set<std::string> active = someKeys(below(4));
		const std::set<std::string> taken = someKeys(below(3));
		EsKeyPlace place = {};
		place.y = below(kbLayout.size());
		place.x = below(kbLayout[place.y].size());
		if (kbLayout[place.y][place.x].empty())
			place = {};

		std::vector<EsText> activeViews;
		std::vector<EsText> takenViews;
		for (const std::string& key : active)
			activeViews.push_back(view(key));
		for (const std::string& key : taken)
			takenViews.push_back(view(key));

		std::string now;
		es_keyboard_paint(view(svg), { activeViews.data(), activeViews.size() }, { takenViews.data(), takenViews.size() }, place, &now, [](void* out, const uint8_t* data, size_t length)
		    { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); });
		check(now == oldPaint(svg, active, taken, kbLayout[place.y][place.x]), "the picture");
	}
}   // namespace

int main(int argc, char** argv)
{
	std::ifstream file(argc > 1 ? argv[1] : "resources/kblayout.svg", std::ios::binary);
	const std::string svg((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	check(!svg.empty(), "kblayout.svg cannot be read");

	checkMoves();
	for (int i = 0; i < 100; ++i)
		checkPicture(svg);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
