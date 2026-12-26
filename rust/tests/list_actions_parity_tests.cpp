// Compares the actions of the lists of the games in Rust with the C++ code they replaced (reference/). All the states
// are tried. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldListActions.h"

#include "es_rust_game_list.h"
#include "utils/RustText.h"

#include <cstdio>

namespace
{
	int failures = 0;
	int checks = 0;

	void check(const std::string& now, const std::string& before, const std::string& what)
	{
		++checks;
		if (now != before && ++failures <= 10)
			printf("FAILED %s: \"%s\" instead of \"%s\"\n", what.c_str(), now.c_str(), before.c_str());
	}

	std::string nameOf(EsGameListAction action)
	{
		static const char* const NAMES[] = { "pass", "", "back", "launch", "search", "list options", "game options", "saves", "filter favorites", "random", "video", "manual", "map", "medias", "cheevos", "toggle favorite", "next system", "previous system", "next letter", "previous letter" };
		return NAMES[static_cast<int>(action)];
	}

	void addPrompt(void* out, const EsGameListPrompt* prompt)
	{
		static const char* const BUTTONS[] = { "left/right", "up/down", "b", "a", "select", "x", "y" };
		static const char* const TEXTS[] = { "", "SYSTEM", "CHOOSE", "BACK", "SAVESTATES (HOLD)", "GAME OPTIONS (HOLD)", "OPTIONS", "GAME OPTIONS", "SAVESTATES", "FAVORITE", "SEARCH", "RANDOM" };
		std::string line = std::string(BUTTONS[static_cast<int>(prompt->button)]) + "|" + TEXTS[static_cast<int>(prompt->text)];
		if (prompt->held != EsPromptText::None)
			line += std::string("/") + TEXTS[static_cast<int>(prompt->held)];
		static_cast<std::vector<std::string>*>(out)->push_back(line + "|" + nameOf(prompt->action));
	}

	bool bit(int number, int place)
	{
		return ((number >> place) & 1) != 0;
	}

	void checkState(const EsGameListState& state)
	{
		const OldListActions old = { state };
		for (int button = 0; button < 4; ++button)
		{
			check(nameOf(es_game_list_held(&state, static_cast<EsGameListButton>(button))), old.held(button), "a long press");
			check(nameOf(es_game_list_pressed(&state, static_cast<EsGameListButton>(button))), old.pressed(button), "a press");
		}

		for (int pressed = 0; pressed < 256; ++pressed)
		{
			const EsGameListKeys keys = { bit(pressed, 0), bit(pressed, 1), bit(pressed, 2), bit(pressed, 3), bit(pressed, 4), bit(pressed, 5), bit(pressed, 6), bit(pressed, 7) };
			check(nameOf(es_game_list_moved(&state, &keys)), old.input(keys), "another button");
		}

		for (const bool isWide : { true, false })
			for (const std::string left : { "left", "l2" })
			{
				std::vector<std::string> prompts;
				es_game_list_prompts(&state, isWide, left == "left", &prompts, addPrompt);
				const auto before = old.prompts(isWide, left);
				check(std::to_string(prompts.size()), std::to_string(before.size()), "length of the help bar");
				for (size_t i = 0; i < prompts.size() && i < before.size(); ++i)
					check(prompts[i], before[i], "help bar");
			}
	}
}   // namespace

int main()
{
	for (int state = 0; state < 128; ++state)
		checkState({ bit(state, 0), bit(state, 1), bit(state, 2), bit(state, 3), bit(state, 4), bit(state, 5), bit(state, 6) });

	for (const std::string name : { "back", "options", "gameoptions", "launch", "search", "savestates", "favorite", "random", "video", "manual", "map", "medias", "cheevos", "", "Back", "quit", "maps", "favorites" })
		check(nameOf(es_game_list_named(Utils::RustText::view(name))), OldListActions::onAction(name), "action " + name);

	if (failures == 0)
		printf("OK: the same as the C++ code, %d checks\n", checks);
	return failures == 0 ? 0 : 1;
}
