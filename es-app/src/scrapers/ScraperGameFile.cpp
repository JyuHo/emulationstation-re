#include "scrapers/ScraperGameFile.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	FileData* gameOf(void* game)
	{
		return static_cast<FileData*>(game);
	}

	bool isList(void* game) noexcept
	{
		return gameOf(game)->hasContentFiles();
	}

	bool firstOfList(void* game, void* out, EsAppend append) noexcept
	{
		const std::set<std::string> files = gameOf(game)->getContentFiles();
		if (files.empty())
			return false;

		const EsText first = view(*files.begin());
		append(out, first.data, first.length);
		return true;
	}

	void md5(EsText path, bool isInArchive, void* out, EsAppend append) noexcept
	{
		const std::string value = ApiSystem::getInstance()->getMD5(text(path), isInArchive);
		append(out, view(value).data, value.size());
	}

	void keepMd5(void* game, EsText value) noexcept
	{
		gameOf(game)->setMetadata(MetaDataId::Md5, text(value));
	}
}   // namespace

EsSiteFile ScraperGameFile::of(FileData* game)
{
	return { game, isList, firstOfList, md5, keepMd5 };
}
