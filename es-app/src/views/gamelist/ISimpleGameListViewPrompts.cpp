// Help bar of the simple game list view. Rust chooses its entries (rust/es-utils/src/list_actions.rs).

#include "views/gamelist/ISimpleGameListView.h"

#include "LocaleES.h"
#include "renderers/Renderer.h"

namespace
{
	std::string nameOf(EsPromptButton button)
	{
		switch (button)
		{
		case EsPromptButton::LeftRight:
			return "left/right";
		case EsPromptButton::UpDown:
			return "up/down";
		case EsPromptButton::Back:
			return BUTTON_BACK;
		case EsPromptButton::Ok:
			return BUTTON_OK;
		case EsPromptButton::Select:
			return "select";
		case EsPromptButton::X:
			return "x";
		case EsPromptButton::Y:
			return "y";
		}
		return "";
	}

	std::string textOf(EsPromptText text)
	{
		switch (text)
		{
		case EsPromptText::None:
			return "";
		case EsPromptText::System:
			return _("SYSTEM");
		case EsPromptText::Choose:
			return _("CHOOSE");
		case EsPromptText::Back:
			return _("BACK");
		case EsPromptText::SaveStatesHold:
			return _("SAVESTATES (HOLD)");
		case EsPromptText::GameOptionsHold:
			return _("GAME OPTIONS (HOLD)");
		case EsPromptText::Options:
			return _("OPTIONS");
		case EsPromptText::GameOptions:
			return _("GAME OPTIONS");
		case EsPromptText::SaveStates:
			return _("SAVESTATES");
		case EsPromptText::Favorite:
			return _("FAVORITE");
		case EsPromptText::Search:
			return _("SEARCH");
		case EsPromptText::Random:
			return _("RANDOM");
		}
		return "";
	}

	void addPrompt(void* out, const EsGameListPrompt* prompt)
	{
		static_cast<std::vector<EsGameListPrompt>*>(out)->push_back(*prompt);
	}
}   // namespace

std::vector<HelpPrompt> ISimpleGameListView::getHelpPrompts()
{
	const EsGameListState state = actionState();
	std::vector<EsGameListPrompt> entries;
	es_game_list_prompts(&state, Renderer::getScreenProportion() > 1.4, getQuickSystemSelectLeftButton() == "left", &entries, addPrompt);

	std::vector<HelpPrompt> prompts;
	for (const EsGameListPrompt& entry : entries)
	{
		std::string text = textOf(entry.text);
		if (entry.held != EsPromptText::None)
			text += "/" + textOf(entry.held);

		std::function<void()> click;
		if (entry.action != EsGameListAction::None)
			click = [this, action = entry.action]
			{ run(action); };
		prompts.emplace_back(nameOf(entry.button), text, click);
	}
	return prompts;
}
