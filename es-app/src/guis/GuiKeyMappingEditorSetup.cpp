#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "es_rust_ui_more.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

void GuiKeyMappingEditor::setupUI()
{
	addChild(&mBackground);
	addChild(&mGrid);

	// Form background
	const auto& theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	// Title
	mHeaderGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(1, 5));

	mTitle = std::make_shared<TextComponent>(mWindow, _("PAD TO KEYBOARD CONFIGURATION"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mSubtitle = std::make_shared<TextComponent>(mWindow, _("SELECT ACTIONS TO CHANGE"), theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);

	if (!mEditable)
		mSubtitle->setText("");

	mHeaderGrid->setEntry(mTitle, Vector2i(0, 1), false, true);
	mHeaderGrid->setEntry(mSubtitle, Vector2i(0, 3), false, true);

	mGrid.setEntry(mHeaderGrid, Vector2i(0, 0), false, true);

	// Tabs
	mTabs = std::make_shared<ComponentTab>(mWindow);
	mGrid.setEntry(mTabs, Vector2i(0, 1), false, true);

	// Entries
	mList = std::make_shared<ComponentList>(mWindow);
	mGrid.setEntry(mList, Vector2i(0, 2), true, true);

	// Buttons
	std::vector<std::shared_ptr<ButtonComponent>> buttons;

	if (mEditable)
	{
		buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("SAVE"), _("SAVE"), [this]
		    { save(); delete this; }));

		if (mMapping.isValid())
			buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("DELETE"), _("DELETE"), [this]
			    { deleteMapping(); }));

		buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CANCEL"), _("CANCEL"), [this]
		    { delete this; }));
	}
	else
		buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CLOSE"), _("CLOSE"), [this]
		    { delete this; }));

	mButtonGrid = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		if (config->isMappedLike("down", input))
		{
			mGrid.setCursorTo(mList);
			mList->setCursorIndex(0);
			return true;
		}

		if (config->isMappedLike("up", input))
		{
			mList->setCursorIndex(mList->size() - 1);
			mGrid.moveCursor(Vector2i(0, 1));
			return true;
		}

		return false; });

	es_key_tabs(mEditable, !mMapping.getPlayer(1).mappings.empty(), !mMapping.getPlayer(2).mappings.empty(), !mMapping.getPlayer(3).mappings.empty(), this,
	    [](void* out, EsRowLabel label, EsText id, bool isFirst)
	    {
		    auto* page = static_cast<GuiKeyMappingEditor*>(out);
		    page->mTabs->addTab(settingsRowText(label), Utils::RustText::text(id), isFirst);
	    });

	mTabs->setCursorChangedCallback([this](const CursorState&)
	    {
		mPlayer = Utils::String::toInteger(mTabs->getSelected());
		loadList(false); });

	mList->setCursorChangedCallback([this](const CursorState&)
	    { updateHelpPrompts(); });
}
