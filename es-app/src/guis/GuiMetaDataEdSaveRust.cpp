#include "guis/GuiMetaDataEdSaveRust.h"

#include "MetaData.h"
#include "scrapers/Scraper.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace GuiMetaDataSave
{
	Rows::Rows(size_t count)
	{
		mShown.reserve(count);
		mStored.reserve(count);
		mResolved.reserve(count);
		mRows.reserve(count);
	}

	void Rows::add(size_t id, const std::string& shown, const std::string& stored, const std::string& resolved)
	{
		mShown.push_back(shown);
		mStored.push_back(stored);
		mResolved.push_back(resolved);
		mRows.push_back({ id, Utils::RustText::view(mShown.back()), Utils::RustText::view(mStored.back()), Utils::RustText::view(mResolved.back()) });
	}

	const EsUiMetadataRow* Rows::data() const
	{
		return mRows.data();
	}

	size_t Rows::size() const
	{
		return mRows.size();
	}

	void keepSet(void* context, size_t id, EsText value)
	{
		static_cast<KeepTarget*>(context)->metaData->set(static_cast<MetaDataId>(id), Utils::RustText::text(value));
	}

	static std::string copyOf(FileData* game, MetaDataId id, const std::string& path, const std::string& root)
	{
		const std::string source = Utils::FileSystem::resolveRelativePath(path, root, true);
		const std::string copy = Scraper::getSaveAsPath(game, id, Utils::FileSystem::getExtension(source));
		return Utils::FileSystem::copyFile(source, copy) ? copy : path;
	}

	void keepCopy(void* context, size_t id, EsText path, EsText root, void* out, EsAppend append)
	{
		auto* target = static_cast<KeepTarget*>(context);
		const std::string copied = copyOf(target->game, static_cast<MetaDataId>(id), Utils::RustText::text(path), Utils::RustText::text(root));
		append(out, Utils::RustText::view(copied).data, copied.size());
	}
}   // namespace GuiMetaDataSave
