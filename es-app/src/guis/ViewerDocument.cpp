#include "guis/ViewerDocument.h"

#include "ApiSystem.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <algorithm>
#include <vector>

namespace
{
	ViewerDocument openPdf(const std::string& path)
	{
		const auto page = [path](int dpi)
		{
			return [path, dpi](size_t place)
			{
				const auto files = ApiSystem::getInstance()->extractPdfImages(path, static_cast<int>(place) + 1, 1, dpi);
				return files.empty() ? std::string() : files[0];
			};
		};
		return { static_cast<size_t>(ApiSystem::getInstance()->getPdfPageCount(path)), page(Renderer::isSmallScreen() ? 96 : 125), page(300) };
	}

	bool isPage(const std::string& name)
	{
		const std::string extension = Utils::String::toLower(Utils::FileSystem::getExtension(name));
		const bool isPicture = extension == ".jpg" || extension == ".jpeg" || extension == ".png" || extension == ".webp";
		// macOS adds a folder __MACOSX, with files that have the names of the pages
		return isPicture && !Utils::String::startsWith(name, "__") && Utils::Zip::ZipFile::staysInFolder(name);
	}

	// A comic book is a ZIP file of pictures
	std::vector<std::string> comicPages(const std::string& path)
	{
		std::vector<std::string> pages;
		Utils::Zip::ZipFile file;
		if (!file.load(path))
			return pages;

		for (const auto& name : file.namelist())
			if (isPage(name))
				pages.push_back(name);
		std::sort(pages.begin(), pages.end(), [](const std::string& a, const std::string& b)
		    { return Utils::String::toLower(a) < Utils::String::toLower(b); });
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
