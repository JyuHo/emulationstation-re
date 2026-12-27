#include "guis/ViewerDocument.h"

#include "ApiSystem.h"
#include "es_rust_views.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/ZipFile.h"

#include <vector>

namespace
{
	ViewerDocument openPdf(const std::string& path)
	{
		const auto page = [path](int dpi)
		{
			return [path, dpi](size_t place)
			{ return ApiSystem::getInstance()->extractPdfPage(path, static_cast<int>(place) + 1, dpi); };
		};
		return { static_cast<size_t>(ApiSystem::getInstance()->getPdfPageCount(path)), page(Renderer::isSmallScreen() ? 96 : 125), page(300) };
	}

	// A comic book is a ZIP file of pictures
	std::vector<std::string> comicPages(const std::string& path)
	{
		std::vector<std::string> pages;
		Utils::Zip::ZipFile file;
		if (!file.load(path))
			return pages;

		const auto names = file.namelist();
		const auto views = Utils::RustText::views(names);
		std::vector<size_t> places;
		es_comic_pages({ views.data(), views.size() }, &places, [](void* out, size_t place)
		    { static_cast<std::vector<size_t>*>(out)->push_back(place); });
		for (const size_t place : places)
			pages.push_back(names[place]);
		return pages;
	}

	std::string extractPage(const std::string& path, const std::string& name)
	{
		const std::string picture = Utils::FileSystem::combine(Utils::FileSystem::getPdfTempPath(), name);
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(picture));

		Utils::Zip::ZipFile file;
		return file.load(path) && file.extract(name, picture, true) ? picture : "";
	}
}   // namespace

ViewerDocument ViewerDocument::open(const std::string& path, bool isComic)
{
	if (!isComic)
		return openPdf(path);

	const auto pages = comicPages(path);
	return { pages.size(), [path, pages](size_t place)
		{ return extractPage(path, pages[place]); }, nullptr };
}
