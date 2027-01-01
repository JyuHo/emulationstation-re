// Navigation bar and pointer handling.
//
// The navigation bar shows the system name and, when the theme provides them,
// previous/next labels. The overload taking a selector lets the quick search
// and netplay pickers reuse the same bar. Mouse helpers translate clicks and
// wheel events into the same cursor moves as the pad, so both input paths
// stay consistent. hitTest() forwards to the carousel unless the navigation
// bar is currently visible, in which case the bar keeps priority.
#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"
#include "utils/RustText.h"
#include "es_rust_ui_layout.h"
#include "es_rust_ui_views.h"
#include "es_rust_ui_final_views.h"

void SystemView::showQuickSearch()
{
	SystemData* all = SystemData::getSystem("all");
	if (all != nullptr)
	{
		auto updateVal = [all](const std::string& newVal)
		{
			auto index = all->getIndex(true);

			index->resetFilters();
			index->setTextFilter(newVal);

			ViewController::get()->reloadGameListView(all);
			ViewController::get()->goToGameList(all, false);
		};

		if (Settings::getInstance()->getBool("UseOSK"))
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("QUICK SEARCH"), "", updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, _("QUICK SEARCH"), "", updateVal, false));
	}
}

void SystemView::showNetplay()
{
	if (!SystemData::isNetplayActivated() || !SystemConf::getInstance()->getBool("global.netplay"))
		return;

	if (!es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
		mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
	else
		mWindow->pushGui(new GuiNetPlay(mWindow));
}

namespace
{
	struct BarRow
	{
		std::string label;
		std::string description;
		int idx;
		bool selected;
	};

	void addBarRow(void* out, const EsBarEntry* entry) noexcept
	{
		auto* rows = static_cast<std::vector<BarRow>*>(out);
		rows->push_back({ Utils::RustText::text(entry->label), Utils::RustText::text(entry->description), entry->index, entry->selected });
	}
}   // namespace

bool SystemView::showNavigationBar()
{
	auto grid = mCarousel.asGrid();
	const bool hasGroups = grid && !grid->getGroupBy().empty();
	const std::string sortMode = Settings::getInstance()->getString("SortSystems");
	const EsBarKind kind = es_systems_bar_kind(Utils::RustText::view(sortMode), SystemData::IsManufacturerSupported, hasGroups);
	if (kind == EsBarKind::None)
		return false;

	std::string title;
	switch (kind)
	{
	case EsBarKind::Letter:
		title = _("GO TO LETTER");
		break;
	case EsBarKind::Manufacturer:
		title = _("GO TO MANUFACTURER");
		break;
	case EsBarKind::Hardware:
		title = _("GO TO HARDWARE");
		break;
	case EsBarKind::Decade:
		title = _("GO TO DECADE");
		break;
	case EsBarKind::None:
		return false;
	}

	mCarousel.stopScrolling();

	int mCursor = mCarousel.getCursorIndex();

	GuiSettings* gs = new GuiSettings(mWindow, title, "-----", nullptr, false, false);

	std::vector<EsBarSystem> systems;
	systems.reserve(SystemData::sSystemVector.size());
	SystemData* selectedSystem = getSelected();
	int selected = -1;
	for (size_t i = 0; i < SystemData::sSystemVector.size(); i++)
	{
		SystemData* system = SystemData::sSystemVector[i];
		const auto& metadata = system->getSystemMetadata();
		systems.push_back({ system->isVisible(), system->isCollection(), Utils::RustText::view(system->getFullName()),
		    Utils::RustText::view(metadata.manufacturer), Utils::RustText::view(metadata.hardwareType), metadata.releaseYear });
		if (system == selectedSystem)
			selected = (int)i;
	}

	std::vector<BarRow> rows;
	es_systems_bar_entries(kind, { systems.data(), systems.size() }, selected, Utils::RustText::view(_("COLLECTIONS")), Utils::RustText::view(_("Unknown")),
	    &rows, addBarRow);

	for (const BarRow& row : rows)
	{
		const int idx = row.idx;
		gs->getMenu().addWithDescription(row.label, row.description, nullptr, [this, mCursor, gs, idx]
		    {
			    mCarousel.moveSelectionBy(idx - mCursor);
			    mCarousel.moveSelectionBy(0);

			    auto pthis = this;

			    delete gs;

			    es_systems_forget(pthis->mStage.get());
			    pthis->onCursorChanged(CURSOR_STOPPED); }, "", row.selected);
	}

	float w = es_final_navigation_bar_width((float)Renderer::getScreenWidth(), ThemeData::getMenuTheme()->Text.font->sizeText("S").x());

	gs->getMenu().setSize(w, Renderer::getScreenHeight());

	gs->getMenu().animateTo(
	    Vector2f(-w, 0),
	    Vector2f(0, 0), AnimateFlags::OPACITY | AnimateFlags::POSITION);

	mWindow->pushGui(gs);
	return true;
}

bool SystemView::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	bool ret = GuiComponent::hitTest(x, y, parentTransform, pResult);

	const int mCursor = es_final_active_entry(mCarousel.getCursorIndex(), (int)mEntries.size());
	if (mCursor < 0)
		return ret;

	Transform4x4f trans = getTransform() * parentTransform;

	for (auto extra : mEntries[mCursor].backgroundExtras)
		ret |= extra->hitTest(x, y, trans, pResult);

	ret |= mCarousel.hitTest(x, y, trans, pResult);

	return ret;
}

bool SystemView::onMouseClick(int button, bool pressed, int x, int y)
{
	if (mCarousel.onMouseClick(button, pressed, x, y))
		return true;

	if (button == 2 && pressed)
		showQuickSearch();
	else if (button == 3 && pressed)
		showNavigationBar();

	return true;
}

void SystemView::onMouseMove(int x, int y)
{
	mCarousel.onMouseMove(x, y);
}

bool SystemView::onMouseWheel(int delta)
{
	return mCarousel.onMouseWheel(delta);
}

bool SystemView::onAction(const std::string& action)
{
	switch (es_systems_named_action(Utils::RustText::view(action)))
	{
	case EsSystemsNavAction::Netplay:
		showNetplay();
		return true;
	case EsSystemsNavAction::NavigationBar:
		showNavigationBar();
		return true;
	case EsSystemsNavAction::Search:
		showQuickSearch();
		return true;
	case EsSystemsNavAction::Launch:
		mCarousel.stopScrolling();
		ViewController::get()->goToGameList(getSelected());
		return true;
	case EsSystemsNavAction::Random:
		mCarousel.setCursor(SystemData::getRandomSystem());
		return true;
	case EsSystemsNavAction::Previous:
		mCarousel.moveSelectionBy(-1);
		return true;
	case EsSystemsNavAction::Next:
		mCarousel.moveSelectionBy(1);
		return true;
	case EsSystemsNavAction::Achievements:
		if (SystemConf::getInstance()->getBool("global.retroachievements") && !Settings::getInstance()->getBool("RetroachievementsMenuitem") && SystemConf::getInstance()->get("global.retroachievements.username") != "")
		{
			if (!es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
				mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
			else
				GuiRetroAchievements::show(mWindow);
		}
		return true;
	case EsSystemsNavAction::None:
		return false;
	}
	return false;
}
