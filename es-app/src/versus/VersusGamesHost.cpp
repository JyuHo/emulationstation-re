#include "versus/VersusGamesHost.h"

#include "FileData.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustText.h"

namespace
{
	void appendText(void* out, const std::string& text, EsAppend append) noexcept
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void noText(void*, const uint8_t*, size_t) noexcept
	{
	}

	size_t systemCount(void*)
	{
		return SystemData::sSystemVector.size();
	}

	void* systemAt(void*, size_t index)
	{
		return index < SystemData::sSystemVector.size() ? SystemData::sSystemVector[index] : nullptr;
	}

	bool isGameSystem(void*, void* system)
	{
		return static_cast<SystemData*>(system)->isGameSystem();
	}

	bool isCollection(void*, void* system)
	{
		return static_cast<SystemData*>(system)->isCollection();
	}

	bool hasRoot(void*, void* system)
	{
		return static_cast<SystemData*>(system)->getRootFolder() != nullptr;
	}

	bool hasPlatformId(void*, void* system, uint32_t platform)
	{
		return static_cast<SystemData*>(system)->hasPlatformId(static_cast<PlatformIds::PlatformId>(platform));
	}

	bool listFiles(void* out, void* system)
	{
		auto* context = static_cast<VersusGamesHostContext*>(out);
		auto* data = static_cast<SystemData*>(system);
		if (data == nullptr || data->getRootFolder() == nullptr)
			return false;
		context->files = data->getRootFolder()->getFilesRecursive(GAME);
		return true;
	}

	size_t fileCount(void* out)
	{
		return static_cast<VersusGamesHostContext*>(out)->files.size();
	}

	void* fileAt(void* out, size_t index)
	{
		const auto& files = static_cast<VersusGamesHostContext*>(out)->files;
		return index < files.size() ? files[index] : nullptr;
	}

	bool isRemote(void*, void* file)
	{
		return static_cast<FileData*>(file)->isRemote();
	}

	void filePath(void*, void* file, void* out, EsAppend append)
	{
		appendText(out, static_cast<FileData*>(file)->getPath(), append);
	}

	bool isRight(void*, const EsVersus* versus, void* file)
	{
		const std::string path = static_cast<FileData*>(file)->getPath();
		return es_versus_check(versus, Utils::RustText::view(path), {}, nullptr, noText) == EsVersusFiles::Right;
	}
}   // namespace

EsVersusGamesHost versusGamesHost(VersusGamesHostContext& context)
{
	return { &context, systemCount, systemAt, isGameSystem, isCollection, hasRoot, hasPlatformId, listFiles, fileCount, fileAt, isRemote, filePath, isRight };
}
