#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_GAME_VIEWS_H
#define ES_RUST_TESTS_REFERENCE_OLD_GAME_VIEWS_H

// The choices of ViewController, GridGameListView and DetailedContainer before Rust, on systems and games made for
// the tests. Only for the tests.

#include "MetaData.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace OldGameViews
{
	enum ImageSource
	{
		THUMBNAIL,
		IMAGE,
		MARQUEE,
		MARQUEEORTEXT,
		FANART,
		TITLESHOT,
		BOXART,
		CARTRIDGE,
		BOXBACK,
		MIX
	};
	enum GameListViewType
	{
		AUTOMATIC,
		BASIC,
		DETAILED,
		GRID,
		VIDEO,
		GAMECAROUSEL
	};
	constexpr unsigned int GAME = 1, FOLDER = 2;

	struct File
	{
		std::string image, thumbnail, marquee, video;
		std::map<MetaDataId, std::string> others;

		const std::string& getImagePath() const
		{
			return image;
		}
		const std::string& getThumbnailPath() const
		{
			return thumbnail;
		}
		const std::string& getMarqueePath() const
		{
			return marquee;
		}
		const std::string& getVideoPath() const
		{
			return video;
		}
		std::string getMetadata(MetaDataId id) const
		{
			auto it = others.find(id);
			return it == others.end() ? "" : it->second;
		}
	};

	// The files of the tests that are gone have this name
	inline bool exists(const std::string& path)
	{
		return !path.empty() && path != "gone";
	}

	struct Theme
	{
		std::map<std::string, std::string> views;   // and their base
		std::string byDefault;

		bool hasView(const std::string& name) const
		{
			return views.count(name) != 0;
		}
		bool isCustomView(const std::string& name) const
		{
			return hasView(name) && !views.at(name).empty();
		}
		std::string getCustomViewBaseType(const std::string& name) const
		{
			return hasView(name) ? views.at(name) : "";
		}
		std::string getDefaultView() const
		{
			return byDefault;
		}
	};

	struct System
	{
		std::shared_ptr<Theme> theme;
		std::string view;
		int grid = 0;
		std::vector<File*> files;

		std::shared_ptr<Theme> getTheme() const
		{
			return theme;
		}
		std::string getSystemViewMode() const
		{
			return view;
		}
		int getGridSizeOverride() const
		{
			return grid;
		}
		const System* getRootFolder() const
		{
			return this;
		}
		std::vector<File*> getFilesRecursive(unsigned int) const
		{
			return files;
		}
	};

	struct Settings
	{
		std::string view;
		int grid = 0;
	};

	struct Choice
	{
		GameListViewType type;
		std::string name;
		int grid;
	};

	inline Choice chooseView(const System* system, const Settings& settings)
	{
		bool themeHasGamecarouselView = system->getTheme()->hasView("gamecarousel");
		bool themeHasVideoView = system->getTheme()->hasView("video");
		bool themeHasGridView = system->getTheme()->hasView("grid");

		// decide type
		GameListViewType selectedViewType = AUTOMATIC;
		bool allowDetailedDowngrade = false;
		bool forceView = false;

		std::string viewPreference = settings.view;
		if (!system->getTheme()->hasView(viewPreference))
			viewPreference = "automatic";

		std::string customThemeName;
		int gridSizeOverride = settings.grid;
		if (viewPreference != "automatic" && !system->getSystemViewMode().empty() && system->getTheme()->hasView(system->getSystemViewMode()) && system->getSystemViewMode() != viewPreference)
			gridSizeOverride = 0;

		int bySystemGridOverride = system->getGridSizeOverride();
		if (bySystemGridOverride != 0)
			gridSizeOverride = bySystemGridOverride;

		if (!system->getSystemViewMode().empty() && system->getTheme()->hasView(system->getSystemViewMode()))
		{
			viewPreference = system->getSystemViewMode();
			forceView = true;
		}

		if (viewPreference == "automatic")
		{
			auto defaultView = system->getTheme()->getDefaultView();
			if (!defaultView.empty() && system->getTheme()->hasView(defaultView))
				viewPreference = defaultView;
		}

		if (system->getTheme()->isCustomView(viewPreference))
		{
			auto baseClass = system->getTheme()->getCustomViewBaseType(viewPreference);
			if (!baseClass.empty())   // this is a customView
			{
				customThemeName = viewPreference;
				viewPreference = baseClass;
			}
		}

		if (viewPreference.compare("basic") == 0)
			selectedViewType = BASIC;
		else if (viewPreference.compare("detailed") == 0)
		{
			auto defaultView = system->getTheme()->getDefaultView();
			if (!defaultView.empty() && system->getTheme()->hasView(defaultView) && defaultView != "detailed")
				allowDetailedDowngrade = true;

			selectedViewType = DETAILED;
		}
		else if (themeHasGridView && viewPreference.compare("grid") == 0)
			selectedViewType = GRID;
		else if (themeHasVideoView && viewPreference.compare("video") == 0)
			selectedViewType = VIDEO;
		else if (themeHasGamecarouselView && viewPreference.compare("gamecarousel") == 0)
			selectedViewType = GAMECAROUSEL;

		if (!forceView && (selectedViewType == AUTOMATIC || allowDetailedDowngrade))
		{
			selectedViewType = BASIC;

			if (system->getTheme()->getDefaultView() != "basic")
			{
				std::vector<File*> files = system->getRootFolder()->getFilesRecursive(GAME | FOLDER);
				for (auto it = files.cbegin(); it != files.cend(); it++)
				{
					if (!allowDetailedDowngrade && themeHasVideoView && !(*it)->getVideoPath().empty())
					{
						selectedViewType = VIDEO;
						break;
					}
					else if (!(*it)->getThumbnailPath().empty())
					{
						selectedViewType = DETAILED;

						if (!themeHasVideoView)
							break;
					}
				}
			}
		}

		return { selectedViewType == AUTOMATIC ? BASIC : selectedViewType, customThemeName, gridSizeOverride };
	}

	inline std::string transition(const std::string& chosen, const std::string& byTheme, bool hasTheme, bool isInstant)
	{
		std::string transition_style = chosen;

		// check <theme defaultTransition> value
		if ((transition_style.empty() || transition_style == "auto") && hasTheme)
		{
			auto defaultTransition = byTheme;
			if (!defaultTransition.empty() && defaultTransition != "auto")
				transition_style = defaultTransition;
		}

		if (isInstant)
			transition_style = "instant";

		if (transition_style == "fade & slide")
			transition_style = "slide";

		return transition_style == "fade" ? "fade" : transition_style == "slide" || transition_style == "auto" ? "slide"
		                                                                                                       : "instant";
	}

	// The lists from left to right
	inline std::vector<int> places(int count, int current)
	{
		std::vector<int> ids;
		int currentIndex = 0;

		for (int i = 0; i < count; i++)
		{
			if (i == current)
				currentIndex = ids.size();
			ids.push_back(i);
		}
		if (ids.size() > 2)
		{
			int rotateBy = (static_cast<int>(ids.size()) / 2) - currentIndex;
			if (rotateBy < 0)
				std::rotate(ids.begin(), ids.begin() - rotateBy, ids.end());
			else
				std::rotate(ids.rbegin(), ids.rbegin() + rotateBy, ids.rend());
		}
		return ids;
	}

	inline std::string beforeVideo(const File* file, ImageSource src)
	{
		std::string imagePath = file->getImagePath().empty() ? file->getThumbnailPath() : file->getImagePath();
		std::string snapShot = imagePath;

		if (src == TITLESHOT && exists(file->getMetadata(MetaDataId::TitleShot)))
			snapShot = file->getMetadata(MetaDataId::TitleShot);
		else if (src == BOXART && exists(file->getMetadata(MetaDataId::BoxArt)))
			snapShot = file->getMetadata(MetaDataId::BoxArt);
		else if (src == MARQUEE && !file->getMarqueePath().empty())
			snapShot = file->getMarqueePath();
		else if ((src == THUMBNAIL || src == BOXART) && !file->getThumbnailPath().empty())
			snapShot = file->getThumbnailPath();
		else if ((src == IMAGE || src == TITLESHOT) && !file->getImagePath().empty())
			snapShot = file->getImagePath();
		else if (src == FANART && exists(file->getMetadata(MetaDataId::FanArt)))
			snapShot = file->getMetadata(MetaDataId::FanArt);
		else if (src == CARTRIDGE && exists(file->getMetadata(MetaDataId::Cartridge)))
			snapShot = file->getMetadata(MetaDataId::Cartridge);
		else if (src == MIX && exists(file->getMetadata(MetaDataId::Mix)))
			snapShot = file->getMetadata(MetaDataId::Mix);

		return snapShot;
	}

	inline std::string ofTile(const File* file, ImageSource src)
	{
		if (src == ImageSource::IMAGE)
			return file->getImagePath();

		if (src == TITLESHOT && !file->getMetadata(MetaDataId::TitleShot).empty())
			return file->getMetadata(MetaDataId::TitleShot);
		else if (src == BOXART && !file->getMetadata(MetaDataId::BoxArt).empty())
			return file->getMetadata(MetaDataId::BoxArt);
		else if ((src == MARQUEE || src == ImageSource::MARQUEEORTEXT) && !file->getMarqueePath().empty())
			return file->getMarqueePath();
		else if ((src == IMAGE || src == TITLESHOT) && !file->getImagePath().empty())
			return file->getImagePath();
		else if (src == FANART && !file->getMetadata(MetaDataId::FanArt).empty())
			return file->getMetadata(MetaDataId::FanArt);
		else if (src == CARTRIDGE && !file->getMetadata(MetaDataId::Cartridge).empty())
			return file->getMetadata(MetaDataId::Cartridge);
		else if (src == MIX && !file->getMetadata(MetaDataId::Mix).empty())
			return file->getMetadata(MetaDataId::Mix);

		return file->getThumbnailPath();
	}

	inline std::string players(const std::string& value)
	{
		auto split = value.rfind('+');
		if (split != std::string::npos)
			return value.substr(0, split);

		split = value.rfind('-');
		if (split != std::string::npos)
			return value.substr(split + 1);

		std::string ret = value;

		int count = Utils::String::toInteger(value);

		if (count >= 10)
			ret = "9";
		else if (count == 0)
			ret = "1";

		return ret;
	}
}   // namespace OldGameViews

#endif   // ES_RUST_TESTS_REFERENCE_OLD_GAME_VIEWS_H
