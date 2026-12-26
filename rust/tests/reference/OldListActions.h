#pragma once

// update, input, onAction and getHelpPrompts of ISimpleGameListView before the Rust port, for
// list_actions_parity_tests.cpp. What they called is given back by its name.

#include "es_rust_game_list.h"

#include <string>
#include <vector>

struct OldListActions
{
	EsGameListState state;

	// The name of a long press
	std::string held(int button) const
	{
		if (button == 0)
		{
			if (state.optionsAtNorth)
				return "saves";
			else
				return "game options";
		}

		if (button == 1)
			return "filter favorites";

		if (button == 2)
			return "random";

		if (state.isKid && state.hasSaves)
		{
			if (state.optionsAtNorth)
				return "game options";
			else
				return "saves";
		}
		else if (!state.isKid && state.isOfGames)
			return "toggle favorite";
		return "";
	}

	std::string pressed(int button) const
	{
		if (button == 0)
			return "launch";
		if (button == 2)
			return "search";
		if (button == 3)
		{
			if (state.optionsAtNorth)
				return "game options";
			else
				return "saves";
		}
		return "list options";
	}

	std::string input(const EsGameListKeys& keys) const
	{
		if (keys.isButton)
			return "";
		if (keys.isReleased)
			return "pass";
		if (keys.l3)
			return "saves";
		if (keys.back)
			return "back";
		else if ((state.quickSystem && keys.next) || (!state.quickLetter && keys.r2))
			return state.isPopup ? "" : "next system";
		else if ((state.quickSystem && keys.previous) || (!state.quickLetter && keys.l2))
			return state.isPopup ? "" : "previous system";
		else if (state.quickLetter && keys.l2)
			return "previous letter";
		else if (state.quickLetter && keys.r2)
			return "next letter";
		return "pass";
	}

	static std::string onAction(const std::string& action)
	{
		if (action == "back")
			return "back";
		if (action == "options")
			return "list options";
		if (action == "gameoptions")
			return "game options";
		if (action == "launch")
			return "launch";
		if (action == "search")
			return "search";
		if (action == "savestates")
			return "saves";
		if (action == "favorite")
			return "filter favorites";
		if (action == "random")
			return "random";
		if (action == "video" || action == "manual" || action == "map" || action == "medias" || action == "cheevos")
			return action;
		return "pass";
	}

	// Each one: the button, the text and what a click does
	std::vector<std::string> prompts(bool isWide, const std::string& leftButton) const
	{
		std::vector<std::string> prompts;
		if (isWide)
		{
			if (!state.isPopup && state.quickSystem && leftButton == "left")
				prompts.emplace_back("left/right|SYSTEM|pass");

			prompts.emplace_back("up/down|CHOOSE|pass");
		}

		const bool invertNorthButton = state.optionsAtNorth;
		prompts.emplace_back("b|BACK|back");

		if (invertNorthButton)
			prompts.emplace_back("a|SAVESTATES (HOLD)|saves");
		else
			prompts.emplace_back("a|GAME OPTIONS (HOLD)|game options");

		if (!state.isKid)
			prompts.emplace_back("select|OPTIONS|list options");

		if (state.hasSaves)
		{
			if (invertNorthButton)
			{
				if (state.isKid)
					prompts.emplace_back("x|GAME OPTIONS|game options");
				else
					prompts.emplace_back("x|GAME OPTIONS/FAVORITE|game options");
			}
			else
			{
				if (state.isKid)
					prompts.emplace_back("x|SAVESTATES|saves");
				else
					prompts.emplace_back("x|SAVESTATES/FAVORITE|saves");
			}
		}
		else if (!state.isKid)
			prompts.emplace_back("x|FAVORITE|pass");

		prompts.emplace_back("y|SEARCH/RANDOM|search");
		return prompts;
	}
};
