#include "GuiSaveState.h"

// Save state manager: shows the existing states of the selected game as a grid, with the auto
// save, the incremental saves and the numbered slots. The player can launch a state, delete it or
// copy it to the next free slot; the grid is rebuilt after each change. The dialog also offers a
// fresh game and a new auto save when the emulator supports them. States are sorted with the
// active emulator first, then by creation date for incremental saves and by slot otherwise. The
// layout is built from a small inline theme so it follows the menu colours without requiring a
// dedicated theme file.

#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include "ApiSystem.h"
#include "HelpStyle.h"
#include "SystemConf.h"
#include "guis/GuiMsgBox.h"
#include "SaveStateRepository.h"
#include "SortOrders.h"

#include <algorithm>
#include <utility>
#include <vector>

#define WINDOW_HEIGHT Renderer::getScreenHeight() * 0.40f

static int slots = 6; // 5;

GuiSaveState::GuiSaveState(Window* window, FileData* game, const std::function<void(SaveState* state)>& callback) :
	GuiComponent(window), mGrid(nullptr), mTitle(nullptr),
	mBackground(window, ":/frame.png"), mLayout(window, Vector2i(3, 5))
{
	mGame = game;
	mRepository = game->getSourceFileData()->getSystem()->getSaveStateRepository();
	mRunCallback = callback;

	// Form background
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path); // ":/frame.png"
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
	
	float cellProportion = 1.77;
	float screenProportion = (float)Renderer::getScreenWidth() / (float)Renderer::getScreenHeight();

	float sh = (float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth());
	sh = (float) theme->TextSmall.font->getSize() / sh;

	std::string xml =
		"<theme defaultView=\"Tiles\">"
		"<formatVersion>7</formatVersion>"
		"<view name = \"grid\">"
		"<imagegrid name=\"gamegrid\">"
		"  <margin>0.01 0.02</margin>"
		"  <padding>0 0</padding>"
		"  <scrollDirection>horizontal</scrollDirection>"
		"  <autoLayout>" + std::to_string(slots * screenProportion / cellProportion) +" 1</autoLayout>"
		"  <autoLayoutSelectedZoom>1</autoLayoutSelectedZoom>"
		"  <animateSelection>false</animateSelection>"
		"  <centerSelection>false</centerSelection>"		
		"</imagegrid>"		
		"<gridtile name=\"default\">"
		"  <backgroundColor>FFFFFF00</backgroundColor>"
		"  <padding>8 8</padding>"
		"  <imageColor>FFFFFFFF</imageColor>"
		"</gridtile>"		
		"<gridtile name=\"selected\">"
		"  <backgroundColor>" + Utils::String::toHexString(theme->Text.selectorColor) + "</backgroundColor>"
		"</gridtile>"
		"<text name=\"gridtile\">"
		"  <color>" + Utils::String::toHexString(theme->Text.color) + "</color>"
		"  <backgroundColor>00000000</backgroundColor>"
		"  <fontPath>" + theme->Text.font->getPath() +"</fontPath>"
		"  <fontSize>" + std::to_string(sh) + "</fontSize>"
		"  <alignment>center</alignment>"
		"  <singleLineScroll>false</singleLineScroll>"
		"  <size>1 0.30</size>"
		"</text>"
		"<text name=\"gridtile:selected\">"
		"  <color>" + Utils::String::toHexString(theme->Text.selectedColor) + "</color>"
		"</text>"
		"<image name=\"gridtile.image\">"
		"  <linearSmooth>true</linearSmooth>"		
		"  <color>D0D0D0D0</color>"
		"  <roundCorners>0.02</roundCorners>"		
		"</image>"
		"<image name=\"gridtile.image:selected\">"
		"  <color>FFFFFFFF</color>"
		"</image>"
		"</view>"
		"</theme>";

	mTheme = std::shared_ptr<ThemeData>(new ThemeData());
	std::map<std::string, std::string> emptyMap;
	mTheme->loadFile("imageviewer", emptyMap, xml, false);

	//mGrid->setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	mGrid->applyTheme(mTheme, "grid", "gamegrid", 0);
	mGrid->setCursorChangedCallback([&](const CursorState& /*state*/) { updateHelpPrompts(); });

	loadGrid();
	centerWindow();
}

