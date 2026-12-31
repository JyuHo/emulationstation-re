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
#include "watchers/NetworkStateWatcher.h"
#include "utils/RustTexts.h"
#include "es_rust.h"
#include "es_rust_ui_views.h"

int SystemView::moveCursorFast(bool forward)
{
	const int cursor = mCarousel.getCursorIndex();
	const int count = (int)mEntries.size();
	const std::string sort = Settings::getInstance()->getString("SortSystems");
	const EsFastGroup mode = es_systems_fast_group(Utils::RustText::view(sort), SystemData::IsManufacturerSupported, cursor, count);

	if (mode == EsFastGroup::TenFurther)
		return es_carousel_ten_further(cursor, forward, count);

	const bool byManufacturer = mode == EsFastGroup::Manufacturer;
	std::vector<std::string> groups;
	groups.reserve(count);
	for (const auto& entry : mEntries)
	{
		const auto& metadata = entry.object->getSystemMetadata();
		groups.push_back(byManufacturer ? metadata.manufacturer : metadata.hardwareType);
	}

	const auto views = Utils::RustText::views(groups);
	return (int)es_systems_to_group({ views.data(), views.size() }, cursor, forward);
}

// A new IP address refreshes the {global.ip} bindings of the theme
void SystemView::OnWatcherChanged(IWatcher* component)
{
	if (dynamic_cast<NetworkStateWatcher*>(component) != nullptr)
		mNetworkBindingsDirty = true;
}

void SystemView::update(int deltaTime)
{
	// watcher notifications arrive on a worker thread: refresh the theme here
	if (mNetworkBindingsDirty.exchange(false))
		updateExtraTextBinding();

	mCarousel.update(deltaTime);
	mSystemInfo.update(deltaTime);

	for (auto sb : mStaticBackgrounds)
		sb->update(deltaTime);

	updateVisibleExtras(deltaTime);
	showStage(es_systems_update(mStage.get(), deltaTime));

	GuiComponent::update(deltaTime);

	// Long press on the west button always selects a random system, matching the game list view.
	// It used to do so only when netplay was enabled, and otherwise just repeated the quick
	// search already bound to the short press.
	if (mYButton.isLongPressed(deltaTime))
		mCarousel.setCursor(SystemData::getRandomSystem());
}

void SystemView::updateExtraTextBinding()
{
	int mCursor = mCarousel.getCursorIndex();
	if (mCursor < 0 || mCursor >= (int)mEntries.size())
		return;

	auto system = getSelected();
	if (system == nullptr)
		return;

	for (auto extra : mEntries[mCursor].backgroundExtras)
		BindingManager::updateBindings(extra, system);
}
