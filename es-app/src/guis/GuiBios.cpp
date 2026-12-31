#include "guis/GuiBios.h"

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "guis/GuiSettings.h"
#include "views/ViewController.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "components/ComponentGrid.h"
#include "components/MultiLineMenuEntry.h"
#include "components/ComponentTab.h"
#include "components/ButtonComponent.h"
#include "GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "SystemConf.h"
#include "es_rust_small_lists.h"
#include "utils/RustText.h"

#include <cstring>
#include <vector>

namespace
{
	std::string biosLabel(EsRowLabel label)
	{
		const std::string words = Utils::RustText::text(label.text);
		return label.isTranslated ? _(words.c_str()) : words;
	}
}   // namespace

void GuiBios::show(Window* window)
{
	window->pushGui(new GuiLoading<std::vector<BiosSystem>>(window, _("PLEASE WAIT"),
		[](auto gui) { return ApiSystem::getInstance()->getBiosInformations(); },
		[window](std::vector<BiosSystem> ra) 
	{ 
		if (ra.size() == 0)
			window->pushGui(new GuiMsgBox(window, biosLabel(es_missing_bios_none_found_label()), _("OK")));
		else
			window->pushGui(new GuiBios(window, ra)); 
	}));
}

GuiBios::GuiBios(Window* window, const std::vector<BiosSystem> bioses)
	: GuiComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 4)), mTabFilter(0)
{
	mBios = bioses;

	addChild(&mBackground);
	addChild(&mGrid);

	// Form background
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	// Title
	mTitle = std::make_shared<TextComponent>(mWindow, _("MISSING BIOS CHECK"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mGrid.setEntry(mTitle, Vector2i(0, 0), false, true);

	// Tabs
	mTabs = std::make_shared<ComponentTab>(mWindow);
	mTabs->addTab(_("Installed systems"));
	mTabs->addTab(_("All"));	

	mTabs->setCursorChangedCallback([&](const CursorState& /*state*/)
		{			
			if (mTabFilter != mTabs->getCursorIndex())
			{
				mTabFilter = mTabs->getCursorIndex();
				loadList();
			}
		});

	mGrid.setEntry(mTabs, Vector2i(0, 1), false, true);

	// Entries
	mList = std::make_shared<ComponentList>(mWindow);
	mList->setUpdateType(ComponentListFlags::UpdateType::UPDATE_ALWAYS);

	mGrid.setEntry(mList, Vector2i(0, 2), true, true);

	// Buttons
	std::vector<std::shared_ptr<ButtonComponent>> buttons;
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("REFRESH"), _("refresh"), [&] { refresh(); }));
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("BACK"), _("BACK"), [this] { delete this; }));

	mButtonGrid = makeButtonGrid(mWindow, buttons);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 3), true, false);

	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
		{
			if (config->isMappedLike("down", input)) { mGrid.setCursorTo(mList); mList->setCursorIndex(0); return true; }
			if (config->isMappedLike("up", input)) { mList->setCursorIndex(mList->size() - 1); mGrid.moveCursor(Vector2i(0, 1)); return true; }
			return false;
		});

	centerWindow();
	loadList();
}

void GuiBios::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	mGrid.setSize(mSize);

	const float titleHeight = mTitle->getFont()->getLetterHeight();
	const EsMissingBiosRows heights = es_missing_bios_rows(mSize.y(), Renderer::getScreenHeight(), titleHeight, mTabs->size() != 0, mButtonGrid->getSize().y());
	mGrid.setRowHeight(0, heights.row0);
	mGrid.setRowHeight(1, heights.row1);
	mGrid.setRowHeight(3, heights.row3);
}

void GuiBios::refresh()
{
	mWindow->pushGui(new GuiLoading<std::vector<BiosSystem>>(mWindow, _("PLEASE WAIT"),
		[](auto gui) { return ApiSystem::getInstance()->getBiosInformations(); },
		[this](std::vector<BiosSystem> ra) { mBios = ra; loadList(); }));
}

void GuiBios::loadList()
{
	mList->clear();

	if (mBios.size() == 0)
	{
		auto theme = ThemeData::getMenuTheme();
		std::shared_ptr<Font> font = theme->Text.font;
		unsigned int color = theme->Text.color;

		ComponentListRow row;
		auto text = std::make_shared<TextComponent>(mWindow, biosLabel(es_missing_bios_empty_label()), font, color);
		if (EsLocale::isRTL())
			text->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

		row.addElement(text, true);

		mList->addRow(row);
		centerWindow();
	}

	std::vector<EsText> knownNames;
	std::vector<EsText> knownFullNames;
	for (auto sys : SystemData::sSystemVector)
	{
		knownNames.push_back(Utils::RustText::view(sys->getName()));
		knownFullNames.push_back(Utils::RustText::view(sys->getFullName()));
	}

	const auto theme = ThemeData::getMenuTheme();
	for (const auto& systemBiosData : mBios)
	{
		std::string name;
		if (!es_missing_bios_page_group(Utils::RustText::view(systemBiosData.name), { knownNames.data(), knownNames.size() }, { knownFullNames.data(), knownFullNames.size() }, mTabFilter == 0, &name, Utils::RustText::append))
			continue;

		mList->addGroup(name, true);

		for (const auto& biosFile : systemBiosData.bios)
		{
			ComponentListRow row;

			auto icon = std::make_shared<TextComponent>(mWindow);
			icon->setText(Utils::RustText::text(es_missing_bios_file_icon(Utils::RustText::view(biosFile.status))));
			icon->setColor(theme->Text.color);
			icon->setFont(theme->Text.font);
			icon->setSize(theme->Text.font->getLetterHeight() * 1.5f, 0);
			row.addElement(icon, false);

			auto spacer = std::make_shared<GuiComponent>(mWindow);
			spacer->setSize(14, 0);
			row.addElement(spacer, false);

			std::string status = _(biosFile.status.c_str());
			es_missing_bios_sum(Utils::RustText::view(biosFile.md5), &status, Utils::RustText::append);

			auto line = std::make_shared<MultiLineMenuEntry>(mWindow, biosFile.path, status);
			row.addElement(line, true);

			mList->addRow(row);
		}
	}

	centerWindow();
}

void GuiBios::centerWindow()
{
	const EsMissingBiosPlacement place = es_missing_bios_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::ScreenSettings::fullScreenMenus());
	setSize(place.width, place.height);
	setPosition(place.x, place.y);
}

bool GuiBios::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	switch (es_missing_bios_key(input.value != 0, config->isMappedTo(BUTTON_BACK, input), config->isMappedTo("start", input)))
	{
	case EsMissingBiosKey::Close:
		delete this;
		return true;
	case EsMissingBiosKey::Refresh:
		refresh();
		return true;
	default:
		break;
	}

	if (mTabs->input(config, input))
		return true;

	return false;
}

std::vector<HelpPrompt> GuiBios::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts; // = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("REFRESH")));
	return prompts;
}
