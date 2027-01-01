// Misc game properties.
//
// Genre, sort name, players range and the bindable property map used by
// themes and storyboards.
#include "FileData.h"
#include "es_rust_app_custom_filters.h"
#include "es_rust_file_properties.h"
#include "utils/RustText.h"
#include "FileDataInternal.h"
#include "ControlCenter.h"
#include "GameLauncher.h"
#include "HotkeyExitWatcher.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommWork.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "AudioManager.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Log.h"
#include "MameNames.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "Window.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include <assert.h>
#include "SystemConf.h"
#include "InputManager.h"
#include "scrapers/ThreadedScraper.h"
#include "Gamelist.h"
#include "ApiSystem.h"
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <mutex>
#include "LangParser.h"
#include "resources/ResourceManager.h"
#include "RetroAchievements.h"
#include "SaveStateRepository.h"
#include "Genres.h"
#include "TextToSpeech.h"
#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "Paths.h"
#include "views/gamelist/GameNameFormatter.h"
#include "watchers/WatchersManager.h"

using namespace Utils::Platform;

void FileData::setSelectedGame()
{
	TextToSpeech::getInstance()->say(getName(), false);

	Scripting::fireEvent("game-selected", getSourceFileData()->getSystem()->getName(), getPath(), getName());

	std::string desc = getMetadata(MetaDataId::Desc);
	if (!desc.empty())
		TextToSpeech::getInstance()->say(desc, true);

	// A RomM game selected in any view: fetch its missing cover/media in the background
	Romm::onGameShown(this);
}

// Returns the metadata genre, or the first genre of the gamelist entry. The
// sort name is normalized for locale-aware comparison, and the bindable
// property map exposes these values to themes and storyboards. Player ranges
// accept the legacy "1-2" form as well as a single maximum value, which keeps
// old gamelists compatible. The property map is built once and shared by all
// files, so lookups stay cheap during theme binding.
std::string FileData::getGenre()
{
	const std::string resolved = Genres::genreStringFromIds(Utils::String::split(getMetadata(MetaDataId::GenreIds), ',', true));
	std::string genre;
	es_metadata_genre_with_fallback(getMetadata().fields(), Utils::RustText::view(resolved), &genre, Utils::RustText::append);
	return genre;
}

