// System view theme setup.
//
// reloadTheme() rebuilds the view elements and extras when a system changes,
// while onThemeChanged() applies the new theme to the carousel, info box and
// navigation bar. Element lookup helpers live in SystemViewThemeElements.cpp.
#include "views/SystemView.h"

#include <utility>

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

void SystemView::reloadTheme(SystemData* system)
{
	auto carousel = mCarousel.asCarousel();
	if (carousel == nullptr)
	{
		mCarousel.attach(newCarousel());

		mViewNeedsReload = true;
		populate();

		goToSystem(system, false);
		return;
	}

	const std::shared_ptr<ThemeData>& theme = system->getTheme();
	getViewElements(theme);

	int idx = -1;
	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		if (mEntries[i].object == system)
		{
			idx = i;
			break;
		}
	}

	if (idx < 0)
		return;

	auto logo = carousel->getLogo(idx);
	if (logo != nullptr)
	{
		if (logo->isKindOf<TextComponent>())
			logo->applyTheme(theme, "system", "logoText", ThemeFlags::FONT_PATH | ThemeFlags::FONT_SIZE | ThemeFlags::COLOR | ThemeFlags::FORCE_UPPERCASE | ThemeFlags::LINE_SPACING | ThemeFlags::TEXT);
		else if (logo->isKindOf<ImageComponent>())
			logo->applyTheme(theme, "system", "logo", ThemeFlags::COLOR | ThemeFlags::ALIGNMENT | ThemeFlags::VISIBLE);
	}

	loadExtras(system);
}

void SystemView::loadExtras(SystemData* system)
{
	auto it = std::find_if(mEntries.begin(), mEntries.end(), [system](const SystemViewData& ss)
	    { return ss.object == system; });
	if (it != mEntries.cend())
	{
		// delete any existing extras
		for (auto extra : it->backgroundExtras)
			delete extra;

		it->backgroundExtras.clear();
	}

	// make background extras
	auto extras = ThemeData::makeExtras(system->getTheme(), "system", mWindow);
	for (auto extra : extras)
	{
		if (extra->isKindOf<VideoComponent>())
		{
			auto elem = system->getTheme()->getElement("system", extra->getTag(), "video");
			if (elem != nullptr && elem->has("path") && Utils::String::startsWith(elem->get<std::string>("path"), "{random"))
				((VideoComponent*)extra)->setPlaylist(std::make_shared<SystemRandomPlaylist>(system, SystemRandomPlaylist::VIDEO));
			else if (elem != nullptr && elem->has("path") && Utils::String::toLower(Utils::FileSystem::getExtension(elem->get<std::string>("path"))) == ".m3u")
				((VideoComponent*)extra)->setPlaylist(std::make_shared<M3uPlaylist>(elem->get<std::string>("path")));

			continue;
		}

		if (extra->isKindOf<ImageComponent>())
		{
			auto elem = system->getTheme()->getElement("system", extra->getTag(), "image");
			if (elem != nullptr && elem->has("path") && Utils::String::startsWith(elem->get<std::string>("path"), "{random"))
			{
				std::string src = elem->get<std::string>("path");

				SystemRandomPlaylist::PlaylistType type = SystemRandomPlaylist::IMAGE;

				if (src == "{random:thumbnail}")
					type = SystemRandomPlaylist::THUMBNAIL;
				else if (src == "{random:marquee}")
					type = SystemRandomPlaylist::MARQUEE;
				else if (src == "{random:fanart}")
					type = SystemRandomPlaylist::FANART;
				else if (src == "{random:titleshot}")
					type = SystemRandomPlaylist::TITLESHOT;

				((ImageComponent*)extra)->setPlaylist(std::make_shared<SystemRandomPlaylist>(system, type));
			}
		}
	}

	// sort the extras by z-index
	std::stable_sort(extras.begin(), extras.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });

	if (it == mEntries.cend())
	{
		SystemViewData data;
		data.object = system;
		data.backgroundExtras = std::move(extras);
		mEntries.push_back(data);
	}
	else
		it->backgroundExtras = std::move(extras);

	SystemRandomPlaylist::resetCache();
}

void SystemView::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	LOG(LogDebug) << "SystemView::onThemeChanged()";

	mViewNeedsReload = true;
	populate();
}

//  Get the ThemeElements that make up the SystemView.
