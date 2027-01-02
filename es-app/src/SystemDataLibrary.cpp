// The system in the library that Rust has: from it come the names and the versions of the games.
#include "SystemData.h"

#include "FileData.h"
#include "es_rust_library.h"
#include "utils/RustText.h"

using Utils::RustText::view;

uint32_t SystemData::addToLibrary()
{
	static const SystemEnvironmentData none;
	const SystemEnvironmentData& data = mEnvData != nullptr ? *mEnvData : none;
	std::vector<EsText> extensions;
	for (const std::string& extension : data.mSearchExtensions)
		extensions.push_back(view(extension));
	const bool isArcade = data.mPlatformIds.contains(PlatformIds::ARCADE) || data.mPlatformIds.contains(PlatformIds::NEOGEO);
	const EsNewSystem added{ this, view(mMetadata.name), view(data.mStartPath), { extensions.data(), extensions.size() }, isArcade, data.mPlatformIds.contains(PlatformIds::IMAGEVIEWER), mIsCollectionSystem };
	return es_library_add_system(&added);
}

void SystemData::setRootFolder(const std::string& path)
{
	mRootFolder = new FolderData(path, this);
	es_library_set_root(mLibraryId, mRootFolder->getNode());
	mRootFolder->getMetadata().set(MetaDataId::Name, mMetadata.fullName);
}