void GuiSaveState::loadGrid()
{
	mGrid->clear();
	mGrid->onSizeChanged(); // To Rebuild tiles

	bool supportsIncrementalSaveStates = SystemConf::getIncrementalSaveStates();
	bool incrementalSaveStates = supportsIncrementalSaveStates && mRepository->supportsIncrementalSaveStates();

	auto states = mRepository->getSaveStates(mGame);

	// The emulator that is used first, then the others
	std::vector<std::shared_ptr<SaveStateConfig>> otherConfigs;
	auto getOrder = [&](const SaveState* state)
	{
		SaveStateOrder order = { 0, incrementalSaveStates, state->creationDate.getTime(), state->slot };
		if (state->config == nullptr)
			return order;

		if (supportsIncrementalSaveStates)
			order.isIncremental = state->config->incremental;

		if (!state->config->isActiveConfig(mGame))
		{
			auto it = std::find_if(otherConfigs.begin(), otherConfigs.end(), [&](const auto& config)
			    { return config->equals(state->config); });
			order.emulator = 1 + (int)(it - otherConfigs.begin());
			if (it == otherConfigs.end())
				otherConfigs.push_back(state->config);
		}
		return order;
	};

	states.erase(std::remove(states.begin(), states.end(), nullptr), states.end());
	std::vector<std::pair<SaveStateOrder, SaveState*>> sorted;
	for (auto state : states)
		sorted.emplace_back(getOrder(state), state);
	std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b)
	    { return a.first < b.first; });
	std::transform(sorted.begin(), sorted.end(), states.begin(), [](const auto& item)
	    { return item.second; });

	mGrid->add(_("START NEW GAME"), ":/freeslot.svg", SaveStateItem(mRepository->getDefaultNewGameSaveState()));

	if (mRepository->supportsAutoSave() && mGame->getCurrentGameSetting("autosave") == "1")
	{
		auto autoSave = std::find_if(states.cbegin(), states.cend(), [](SaveState* x) { return x->slot == -1; });
		if (autoSave == states.cend())
			mGrid->add(_("START NEW AUTO SAVE"), ":/freeslot.svg", SaveStateItem(mRepository->getDefaultAutoSaveSaveState()));
	}

	for (auto item : states)
	{
		std::string coreinfo;
		
		if (item->config != nullptr && !item->config->emulator.empty() && !item->config->isActiveConfig(mGame))
		{
			if (item->config->core.empty() || item->config->emulator == item->config->core)
				coreinfo = std::string("\r\n") + item->config->emulator;
			else
				coreinfo = std::string("\r\n") + item->config->emulator + ": " + item->config->core;
		}

		std::string image = item->getScreenShot();
		if (image.empty() && mGame != nullptr)
			image = mGame->getImagePath();

		bool incremental = incrementalSaveStates;
		if (item->config != nullptr)
			incremental = item->config->incremental;

		if (item->slot == -1)
			mGrid->add(_("AUTO SAVE") + std::string("\r\n") + item->creationDate.toLocalTimeString() + coreinfo, image, SaveStateItem(item));
		else if (supportsIncrementalSaveStates && incremental)
			mGrid->add(item->creationDate.toLocalTimeString() + coreinfo, image, SaveStateItem(item));
		else
			mGrid->add(_("SLOT") + std::string(" ") + std::to_string(item->slot) + std::string("\r\n") + item->creationDate.toLocalTimeString() + coreinfo, image, SaveStateItem(item));
	}
}

void GuiSaveState::onSizeChanged()
{	
	GuiComponent::onSizeChanged();

	float helpSize = 0.02;

	if (Settings::getInstance()->getBool("ShowHelpPrompts"))
	{
		HelpStyle help;
		help.applyTheme(mTheme, "system");

		const float height = Math::round(help.font->getLetterHeight() * 1.25f);

		float helpBottomSpace = 0; // Renderer::getScreenHeight() - helpBottom;

		float helpTop = help.position.y() - (height * mOrigin.y()); // +height / 2;
		
		helpSize = helpTop;
		helpSize = Renderer::getScreenHeight() - helpSize + helpBottomSpace;
		helpSize = helpSize / mSize.y() + 0.06;
	}

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mLayout.setColWidthPerc(0, 0.01);
	mLayout.setColWidthPerc(2, 0.01);

	mLayout.setRowHeightPerc(0, 0.02);

	if (mTitle != nullptr &&  mTitle->getFont() != nullptr)
		mLayout.setRowHeightPerc(1, mTitle->getFont()->getHeight(2.0f) / mSize.y());

	mLayout.setRowHeightPerc(2, 0.02);
	mLayout.setRowHeightPerc(4, helpSize );

	mLayout.setSize(mSize);
}

void GuiSaveState::centerWindow()
{
	setSize(Renderer::getScreenWidth(), WINDOW_HEIGHT);
	animateTo(
		Vector2f((Renderer::getScreenWidth() - getSize().x()) / 2, Renderer::getScreenHeight()),
		Vector2f((Renderer::getScreenWidth() - getSize().x()) / 2, Renderer::getScreenHeight() - WINDOW_HEIGHT),
		AnimateFlags::OPACITY | AnimateFlags::POSITION);
}

bool GuiSaveState::input(InputConfig* config, Input input)
{
	if (input.value != 0 && (config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo("l3", input)))
	{
		delete this;
		return true;
	}

	if (input.value != 0 && config->isMappedTo(BUTTON_OK, input))
	{
		if (mGrid->size())
		{
			const SaveStateItem& item = mGrid->getSelected();
			mRunCallback(item.saveState);
		}

		delete this;
		return true;
	}

	if (input.value != 0 && config->isMappedTo("y", input))
	{
		if (hasFile())
		{
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE YOU WANT TO DELETE THIS ITEM?"), _("YES"), 
				[this]
				{
					
					const SaveStateItem& toDelete = mGrid->getSelected();
					auto conf = toDelete.saveState->config;

					toDelete.saveState->remove();

					SaveStateRepository::renumberSlots(mGame, conf);
				    reload();
				}, 
				_("NO"), nullptr));
		}

		return true;
	}
	
	if (input.value != 0 && config->isMappedTo("x", input))
	{
		if (mGrid->size())
		{
			const SaveStateItem& toCopy = mGrid->getSelected();
			
			int slot = mRepository->getNextFreeSlot(mGame, toCopy.saveState->config);
			if (slot < 0 && toCopy.saveState->config != nullptr)
				slot = toCopy.saveState->config->firstslot;
			if (slot >= 0)
			{				
				if (toCopy.saveState->copyToSlot(slot))
				{
					reload();
				}
			}
		}

		return true;
	}
	
	return GuiComponent::input(config, input);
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
	return mGrid->size() > 0 && !mGrid->getSelected().saveState->fileName.empty();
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
