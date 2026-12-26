#include "resources/TextureData.h"

#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "ImageIO.h"
#include "Log.h"
#include <nanosvg/nanosvg.h>
#include <nanosvg/nanosvgrast.h>
#include <string.h>
#include <algorithm>
#include <vlc/vlc.h>

#include "Settings.h"
#include "utils/ZipFile.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringListLock.h"
#include "Paths.h"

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
			dpi = (int)Math::clamp(32, 300, mMaxSize.y() / 6);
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
	bool retval = false;

	Utils::StringListLock lock(mImageExtractorLock, mPath);

	std::vector<Utils::Zip::ZipInfo> files;

	Utils::Zip::ZipFile zipFile;
	if (zipFile.load(mPath))
	{
		for (auto file : zipFile.infolist())   // NOLINT
		{
			auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(file.filename));
			if (ext != ".jpg")
				continue;

			if (Utils::String::startsWith(file.filename, "__"))
				continue;

			files.push_back(file);
		}

		std::sort(files.begin(), files.end(), [](const Utils::Zip::ZipInfo& a, const Utils::Zip::ZipInfo& b)
		    { return Utils::String::toLower(a.filename) < Utils::String::toLower(b.filename); });
	}

	if (files.size() > 0 && files[0].file_size > 0)
	{
		std::vector<unsigned char> buffer(files[0].file_size);

		Utils::Zip::zip_callback func = [](void* pOpaque, uint64_t ofs, const void* pBuf, size_t n)
		{
			auto* page = static_cast<std::vector<unsigned char>*>(pOpaque);
			if (ofs > page->size() || n > page->size() - ofs)   // a damaged file, larger than it tells
				return (size_t)0;

			memcpy(page->data() + ofs, pBuf, n);

			return n;
		};

		zipFile.readBuffered(files[0].filename, func, &buffer);
		retval = initImageFromMemory(buffer.data(), buffer.size());
	}

	return retval;
}

bool TextureData::load()
{
	// Need to load. See if there is a file
	if (mPath.empty())
		return false;

	LOG(LogDebug) << "TextureData::load " << mPath;
	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(mPath));
	setScalable(ext == ".svg");

	if (ext == ".cbz")
		return loadFromCbz();

	if (ext == ".pdf")
		return PdfHandler != nullptr ? loadFromPdf() : false;

	if (Utils::FileSystem::isVideo(mPath))
		return loadFromVideo();

	std::string path = mPath;
	int subImageIndex = -1;

	if (ext.find(',') != std::string::npos)
	{
		auto idx = path.rfind(',');
		subImageIndex = Utils::String::toInteger(mPath.substr(idx + 1));
		path = mPath.substr(0, idx);
	}

	const ResourceData& data = ResourceManager::getInstance()->getFileData(path);
	if (data.length == 0)
		return false;

	// is it an SVG?
	if (ext == ".svg")
		return initSVGFromMemory((const unsigned char*)data.ptr.get(), data.length);

	return initImageFromMemory((const unsigned char*)data.ptr.get(), data.length, subImageIndex);
}
