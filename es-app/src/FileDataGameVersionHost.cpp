// The host that gives FileData, its system, its metadata and the folder index to the version rules of Rust.
#include "FileData.h"
#include "LocaleES.h"
#include "MameNames.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust_game_version_rules.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	FileData* asFile(void* file)
	{
		return static_cast<FileData*>(file);
	}

	SystemData* asSystem(void* system)
	{
		return static_cast<SystemData*>(system);
	}
}   // namespace

const EsGameVersionRulesHost& gameVersionRulesHost()
{
	static const EsGameVersionRulesHost host = {
		nullptr,
		[](void*) noexcept
		{ return Settings::getInstance()->getBool("GroupCloneGames"); },
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<void*>(data->getSourceFileData()) : nullptr;
		},
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<void*>(data->getSystem()) : nullptr;
		},
		[](void*, void* system) noexcept -> void*
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr ? static_cast<void*>(data->getRootFolder()) : nullptr;
		},
		[](void*, void* root, void* game) noexcept -> void*
		{
		    FolderData* folder = static_cast<FolderData*>(root);
		    FileData* data = asFile(game);
		    return folder != nullptr && data != nullptr ? static_cast<void*>(folder->findParentGame(data)) : nullptr;
		},
		[](void*, void* root, void* game, void* out, EsGameVersionNodeAdd add) noexcept
		{
		    FolderData* folder = static_cast<FolderData*>(root);
		    FileData* data = asFile(game);
		    if (folder == nullptr || data == nullptr)
			    return;

		    for (FileData* child : folder->findChildGames(data))
			    add(out, child);
		},
		[](void*, void* file) noexcept -> uint8_t
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<uint8_t>(data->getType()) : uint8_t(0);
		},
		[](void*, void* file, void* out, EsAppend append) noexcept
		{
		    if (FileData* data = asFile(file))
			    appendText(data->getPath(), out, append);
		},
		[](void*, void* file, void* out, EsAppend append) noexcept
		{
		    if (FileData* data = asFile(file))
			    appendText(data->getDisplayName(), out, append);
		},
		[](void*, void* file, uint8_t id, void* out, EsAppend append) noexcept
		{
		    if (FileData* data = asFile(file))
			    appendText(data->getMetadata(static_cast<MetaDataId>(id)), out, append);
		},
		[](void*, void* file, uint8_t id, EsText value) noexcept
		{
		    if (FileData* data = asFile(file))
			    data->setMetadata(static_cast<MetaDataId>(id), Utils::RustText::text(value));
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr && data->hasPlatformId(PlatformIds::ARCADE);
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr && data->hasPlatformId(PlatformIds::NEOGEO);
		},
		[](void*, EsText stem, void* out, EsAppend append) noexcept
		{
		    MameNames* names = MameNames::getInstance();
		    if (names != nullptr)
			    appendText(names->getCloneOf(Utils::RustText::text(stem)), out, append);
		},
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    if (data == nullptr || data->getSystem() == nullptr)
			    return nullptr;

		    return data->getSystemEnvData();
		},
		[](void*, void* system) noexcept -> void*
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr ? static_cast<void*>(data->getSystemEnvData()) : nullptr;
		},
		[](void*, void* environment, void* out, EsAppend append) noexcept
		{
		    SystemEnvironmentData* data = static_cast<SystemEnvironmentData*>(environment);
		    if (data != nullptr)
			    appendText(data->mStartPath, out, append);
		},
		[](void*, void* environment) noexcept
		{
		    SystemEnvironmentData* data = static_cast<SystemEnvironmentData*>(environment);
		    return data != nullptr ? data->mSearchExtensions.size() : 0;
		},
		[](void*, void* environment, size_t index, void* out, EsAppend append) noexcept
		{
		    SystemEnvironmentData* data = static_cast<SystemEnvironmentData*>(environment);
		    if (data == nullptr)
			    return;

		    size_t at = 0;
		    for (const std::string& extension : data->mSearchExtensions)
		    {
			    if (at++ == index)
			    {
				    appendText(extension, out, append);
				    return;
			    }
		    }
		},
		[](void*, void* system, EsText name) noexcept
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr && data->getBoolSetting(Utils::RustText::text(name));
		},
		[](void*, void* file, bool overwrite) noexcept
		{
		    if (FileData* data = asFile(file))
			    data->detectLanguageAndRegion(overwrite);
		},
		[](void*, void* out, EsAppend append) noexcept
		{ appendText(EsLocale::language(), out, append); },
		[](void*, void* file) noexcept
		{
		    FileData* data = asFile(file);
		    return data != nullptr && SaveStateRepository::isEnabled(data);
		},
		[](void*, void* file, void* system) noexcept
		{
		    FileData* data = asFile(file);
		    SystemData* owner = asSystem(system);
		    SaveStateRepository* repository = owner != nullptr ? owner->getSaveStateRepository() : nullptr;
		    return data != nullptr && repository != nullptr && repository->hasSaveStates(data);
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = asSystem(system);
		    return data != nullptr && data->isCheevosSupported();
		},
	};
	return host;
}
