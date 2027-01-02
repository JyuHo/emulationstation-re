// What ES knows of its systems and of its games, given to Rust that makes their names, their medias and their versions
// (es-utils/src/library.rs)
#include "LibraryHost.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "LocaleES.h"
#include "MameNames.h"
#include "MetaDataInternal.h"
#include "SaveStateRepository.h"
#include "SystemData.h"
#include "resources/PdfHandler.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"

using Utils::RustText::view;

namespace
{
	void give(const std::string& text, void* out, EsAppend append)
	{
		append(out, view(text).data, text.size());
	}

	uint32_t groupOf(SystemData* system)
	{
		const SystemData* group = system->getParentGroupSystem();
		return group != nullptr ? group->getLibraryId() : 0;
	}

	bool isInGroup(SystemData* system)
	{
		return system->isGroupChildSystem();
	}

	bool showsFileNames(SystemData* system)
	{
		return system->getShowFilenames();
	}

	void collectionsName(void* out, EsAppend append)
	{
		CollectionSystemManager* manager = CollectionSystemManager::get();
		const SystemData* bundle = manager != nullptr ? manager->getCustomCollectionsBundle() : nullptr;
		if (bundle != nullptr)
			give(bundle->getName(), out, append);
	}

	void loadArcade()
	{
		MameNames::init();
	}

	bool hasResource(EsText name)
	{
		return ResourceManager::getInstance()->fileExists(Utils::RustText::text(name));
	}

	void detectLanguage(FileData* game)
	{
		game->detectLanguageAndRegion(false);
	}

	void language(void* out, EsAppend append)
	{
		give(EsLocale::language(), out, append);
	}

	bool hasStates(FileData* game)
	{
		if (!SaveStateRepository::isEnabled(game))
			return false;
		SaveStateRepository* states = game->getSourceFileData()->getSystem()->getSaveStateRepository();
		return states != nullptr && states->hasSaveStates(game);
	}

	bool hasAchievements(SystemData* system)
	{
		return system->isCheevosSupported();
	}
}   // namespace

EsLibraryHost libraryHost()
{
	return { MetaDataDetail::host(), groupOf, isInGroup, showsFileNames, collectionsName, loadArcade, IPdfHandler::instance != nullptr, hasResource, detectLanguage, language, hasStates, hasAchievements };
}
