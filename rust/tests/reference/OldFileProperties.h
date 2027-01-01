#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_FILE_PROPERTIES_H
#define ES_RUST_TESTS_REFERENCE_OLD_FILE_PROPERTIES_H

// The C++ code that es-utils/src/file_properties.rs replaced: the property table, getProperty and getBindableParent of
// FileData. The files, folders and systems are the made-up ones of the test.

#include "es_rust_game_properties.h"
#include "es_rust_text.h"
#include "utils/RustText.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace old_file_properties
{
	// FileType of FileData.h
	enum FileType : uint8_t
	{
		GAME = 1,
		FOLDER = 2,
		PLACEHOLDER = 3
	};

	// MetaDataType of MetaData.h
	enum MetaDataType : uint8_t
	{
		MD_STRING = 0,
		MD_INT = 1,
		MD_FLOAT = 2,
		MD_BOOL = 3,
		MD_MULTILINE_STRING = 4,
		MD_PATH = 5,
		MD_RATING = 6,
		MD_DATE = 7,
		MD_TIME = 8,
		MD_LIST = 9
	};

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

	using Utils::RustText::text;
	using Utils::RustText::view;

	inline std::string fileName(const std::string& path)
	{
		return text(es_path_file_name(view(path)));
	}

	inline std::string stem(const std::string& path)
	{
		return text(es_path_stem(view(path)));
	}

	// What the test model does where FileData asks GameNameFormatter, Settings or SaveStateRepository.
	template <typename File>
	Bindable* getBindableParent(File* file)
	{
		auto* sys = file->getSystem();

		auto* group = sys->getParentGroupSystem();

		if (group != nullptr && sys->isGroupChildSystem())
			return group;

		if (group != nullptr && group != sys)
		{
			std::string showFoldersMode = group->getFolderViewMode();
			if (showFoldersMode == "never")
				return group;

			if (showFoldersMode == "having multiple games")
			{
				for (const auto& child : group->getRootFolder()->getChildren())
				{
					if (child->getType() == FOLDER && ((File*)child)->getChildCount() == 1)
						if (((File*)child)->getChildren()[0] == file)
							return group;
				}
			}
		}

		File* parent = file->getParent();

		if (file->getPath() == "..")
		{
			if (sys->isCollection())
			{
				parent = sys->getRootFolder()->getParent();
				if (parent != nullptr)
					return parent->getSystem();
			}

			if (group != nullptr && sys->isGroupChildSystem())
				return group;
		}

		while (parent != nullptr)
		{
			sys = parent->getSystem();
			parent = parent->getParent();
		}

		return sys;
	}

	template <typename File>
	BindableProperty getProperty(File* file, const std::string& name)
	{
		// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed property table
		static const std::map<std::string, std::function<BindableProperty(File*)>> sFileProperties = {
			{ "name", [](File* file)
			    { return file->getName(); } },
			{ "rom", [](File* file)
			    { return BindableProperty(fileName(file->getPath()), BindableProperty::String); } },
			{ "stem", [](File* file)
			    { return BindableProperty(stem(file->getPath()), BindableProperty::String); } },
			{ "path", [](File* file)
			    { return BindableProperty(file->getPath(), BindableProperty::Path); } },
			{ "image", [](File* file)
			    { return BindableProperty(file->getImagePath(), BindableProperty::Path); } },
			{ "thumbnail", [](File* file)
			    { return BindableProperty(file->getThumbnailPath(false), BindableProperty::Path); } },
			{ "video", [](File* file)
			    { return BindableProperty(file->getVideoPath(), BindableProperty::Path); } },
			{ "marquee", [](File* file)
			    { return BindableProperty(file->getMarqueePath(), BindableProperty::Path); } },
			{ "favorite", [](File* file)
			    { return file->getFavorite(); } },
			{ "hidden", [](File* file)
			    { return file->getHidden(); } },
			{ "kidGame", [](File* file)
			    { return file->getKidGame(); } },
			{ "gunGame", [](File* file)
			    { return file->isLightGunGame(); } },
			{ "wheelGame", [](File* file)
			    { return file->isWheelGame(); } },
			{ "trackballGame", [](File* file)
			    { return file->isTrackballGame(); } },
			{ "spinnerGame", [](File* file)
			    { return file->isSpinnerGame(); } },
			{ "cheevos", [](File* file)
			    { return file->hasCheevos(); } },
			{ "remote", [](File* file)
			    { return file->isRemote(); } },
			{ "genre", [](File* file)
			    { return file->getGenre(); } },
			{ "hasKeyboardMapping", [](File* file)
			    { return file->hasKeyboardMapping(); } },
			{ "systemName", [](File* file)
			    { return file->getSourceFileData()->getSystem()->getFullName(); } },
			{ "fullName", [](File* file)
			    { return file->getDisplayName(true, true, true); } },
			{ "fullNameNoFavorite", [](File* file)
			    { return file->getDisplayName(false, false, true); } },
			{ "fullNameNoTags", [](File* file)
			    { return file->getDisplayName(false, false, false); } },
		};

		auto it = sFileProperties.find(name);
		if (it != sFileProperties.cend())
			return it->second(file);

		if (name == "nameShort" || name == "nameExtra")
		{
			const std::string gameName = file->getName();
			const size_t place = es_game_extra_place(view(gameName));
			return name == "nameShort" ? BindableProperty(gameName.substr(0, place)) : BindableProperty(gameName.substr(place));
		}

		if (name == "collection")
		{
			if (file->getSystem()->isCollection() || file->getSystem()->isGroupChildSystem())
			{
				File* parent = file->getParent();

				if (file->getType() == FOLDER)
				{
					if (parent != nullptr && (parent->getSystem()->isCollection() || file->getSystem()->isGroupChildSystem() || file->getSystem()->isGroupSystem()))
						return BindableProperty(parent->getSystem());
				}

				if (file->getSystem()->isGroupChildSystem() && parent != nullptr)
				{
					auto group = file->getSystem()->getParentGroupSystem();
					if (group != nullptr)
					{
						std::string showFoldersMode = group->getFolderViewMode();
						if (showFoldersMode == "never")
							return BindableProperty(getBindableParent(file));
						else if (showFoldersMode == "having multiple games" && parent && parent->findUniqueGameForFolder() != nullptr)
							return BindableProperty(getBindableParent(file));
					}
				}

				if (file->getSystem()->isCollection() || file->getSystem()->isGroupChildSystem() || file->getSystem()->isGroupSystem())
					return BindableProperty(file->getSystem());
			}

			return BindableProperty();
		}

		if (name == "system")
		{
			auto sys = file->getSourceFileData()->getSystem();
			if (file->getPath() == ".." && sys->isGroupChildSystem())
			{
				auto group = sys->getParentGroupSystem();
				if (group != nullptr)
					sys = group;
			}

			return BindableProperty(sys);
		}

		if (name == "directory")
		{
			if (!file->getSystem()->isCollection() && file->getSystem()->isGroupChildSystem())
			{
				auto group = file->getSystem()->getParentGroupSystem();
				if (group != nullptr)
					return BindableProperty::EmptyString;
			}

			std::string showFoldersMode = file->getSystem()->getFolderViewMode();
			if (showFoldersMode == "never")
				return BindableProperty::EmptyString;

			auto parent = file->getParent();
			if (parent != nullptr)
			{
				if (showFoldersMode == "having multiple games")
				{
					auto fd = parent->findUniqueGameForFolder();
					if (fd != nullptr)
						return BindableProperty::EmptyString;
				}

				if (file->getSystem()->isCollection() && parent == file->getSystem()->getRootFolder())
					return BindableProperty::EmptyString;

				if (!parent->isVirtualFolderDisplay())
					return parent->getBreadCrumbPath();
			}

			return BindableProperty::EmptyString;
		}

		if (name == "type")
		{
			switch (file->getType())
			{
			case FOLDER:
				return BindableProperty("folder", BindableProperty::String);
			case PLACEHOLDER:
				return BindableProperty("placeholder", BindableProperty::String);
			default:
				return BindableProperty("game", BindableProperty::String);
			}
		}

		if (name == "stars")
		{
#define RATINGSTAR "\xEF\x80\x85"
			const int stars = es_game_stars(view(file->getMetadata().get("rating")));

			std::string str;
			for (int i = 0; i < stars; i++)
				str += RATINGSTAR;

			return BindableProperty(str);
#undef RATINGSTAR
		}

		if (name == "folder" || name == "isFolder")
			return BindableProperty(file->getType() == FOLDER);

		if (name == "virtualfolder")
			return BindableProperty(file->getType() == FOLDER && (file->getPath() == ".." || file->isVirtualFolderDisplay()));

		if (name == "placeHolder" || name == "isPlaceHolder" || name == "placeholder")
			return BindableProperty(file->getType() == PLACEHOLDER);

		if (name == "playerCount" || name == "playercount")
		{
			std::string part;
			const int count = es_game_players(view(file->getMetadata().get("players")), &part, Utils::RustText::append);
			if (count == 0)
				return BindableProperty(part);

			return BindableProperty(count);
		}

		if (name == "hasManual" || name == "hasmanual")
		{
			if (file->preloadMedias())
				return BindableProperty(!file->getMetadata().get("manual").empty() || !file->getMetadata().get("magazine").empty());

			return BindableProperty(file->exists(file->getMetadata().get("manual")) || file->exists(file->getMetadata().get("magazine")));
		}

		if (name == "hasSaveState" || name == "hassavestate" || name == "savestate")
		{
			bool hasSaveState = file->saveStateEnabled() && file->getSourceFileData()->getSystem()->hasSaveStates(file);
			return BindableProperty(hasSaveState);
		}

		if (name == "releaseyear" || name == "releaseYear")
		{
			std::string releaseDateMeta = file->getMetadata().get("releasedate");
			if (releaseDateMeta.empty())
				return BindableProperty(releaseDateMeta);

			auto date = file->dateTime(releaseDateMeta);
			if (!date.isValid())
				return BindableProperty(std::string());

			return BindableProperty(file->timeToString(date.getTime(), "%Y"));
		}

		auto& md = file->getMetadata();

		if (!md.exists(name))
			return BindableProperty();

		std::string finalValue = md.get(name);

		auto type = md.getType(name);

		switch (type)
		{
		case MD_PATH:
			return BindableProperty(finalValue, BindableProperty::Path);
		case MD_INT:
			return BindableProperty(es_text_to_integer(view(finalValue)));
		case MD_RATING:
			return BindableProperty(es_text_to_float(view(finalValue)));
		case MD_BOOL:
			return BindableProperty(finalValue == "1" || finalValue == "true");
		case MD_TIME:
		case MD_DATE:
			return BindableProperty(finalValue.empty() || finalValue == "0" ? "" : file->timeToString(file->dateTime(finalValue).getTime(), type == MD_TIME ? "%Y%m%dT%H%M%S" : "%Y%m%d"));
		default:
			break;
		}

		return BindableProperty(finalValue);
	}
}   // namespace old_file_properties

#endif   // ES_RUST_TESTS_REFERENCE_OLD_FILE_PROPERTIES_H
