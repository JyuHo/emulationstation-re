#include "resources/TextureData.h"

#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "ImageIO.h"
#include "Log.h"
#include <nanosvg/nanosvg.h>
#include <nanosvg/nanosvgrast.h>
#include <string.h>
#include <vlc/vlc.h>

#include "Settings.h"
#include "utils/ZipFile.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringListLock.h"
#include "Paths.h"
#include "utils/RustTexts.h"
#include "es_rust.h"

extern Utils::StringListLockType mImageExtractorLock;

bool TextureData::loadFromPdf(int pageIndex)
{
	if (PdfHandler == nullptr)
		return false;

	bool retval = false;

	Utils::StringListLock lock(mImageExtractorLock, mPath);

	int dpi = 48;

	if (OPTIMIZEVRAM)
	{
		std::lock_guard<std::mutex> sizeLock(mMutex);
		if (!mMaxSize.empty())
			dpi = (int)Math::clamp(mMaxSize.y() / 6, 32, 300);
	}

	auto files = PdfHandler->extractPdfImages(mPath, pageIndex, pageIndex, dpi);
	if (files.size() > 0)
	{
		std::shared_ptr<ResourceManager>& rm = ResourceManager::getInstance();
		const ResourceData& data = rm->getFileData(files[0]);
		Utils::FileSystem::removeFile(files[0]);

		initImageFromMemory((const unsigned char*)data.ptr.get(), data.length);
	}

	return retval;
}

bool TextureData::loadFromCbz()
{
	Utils::StringListLock lock(mImageExtractorLock, mPath);

	Utils::Zip::ZipFile zipFile;
	if (!zipFile.load(mPath))
		return false;

	const std::vector<std::string> names = zipFile.namelist();
	const auto views = Utils::RustText::views(names);
	const int cover = es_comic_cover({ views.data(), views.size() });
	if (cover < 0)
		return false;

	std::vector<unsigned char> page;
	Utils::Zip::zip_callback add = [](void* out, uint64_t, const void* data, size_t size)
	{
		const auto* bytes = static_cast<const unsigned char*>(data);
		auto* page = static_cast<std::vector<unsigned char>*>(out);
		page->insert(page->end(), bytes, bytes + size);
		return size;
	};

	zipFile.readBuffered(names.at(cover), add, &page);
	return !page.empty() && initImageFromMemory(page.data(), page.size());
}

bool TextureData::load()
{
	// Need to load. See if there is a file
	if (mPath.empty())
		return false;

	LOG(LogDebug) << "TextureData::load " << mPath;
	const EsTextureSource source = es_texture_source(Utils::RustText::view(mPath));
	setScalable(source.kind == EsTextureKind::Drawing);

	switch (source.kind)
	{
	case EsTextureKind::Comic:
		return loadFromCbz();
	case EsTextureKind::Document:
		return PdfHandler != nullptr && loadFromPdf();
	case EsTextureKind::Video:
		return loadFromVideo();
	default:
		break;
	}

	const std::string path = mPath.substr(0, source.length);
	const ResourceData& data = ResourceManager::getInstance()->getFileData(path);
	if (data.length == 0)
		return false;

	if (source.kind == EsTextureKind::Drawing)
		return initSVGFromMemory((const unsigned char*)data.ptr.get(), data.length);

	return initImageFromMemory((const unsigned char*)data.ptr.get(), data.length, source.index);
}
