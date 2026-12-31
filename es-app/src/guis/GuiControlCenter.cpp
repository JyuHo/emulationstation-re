#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_ui_more.h"
#include "guis/GuiControlCenterColors.h"
#include "renderers/Renderer.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

#include <span>

namespace
{
	std::shared_ptr<TextComponent> makeText(GuiComponent* panel, Window* window, const std::string& text, const std::shared_ptr<Font>& font, unsigned int color, Alignment alignment = ALIGN_LEFT)
	{
		auto component = std::make_shared<TextComponent>(window, text, font, color, alignment);
		panel->addChild(component.get());
		return component;
	}

	std::shared_ptr<ImageComponent> makeImage(GuiComponent* panel, Window* window)
	{
		auto component = std::make_shared<ImageComponent>(window);
		panel->addChild(component.get());
		component->setVisible(false);
		return component;
	}
}   // namespace

GuiControlCenter::GuiControlCenter(Window* window, const std::string& game, const EsPanelOptions& options, int volume, const std::vector<ControlCenterSaveState>& saveStates, const Actions& actions)
    : GuiComponent(window), mPanel(es_panel_new(options, volume, static_cast<int>(saveStates.size()))), mActions(actions), mSaveStates(saveStates)
{
	const auto theme = ThemeData::getMenuTheme();
	mTitle = makeText(this, window, "", theme->Title.font, theme->Title.color);
	mTitle->setUppercase(true);
	mGame = makeText(this, window, game, theme->TextSmall.font, ControlCenterColors::dim());
	mHint = makeText(this, window, "", theme->TextSmall.font, ControlCenterColors::hint());
	mHint->setUppercase(true);
	mHint->setLineSpacing(1.15f);
	mEmptyStates = makeText(this, window, _("NO SAVE STATES"), theme->TextSmall.font, ControlCenterColors::dim());

	addRows();
	addShortcuts();
	addMemory(mRam, _("RAM"));
	addMemory(mVram, _("VRAM"));

	readMemory();
	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
}

void GuiControlCenter::addRows()
{
	const auto theme = ThemeData::getMenuTheme();
	const auto makeRow = [this, &theme](const std::string& label, float labelShare, unsigned int valueColor)
	{
		const Text value = labelShare == 1.0f ? nullptr : makeText(this, mWindow, "", theme->Text.font, valueColor, ALIGN_RIGHT);
		return MainRow{ makeText(this, mWindow, label, theme->Text.font, theme->Text.color), value, labelShare, valueColor };
	};
	const unsigned int color = theme->Text.color;
	std::vector<EsControlCenterMainRow> rows;
	es_control_center_main_rows(&rows, [](void* out, const EsControlCenterMainRow* row)
	    { static_cast<std::vector<EsControlCenterMainRow>*>(out)->push_back(*row); });
	for (size_t i = 0; i < rows.size() && i < mMainRows.size(); ++i)
		mMainRows[i] = makeRow(settingsRowText(rows[i].label), rows[i].share, rows[i].isDim ? ControlCenterColors::dim() : color);

	for (auto& row : mSaveRows)
		row = { makeText(this, mWindow, "", theme->TextSmall.font, color), makeImage(this, mWindow) };
}

void GuiControlCenter::addShortcuts()
{
	es_panel_shortcuts(this, [](void* context, EsRowLabel label, EsTexts buttons)
	    {
		const auto panel = static_cast<GuiControlCenter*>(context);
		const auto theme = ThemeData::getMenuTheme();
		Shortcut shortcut = { makeText(panel, panel->mWindow, settingsRowText(label), theme->TextSmall.font, theme->Text.color), {} };
		for (const auto& button : std::span(buttons.items, buttons.count))
		{
			const std::string name = Utils::RustText::text(button);
			shortcut.buttons.push_back(makeImage(panel, panel->mWindow));
			shortcut.buttons.back()->setImage(name.starts_with(":") ? name : InputConfig::buttonImage(name));
		}
		panel->mShortcuts.push_back(shortcut); });
}

void GuiControlCenter::addMemory(Memory& memory, const std::string& label)
{
	const auto theme = ThemeData::getMenuTheme();
	memory.label = makeText(this, mWindow, label, theme->TextSmall.font, ControlCenterColors::dim());
	memory.value = makeText(this, mWindow, "", theme->TextSmall.font, theme->Text.color, ALIGN_RIGHT);
}

void GuiControlCenter::setSaveStates(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mSaveStates = saveStates;
	es_panel_set_saves(&mPanel, static_cast<int>(saveStates.size()), saveStatesAvailable);
	refresh();
}

void GuiControlCenter::finishSaveState(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mSaveStates = saveStates;
	es_panel_saved(&mPanel, static_cast<int>(saveStates.size()), saveStatesAvailable);
	refresh();
}

std::vector<HelpPrompt> GuiControlCenter::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	es_panel_help(&mPanel, &prompts, [](void* prompts, EsText button, EsRowLabel label)
	    { static_cast<std::vector<HelpPrompt>*>(prompts)->emplace_back(Utils::RustText::text(button), settingsRowText(label)); });
	return prompts;
}