std::string FileData::getSortName() const
{
	std::string sortName;
	es_metadata_sort_name(getMetadata().fields(), const_cast<FileData*>(this), [](void* context, void* out, EsAppend append)
	    {
		    const std::string name = static_cast<FileData*>(context)->getName();
		    append(out, reinterpret_cast<const uint8_t*>(name.data()), name.size()); }, &sortName, Utils::RustText::append);
	return sortName;
}

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void filePropertyName(void*, void* file, void* out, EsAppend append)
	{
		appendText(static_cast<FileData*>(file)->getName(), out, append);
	}

	void filePropertyPath(void*, void* file, void* out, EsAppend append)
	{
		appendText(static_cast<FileData*>(file)->getPath(), out, append);
	}

	void filePropertyGenre(void*, void* file, void* out, EsAppend append)
	{
		appendText(static_cast<FileData*>(file)->getGenre(), out, append);
	}

	void filePropertyMediaPath(void*, void* file, uint8_t media, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		switch (media)
		{
		case ES_FILE_MEDIA_IMAGE:
			appendText(data->getImagePath(), out, append);
			break;
		case ES_FILE_MEDIA_THUMBNAIL:
			appendText(data->getThumbnailPath(false), out, append);
			break;
		case ES_FILE_MEDIA_VIDEO:
			appendText(data->getVideoPath(), out, append);
			break;
		case ES_FILE_MEDIA_MARQUEE:
			appendText(data->getMarqueePath(), out, append);
			break;
		default:
			break;
		}
	}

	void filePropertyDisplayName(void*, void* file, uint8_t name, void* out, EsAppend append)
	{
		FileData* data = static_cast<FileData*>(file);
		switch (name)
		{
		case ES_FILE_DISPLAY_NAME_FULL:
			appendText(GameNameFormatter(data->getSystem()).getDisplayName(data), out, append);
			break;
		case ES_FILE_DISPLAY_NAME_NO_FAVORITE:
			appendText(GameNameFormatter(data->getSystem()).getDisplayName(data, false, false), out, append);
			break;
		case ES_FILE_DISPLAY_NAME_NO_TAGS:
			appendText(GameNameFormatter(data->getSystem()).getDisplayName(data, false, false, false), out, append);
			break;
		default:
			break;
		}
	}

	void filePropertySystemFullName(void*, void* system, void* out, EsAppend append)
	{
		appendText(static_cast<SystemData*>(system)->getFullName(), out, append);
	}

	bool filePropertyFlag(void*, void* file, uint8_t flag)
	{
		FileData* data = static_cast<FileData*>(file);
		switch (flag)
		{
		case ES_FILE_FLAG_FAVORITE:
			return data->getFavorite();
		case ES_FILE_FLAG_HIDDEN:
			return data->getHidden();
		case ES_FILE_FLAG_KID_GAME:
			return data->getKidGame();
		case ES_FILE_FLAG_LIGHT_GUN:
			return data->isLightGunGame();
		case ES_FILE_FLAG_WHEEL:
			return data->isWheelGame();
		case ES_FILE_FLAG_TRACKBALL:
			return data->isTrackballGame();
		case ES_FILE_FLAG_SPINNER:
			return data->isSpinnerGame();
		case ES_FILE_FLAG_CHEEVOS:
			return data->hasCheevos();
		case ES_FILE_FLAG_REMOTE:
			return data->isRemote();
		case ES_FILE_FLAG_KEYBOARD_MAPPING:
			return data->hasKeyboardMapping();
		default:
			return false;
		}
	}

	bool filePropertyMetadataExists(void*, void* file, EsText key)
	{
		return static_cast<FileData*>(file)->getMetadata().exists(Utils::RustText::text(key));
	}

	void filePropertyMetadataValue(void*, void* file, EsText key, void* out, EsAppend append)
	{
		appendText(static_cast<FileData*>(file)->getMetadata().get(Utils::RustText::text(key)), out, append);
	}

	uint8_t filePropertyMetadataType(void*, void* file, EsText key)
	{
		return static_cast<uint8_t>(static_cast<FileData*>(file)->getMetadata().getType(Utils::RustText::text(key)));
	}

	bool filePropertyPreloadMedias(void*)
	{
		return Settings::getInstance()->getBool("PreloadMedias");
	}

	bool filePropertyExists(void*, EsText path)
	{
		return Utils::FileSystem::exists(Utils::RustText::text(path));
	}

	int64_t filePropertyToTime(void*, EsText text)
	{
		return static_cast<int64_t>(Utils::Time::DateTime(Utils::RustText::text(text)).getTime());
	}

	void filePropertyFormatTime(void*, int64_t time, EsText format, void* out, EsAppend append)
	{
		appendText(Utils::Time::timeToString(static_cast<time_t>(time), Utils::RustText::text(format)), out, append);
	}

	bool filePropertySaveStateEnabled(void*, void* file)
	{
		return SaveStateRepository::isEnabled(static_cast<FileData*>(file));
	}

	bool filePropertySaveStateExists(void*, void* file)
	{
		FileData* data = static_cast<FileData*>(file);
		return data->getSourceFileData()->getSystem()->getSaveStateRepository()->hasSaveStates(data);
	}

	uint8_t filePropertyType(void*, void* file)
	{
		return static_cast<uint8_t>(static_cast<FileData*>(file)->getType());
	}

	void* filePropertyParent(void*, void* file)
	{
		return static_cast<FileData*>(file)->getParent();
	}

	void* filePropertySystem(void*, void* file)
	{
		return static_cast<FileData*>(file)->getSystem();
	}

	void* filePropertySourceSystem(void*, void* file)
	{
		FileData* source = static_cast<FileData*>(file)->getSourceFileData();
		return source != nullptr ? source->getSystem() : nullptr;
	}

	bool filePropertyIsCollection(void*, void* system)
	{
		return static_cast<SystemData*>(system)->isCollection();
	}

	bool filePropertyIsGroupChild(void*, void* system)
	{
		return static_cast<SystemData*>(system)->isGroupChildSystem();
	}

	bool filePropertyIsGroup(void*, void* system)
	{
		return static_cast<SystemData*>(system)->isGroupSystem();
	}

	void* filePropertyParentGroup(void*, void* system)
	{
		return static_cast<SystemData*>(system)->getParentGroupSystem();
	}

	void filePropertyFolderViewMode(void*, void* system, void* out, EsAppend append)
	{
		appendText(static_cast<SystemData*>(system)->getFolderViewMode(), out, append);
	}

	void* filePropertyRootFolder(void*, void* system)
	{
		return static_cast<SystemData*>(system)->getRootFolder();
	}

	void* filePropertySystemBindable(void*, void* system)
	{
		if (system == nullptr)
			return nullptr;

		return static_cast<IBindable*>(static_cast<SystemData*>(system));
	}

	size_t filePropertyFolderChildCount(void*, void* folder)
	{
		return static_cast<FolderData*>(folder)->getChildCount();
	}

	void filePropertyFolderChildren(void*, void* folder, void* out, EsFileChildrenAdd add)
	{
		const std::vector<FileData*> children = static_cast<FolderData*>(folder)->getChildren();
		for (FileData* child : children)
			add(out, child);
	}

	bool filePropertyFolderUniqueGame(void*, void* folder)
	{
		return static_cast<FolderData*>(folder)->findUniqueGameForFolder() != nullptr;
	}

	bool filePropertyFolderVirtualDisplay(void*, void* folder)
	{
		return static_cast<FolderData*>(folder)->isVirtualFolderDisplay();
	}

	void filePropertyBreadcrumb(void*, void* folder, void* out, EsAppend append)
	{
		appendText(static_cast<FolderData*>(folder)->getBreadCrumbPath(), out, append);
	}

	const EsFilePropertiesHost& filePropertiesHost()
	{
		static const EsFilePropertiesHost host = {
			nullptr,
			filePropertyName,
			filePropertyPath,
			filePropertyGenre,
			filePropertyMediaPath,
			filePropertyDisplayName,
			filePropertySystemFullName,
			filePropertyFlag,
			filePropertyMetadataExists,
			filePropertyMetadataValue,
			filePropertyMetadataType,
			filePropertyPreloadMedias,
			filePropertyExists,
			filePropertyToTime,
			filePropertyFormatTime,
			filePropertySaveStateEnabled,
			filePropertySaveStateExists,
			filePropertyType,
			filePropertyParent,
			filePropertySystem,
			filePropertySourceSystem,
			filePropertyIsCollection,
			filePropertyIsGroupChild,
			filePropertyIsGroup,
			filePropertyParentGroup,
			filePropertyFolderViewMode,
			filePropertyRootFolder,
			filePropertySystemBindable,
			filePropertyFolderChildCount,
			filePropertyFolderChildren,
			filePropertyFolderUniqueGame,
			filePropertyFolderVirtualDisplay,
			filePropertyBreadcrumb,
		};
		return host;
	}
}   // namespace

BindableProperty FileData::getProperty(const std::string& name)
{
	const EsFilePropertiesHost& host = filePropertiesHost();
	std::string text;
	const EsFileProperty value = es_file_property(&host, this, Utils::RustText::view(name), &text, Utils::RustText::append);

	switch (value.kind)
	{
	case ES_FILE_PROPERTY_STRING:
		return BindableProperty(text, BindablePropertyType::String);
	case ES_FILE_PROPERTY_PATH:
		return BindableProperty(text, BindablePropertyType::Path);
	case ES_FILE_PROPERTY_INT:
		return BindableProperty(static_cast<int>(value.integer));
	case ES_FILE_PROPERTY_FLOAT:
		return BindableProperty(value.number);
	case ES_FILE_PROPERTY_BOOL:
		return BindableProperty(value.boolean);
	case ES_FILE_PROPERTY_BINDABLE:
		return BindableProperty(static_cast<IBindable*>(value.bindable));
	default:
		return BindableProperty::Null;
	}
}

IBindable* FileData::getBindableParent()
{
	const EsFilePropertiesHost& host = filePropertiesHost();
	return static_cast<IBindable*>(es_file_bindable_parent(&host, this));
}
