// The callbacks of the system flags, settings, theme, filters, groups and bindables.
#include "SystemData.h"
#include "es_rust_system_data_properties.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "FileFilterIndex.h"
#include "ThemeData.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	SystemData* asSystem(void* system)
	{
		return static_cast<SystemData*>(system);
	}
}   // namespace

namespace SystemDataProperties
{
	// Launch command and group, from the environment of the system.
	void systemPropertyLaunchCommand(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		SystemEnvironmentData* env = data != nullptr ? data->getSystemEnvData() : nullptr;
		if (env != nullptr)
			appendText(env->mLaunchCommand, out, append);
	}

	void systemPropertyGroup(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		SystemEnvironmentData* env = data != nullptr ? data->getSystemEnvData() : nullptr;
		if (env != nullptr)
			appendText(env->mGroup, out, append);
	}

	// Flags and settings that the properties table reads.
	bool systemPropertyFlag(void*, void* system, uint8_t flag)
	{
		SystemData* data = asSystem(system);
		if (data == nullptr)
			return false;

		switch (flag)
		{
		case ES_SYSTEM_FLAG_COLLECTION:
			return data->isCollection();
		case ES_SYSTEM_FLAG_SHOW_CHEEVOS_ICON:
			return data->getShowCheevosIcon();
		case ES_SYSTEM_FLAG_SHOW_FAVORITES_ICON:
			return data->getShowFavoritesIcon();
		case ES_SYSTEM_FLAG_SHOW_PARENT_FOLDER:
			return data->getShowParentFolder();
		case ES_SYSTEM_FLAG_KEYBOARD_MAPPING:
			return data->hasKeyboardMapping();
		case ES_SYSTEM_FLAG_CHEEVOS_SUPPORTED:
			return data->isCheevosSupported();
		case ES_SYSTEM_FLAG_NETPLAY_SUPPORTED:
			return data->isNetplaySupported();
		default:
			return false;
		}
	}

	bool systemPropertyBoolSetting(void*, void* system, EsText name)
	{
		SystemData* data = asSystem(system);
		return data != nullptr && data->getBoolSetting(Utils::RustText::text(name));
	}

	int32_t systemPropertyShowFlags(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? data->getShowFlags() : 0;
	}

	// The path of the logo image of the system theme, or why there is none.
	uint8_t systemPropertyThemeLogo(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data == nullptr)
			return ES_SYSTEM_THEME_LOGO_NONE;

		const std::shared_ptr<ThemeData>& theme = data->getTheme();
		if (theme == nullptr)
			return ES_SYSTEM_THEME_LOGO_NONE;

		const ThemeData::ThemeElement* logo = theme->getElement("system", "logo", "image");
		if (logo != nullptr && logo->has("path"))
		{
			appendText(logo->get<std::string>("path"), out, append);
			return ES_SYSTEM_THEME_LOGO_PATH;
		}

		return ES_SYSTEM_THEME_LOGO_MISSING;
	}

	// The filter index of the system (not created), its state and its label.
	void* systemPropertyFilterIndex(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? data->getIndex(false) : nullptr;
	}

	bool systemPropertyFilterFiltered(void*, void* index)
	{
		FileFilterIndex* filter = static_cast<FileFilterIndex*>(index);
		return filter != nullptr && filter->isFiltered();
	}

	void systemPropertyFilterLabel(void*, void* index, void* out, EsAppend append)
	{
		FileFilterIndex* filter = static_cast<FileFilterIndex*>(index);
		if (filter != nullptr)
			appendText(filter->getDisplayLabel(true), out, append);
	}

	// Whether the system is the bundle of custom collections, and the counts of subsystems.
	bool systemPropertyIsCollectionsBundle(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr && data == CollectionSystemManager::get()->getCustomCollectionsBundle();
	}

	int32_t systemPropertyRootChildCount(void*, void* system)
	{
		SystemData* data = asSystem(system);
		FolderData* root = data != nullptr ? data->getRootFolder() : nullptr;
		return root != nullptr ? static_cast<int32_t>(root->getChildCount()) : 0;
	}

	size_t systemPropertyGroupChildCount(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? SystemData::getGroupChildSystemNames(data->getName()).size() : 0;
	}

	// The bindable of the system, and its random playlist created on first use.
	void* systemPropertySystemBindable(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? static_cast<IBindable*>(data) : nullptr;
	}

	void* systemPropertyRandomBindable(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? data->getRandomBindable() : nullptr;
	}
}   // namespace SystemDataProperties
