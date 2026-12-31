#include "GuiSaveState.h"

// Save state manager: shows the existing states of the selected game as a grid, with the auto
// save, the incremental saves and the numbered slots. The player can launch a state, delete it or
// copy it to the next free slot; the grid is rebuilt after each change. The layout is built from a small inline theme so it follows the menu colours without requiring a
// dedicated theme file.

#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include "utils/RustText.h"
#include "ApiSystem.h"
#include "HelpStyle.h"
#include "guis/GuiMsgBox.h"
#include "SaveStateRepository.h"
#include "Settings.h"

#include <memory>

static int slots = 6; // 5;

static std::string themeOfTheGrid()
{
	const auto theme = ThemeData::getMenuTheme();
	const EsStateGridTheme settings = {
		slots,
		Renderer::getScreenWidth(),
		Renderer::getScreenHeight(),
		static_cast<float>(theme->TextSmall.font->getSize()),
		Utils::RustText::view(theme->Text.font->getPath()),
		theme->Text.selectorColor,
		theme->Text.color,
		theme->Text.selectedColor,
	};
	std::string themeXml;
	es_state_grid_theme(&settings, &themeXml, Utils::RustText::append);
	return themeXml;
}

GuiSaveState::GuiSaveState(Window* window, FileData* game, const std::function<void(SaveState* state)>& callback)
    : GuiComponent(window), mGrid(nullptr), mTitle(nullptr),
      mBackground(window, ":/frame.png"), mLayout(window, Vector2i(3, 5))
{
	mGame = game;
	mRepository = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	mRunCallback = callback;

	// Form background
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);   // ":/frame.png"
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mTitle = std::make_shared<TextComponent>(mWindow, _("SAVESTATE MANAGER"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mLayout.setEntry(mTitle, Vector2i(1, 1), false, true);

	mGrid = std::make_shared<ImageGridComponent<SaveStateItem>>(mWindow);
	mLayout.setEntry(mGrid, Vector2i(1, 3), true, true);

	addChild(&mBackground);
	addChild(&mLayout);

	mTheme = std::shared_ptr<ThemeData>(new ThemeData());
	std::map<std::string, std::string> emptyMap;
	mTheme->loadFile("imageviewer", emptyMap, themeOfTheGrid(), false);

	//mGrid->setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	mGrid->applyTheme(mTheme, "grid", "gamegrid", 0);
	mGrid->setCursorChangedCallback([&](const CursorState& /*state*/) { updateHelpPrompts(); });

	loadGrid();
	centerWindow();
}

void GuiSaveState::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	const bool showHelp = Settings::getInstance()->getBool("ShowHelpPrompts");
	float helpY = 0.0f;
	float helpLetterHeight = 0.0f;
	if (showHelp)
	{
		HelpStyle help;
		help.applyTheme(mTheme, "system");
		helpY = help.position.y();
		helpLetterHeight = help.font->getLetterHeight();
	}

	const bool hasTitle = mTitle != nullptr && mTitle->getFont() != nullptr;
	const EsStateWindowInputs input = { mSize.y(), Renderer::getScreenHeight(), mOrigin.y(), hasTitle, hasTitle ? mTitle->getFont()->getHeight(2.0f) : 0.0f, showHelp, helpY, helpLetterHeight };
	const EsStateWindowLayout layout = es_state_window_layout(&input);

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mLayout.setColWidthPerc(0, layout.col0);
	mLayout.setColWidthPerc(2, layout.col2);
	mLayout.setRowHeightPerc(0, layout.row0);
	if (hasTitle)
		mLayout.setRowHeightPerc(1, layout.row1);
	mLayout.setRowHeightPerc(2, layout.row2);
	mLayout.setRowHeightPerc(4, layout.row4);
	mLayout.setSize(mSize);
}

void GuiSaveState::centerWindow()
{
	const EsStateCenterAnimation animation = es_state_center_animation(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	setSize(animation.width, animation.height);
	animateTo(
	    Vector2f(animation.fromX, animation.fromY),
	    Vector2f(animation.toX, animation.toY),
	    AnimateFlags::OPACITY | AnimateFlags::POSITION);
}

bool GuiSaveState::input(InputConfig* config, Input input)
{
	const bool isDown = input.value != 0;
	const EsStateAction action = es_state_input_action(isDown, config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo("l3", input), config->isMappedTo(BUTTON_OK, input), config->isMappedTo("y", input), config->isMappedTo("x", input));
	switch (action)
	{
	case EsStateAction::Close:
		delete this;
		return true;
	case EsStateAction::Launch:
		if (mGrid->size())
		{
			const SaveStateItem& item = mGrid->getSelected();
			mRunCallback(item.saveState);
		}

		delete this;
		return true;
	case EsStateAction::Delete:
		if (hasFile())
		{
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE YOU WANT TO DELETE THIS ITEM?"), _("YES"), [this]
			    {
				    const SaveStateItem& toDelete = mGrid->getSelected();
				    auto conf = toDelete.saveState->config;

				    toDelete.saveState->remove();

				    SaveStateRepository::renumberSlots(mGame, conf);
				    reload(); }, _("NO"), nullptr));
		}
		return true;
	case EsStateAction::Copy:
		if (mGrid->size())
		{
			const SaveStateItem& toCopy = mGrid->getSelected();

			const auto& conf = toCopy.saveState->config;
			const int nextFree = mRepository->getNextFreeSlot(mGame, conf);
			int slot = 0;
			if (es_state_copy_slot(nextFree, conf != nullptr ? conf->firstslot : 0, conf != nullptr, &slot))
			{
				if (toCopy.saveState->copyToSlot(slot))
					reload();
			}
		}
		return true;
	default:
		return GuiComponent::input(config, input);
	}
}

// After a change of the files
void GuiSaveState::reload()
{
	mRepository->refresh();
	loadGrid();
	updateHelpPrompts();
}

// The tiles that start a game have none
bool GuiSaveState::hasFile() const
{
	const bool hasTile = mGrid->size() > 0;
	return es_state_has_file(hasTile, hasTile && !mGrid->getSelected().saveState->fileName.empty());
}

std::vector<HelpPrompt> GuiSaveState::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK"), [&] { delete this; }));
	prompts.push_back(HelpPrompt(BUTTON_OK, _("LAUNCH")));

	if (hasFile())
	{
		prompts.push_back(HelpPrompt("y", _("DELETE")));
		prompts.push_back(HelpPrompt("x", _("COPY TO FREE SLOT")));
	}

	return prompts;
}

bool GuiSaveState::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult) pResult->push_back(this); // Always return this as it's a fake fullscreen, so we always have click events
	GuiComponent::hitTest(x, y, parentTransform, pResult);
	return true;
}

bool GuiSaveState::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mBackground.isMouseOver())
	{
		delete this;
		return true;
	}

	return (button == 1);
}
