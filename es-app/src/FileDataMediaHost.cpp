// The host that gives FileData, its metadata and the files of the disk to the media rules of Rust.
#include "FileData.h"
#include "Settings.h"
#include "es_rust_game_media_paths.h"
#include "resources/PdfHandler.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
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
}   // namespace

const EsGameMediaPathsHost& gameMediaPathsHost()
{
	static const EsGameMediaPathsHost host = {
		nullptr,
		[](void*) noexcept
		{ return Settings::getInstance()->getBool("LocalArt"); },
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
		[](void*, void* file, void* out, EsAppend append) noexcept
		{
		    if (FileData* data = asFile(file))
			    appendText(data->getDisplayName(), out, append);
		},
		[](void*, void* file, void* out, EsAppend append) noexcept
		{
		    FileData* data = asFile(file);
		    if (data == nullptr || data->getSystem() == nullptr)
			    return false;

		    SystemEnvironmentData* environment = data->getSystemEnvData();
		    if (environment == nullptr)
			    return false;

		    appendText(environment->mStartPath, out, append);
		    return true;
		},
		[](void*, EsText path) noexcept
		{ return Utils::FileSystem::exists(Utils::RustText::text(path)); },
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
		    FileData* data = asFile(file);
		    if (data != nullptr && data->getSystem() != nullptr)
			    appendText(data->getSystemName(), out, append);
		},
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<void*>(data->getSystem()) : nullptr;
		},
		[](void*, void* system) noexcept
		{
		    SystemData* data = static_cast<SystemData*>(system);
		    return data != nullptr && data->hasPlatformId(PlatformIds::IMAGEVIEWER);
		},
		[](void*, void* folder) noexcept
		{
		    FileData* data = asFile(folder);
		    if (data == nullptr || data->getType() != FOLDER)
			    return size_t(0);

		    return static_cast<FolderData*>(folder)->getChildCount();
		},
		[](void*, void* folder) noexcept -> void*
		{
		    FileData* data = asFile(folder);
		    if (data == nullptr || data->getType() != FOLDER)
			    return nullptr;

		    const std::vector<FileData*> children = static_cast<FolderData*>(folder)->getChildren();
		    return children.empty() ? nullptr : static_cast<void*>(children[0]);
		},
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<void*>(data->getSourceFileData()) : nullptr;
		},
		[](void*, void* file) noexcept -> void*
		{
		    FileData* data = asFile(file);
		    return data != nullptr ? static_cast<void*>(data->getParentGame()) : nullptr;
		},
		[](void*) noexcept
		{ return IPdfHandler::instance != nullptr; },
		[](void*, EsText picture) noexcept
		{
		    const auto& manager = ResourceManager::getInstance();
		    return manager != nullptr && manager->fileExists(Utils::RustText::text(picture));
		},
	};
	return host;
}
