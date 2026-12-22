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
#include "resources/TextureDataManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"
#include "watchers/NetworkStateWatcher.h"

static void _moveCursorInRange(int& value, int count, int sz)
{
	if (count >= sz)
		return;

	value += count;
	if (value < 0)
		value += sz;
	if (value >= sz)
		value -= sz;
}

int SystemView::moveCursorFast(bool forward)
{
	int mCursor = mCarousel.getCursorIndex();
	int cursor = mCursor;

	if (SystemData::IsManufacturerSupported && Settings::getInstance()->getString("SortSystems") == "manufacturer" && cursor >= 0 && cursor < (int)mEntries.size())
	{
		std::string man = mEntries[cursor].object->getSystemMetadata().manufacturer;

		int direction = forward ? 1 : -1;

		_moveCursorInRange(cursor, direction, mEntries.size());

		while (cursor != mCursor && mEntries[cursor].object->getSystemMetadata().manufacturer == man)
			_moveCursorInRange(cursor, direction, mEntries.size());

		if (!forward && cursor != mCursor)
		{
			// Find first item
			man = mEntries[cursor].object->getSystemMetadata().manufacturer;
			while (cursor != mCursor && mEntries[cursor].object->getSystemMetadata().manufacturer == man)
				_moveCursorInRange(cursor, -1, mEntries.size());

			_moveCursorInRange(cursor, 1, mEntries.size());
		}
	}
	else if (SystemData::IsManufacturerSupported && (Settings::getInstance()->getString("SortSystems") == "hardware" || Settings::getInstance()->getString("SortSystems") == "hardware-year") && cursor >= 0 && cursor < (int)mEntries.size())
	{
		std::string hwt = mEntries[mCursor].object->getSystemMetadata().hardwareType;

		int direction = forward ? 1 : -1;

		_moveCursorInRange(cursor, direction, mEntries.size());

		while (cursor != mCursor && mEntries[cursor].object->getSystemMetadata().hardwareType == hwt)
			_moveCursorInRange(cursor, direction, mEntries.size());

		if (!forward && cursor != mCursor)
		{
			// Find first item
			hwt = mEntries[cursor].object->getSystemMetadata().hardwareType;
			while (cursor != mCursor && mEntries[cursor].object->getSystemMetadata().hardwareType == hwt)
				_moveCursorInRange(cursor, -1, mEntries.size());

			_moveCursorInRange(cursor, 1, mEntries.size());
		}
	}
	else
		_moveCursorInRange(cursor, forward ? 10 : -10, mEntries.size());

	return cursor;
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

	for (auto& entry : mEntries)
		for (auto extra : entry.backgroundExtras)
			extra->update(deltaTime);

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
