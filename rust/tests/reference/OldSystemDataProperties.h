#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_DATA_PROPERTIES_H
#define ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_DATA_PROPERTIES_H

// The C++ code that es-utils/src/system_data_properties.rs replaced: the property table and
// getProperty of SystemData, as they were before the port. The systems, themes, filters and counts
// are the made-up ones of the test; the host methods of the test stand for the objects of ES.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace old_system_properties
{
	// IBindable, as much as the rules need of it
	struct Bindable
	{
		virtual ~Bindable() = default;
	};

	// BindableProperty of BindingManager.h
	struct BindableProperty
	{
		enum Kind : uint8_t
		{
			String = 0,
			Path = 1,
			Int = 2,
			Float = 3,
			Bool = 4,
			BindableKind = 5,
			Null = 6
		};

		uint8_t kind = Null;
		std::string text;
		int integer = 0;
		double number = 0;
		bool boolean = false;
		Bindable* bindable = nullptr;

		BindableProperty() = default;

		BindableProperty(const std::string& value, Kind valueKind = String)
		    : kind(valueKind), text(value)
		{
		}

		BindableProperty(const char* value)
		    : kind(value != nullptr ? String : Null), text(value != nullptr ? value : "")
		{
		}

		BindableProperty(int value)
		    : kind(Int), integer(value)
		{
		}

		BindableProperty(float value)
		    : kind(Float), number(static_cast<double>(value))
		{
		}

		BindableProperty(double value)
		    : kind(Float), number(value)
		{
		}

		BindableProperty(bool value)
		    : kind(Bool), boolean(value)
		{
		}

		BindableProperty(Bindable* value)
		    : kind(BindableKind), bindable(value)
		{
		}

		static const BindableProperty EmptyString;
	};

	inline const BindableProperty BindableProperty::EmptyString = BindableProperty("", BindableProperty::String);

	// Math::max of es-core/src/math/Misc.h, with the conversion of size_t to int that the old call made
	inline int maxInt(int a, int b)
	{
		return a > b ? a : b;
	}

	template <typename System>
	BindableProperty getProperty(System* sys, const std::string& name)
	{
		// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed property table
		static const std::map<std::string, std::function<BindableProperty(System*)>> properties = {
			{ "name", [](System* sys)
			    { return sys->getName(); } },
			{ "fullName", [](System* sys)
			    { return sys->getFullName(); } },
			{ "manufacturer", [](System* sys)
			    { return sys->getSystemMetadata().manufacturer; } },
			{ "theme", [](System* sys)
			    { return sys->getThemeFolder(); } },
			{ "releaseYear", [](System* sys)
			    { return sys->getSystemMetadata().releaseYear <= 0 ? std::string() : std::to_string(sys->getSystemMetadata().releaseYear); } },
			{ "hardwareType", [](System* sys)
			    { return sys->getSystemMetadata().hardwareType.empty() ? "system" : sys->getSystemMetadata().hardwareType; } },
			{ "command", [](System* sys)
			    { return sys->getSystemEnvData()->mLaunchCommand; } },
			{ "group", [](System* sys)
			    { return sys->getSystemEnvData()->mGroup; } },
			{ "collection", [](System* sys)
			    { return sys->isCollection(); } },
			{ "showManual", [](System* sys)
			    { return sys->getBoolSetting("ShowManualIcon"); } },
			{ "showSaveStates", [](System* sys)
			    { return sys->getBoolSetting("ShowSaveStates"); } },
			{ "showCheevos", [](System* sys)
			    { return sys->getShowCheevosIcon() && sys->getBoolSetting("ShowCheevosIcon"); } },
			{ "showFlags", [](System* sys)
			    { return sys->getShowFlags(); } },
			{ "showFavorites", [](System* sys)
			    { return sys->getShowFavoritesIcon(); } },
			{ "showGun", [](System* sys)
			    { return sys->getBoolSetting("ShowGunIconOnGames"); } },
			{ "showWheel", [](System* sys)
			    { return sys->getBoolSetting("ShowWheelIconOnGames"); } },
			{ "showTrackball", [](System* sys)
			    { return sys->getBoolSetting("ShowTrackballIconOnGames"); } },
			{ "showSpinner", [](System* sys)
			    { return sys->getBoolSetting("ShowSpinnerIconOnGames"); } },
			{ "showParentFolder", [](System* sys)
			    { return sys->getShowParentFolder(); } },
			{ "hasKeyboardMapping", [](System* sys)
			    { return sys->hasKeyboardMapping(); } },
			{ "isCheevosSupported", [](System* sys)
			    { return sys->isCheevosSupported(); } },
			{ "isNetplaySupported", [](System* sys)
			    { return sys->isNetplaySupported(); } },
			{ "hasfilter", [](System* sys)
			    { auto idx = sys->getIndex(false); return idx != nullptr && idx->isFiltered(); } },
			{ "filter", [](System* sys)
			    { auto idx = sys->getIndex(false); return (idx != nullptr && idx->isFiltered() ? idx->getDisplayLabel(true) : BindableProperty::EmptyString); } },
		};

		auto it = properties.find(name);
		if (it != properties.cend())
			return it->second(sys);

		if (name == "ascollection" || name == "asCollection")
			return sys->isCollection() ? BindableProperty(static_cast<Bindable*>(sys)) : BindableProperty();

		if (name == "random")
		{
			if (sys->mBindableRandom == nullptr)
				sys->mBindableRandom = sys->createRandom();

			return BindableProperty(static_cast<Bindable*>(sys->mBindableRandom));
		}

		if (name == "image" || name == "logo")
		{
			auto* theme = sys->getTheme();
			if (theme != nullptr)
			{
				const auto* logoElem = theme->getElement("system", "logo", "image");
				if (logoElem && logoElem->has("path"))
					return BindableProperty(logoElem->template get<std::string>("path"), BindableProperty::Path);

				return BindableProperty("", BindableProperty::Path);
			}
		}

		if (name == "subSystems")
		{
			if (sys->isCustomCollectionsBundle())
				return static_cast<int>(sys->getRootFolder()->getChildCount());

			return maxInt(1, static_cast<int>(sys->getGroupChildSystemNames(sys->getName()).size()));
		}

		// Statistics
		auto* info = sys->getGameCountInfo();
		if (info == nullptr)
			return BindableProperty();

		if (name == "total")
		{
			std::string text;
			if (es_system_total_text(info->totalGames, info->visibleGames, &text, Utils::RustText::append))
				return text;

			return info->totalGames;
		}

		if (name == "played")
			return info->playCount;

		if (name == "favorites")
			return info->favoriteCount;

		if (name == "hidden")
			return info->hiddenCount;

		if (name == "gamesPlayed")
			return info->gamesPlayed;

		if (name == "mostPlayed")
			return info->mostPlayed;

		if (name == "gameTime" && info->playTime != 0)
		{
			std::string timeText;
			es_system_game_time_text(info->playTime, &timeText, Utils::RustText::append);
			return timeText;
		}

		if (name == "lastPlayedDate")
		{
			// The old code built a Utils::Time::DateTime and formatted localtime("%x"); the test model
			// gives the same two steps so that the result does not depend on the machine's timezone.
			const std::string& value = info->lastPlayedDate;
			const int64_t time = sys->toTime(value);
			if (time != 0)
				return BindableProperty(sys->formatLocalDate(time), BindableProperty::String);

			return BindableProperty::EmptyString;
		}

		if (name == "lastPlayedDateTime")
		{
			const std::string& value = info->lastPlayedDate;
			if (sys->toTime(value) != 0)
				return info->lastPlayedDate;

			return BindableProperty::EmptyString;
		}

		return BindableProperty();
	}
}   // namespace old_system_properties

#endif   // ES_RUST_TESTS_REFERENCE_OLD_SYSTEM_DATA_PROPERTIES_H
