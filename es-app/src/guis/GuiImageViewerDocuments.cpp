// Document loading of the image viewer: a PDF is rendered page by page in a background thread and
// the pages arrive as the loader finishes them; a CBZ is a zip of images extracted the same way. The
// temporary folder is shared, so a new document clears the files of the previous one.
#include "guis/GuiImageViewer.h"
#include "guis/GuiImageViewerInternal.h"

#include "ApiSystem.h"
#include "GuiLoading.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <algorithm>
#include <string>
#include <vector>

#define INITIALPAGES 1
#define PAGESPERTHREAD 1

void GuiImageViewer::loadPdf(const std::string& imagePath)
{
	Window* window = mWindow;

	int pages = ApiSystem::getInstance()->getPdfPageCount(imagePath);
	if (pages == 0)
	{
		delete this;
		return;
	}

#define INITIALPAGES 1
#define PAGESPERTHREAD 1

	mPdf = imagePath;

	for (int i = 0; i < pages; i++)
		mGrid.add("", ":/blank.png", std::to_string(i + 1));

	if (pages > INITIALPAGES)
	{
		mPdfThreads = new Utils::ThreadPool("loadPdf", 1);

		for (int i = INITIALPAGES; i < pages; i += PAGESPERTHREAD)
		{
			mPdfThreads->queueWorkItem([this, imagePath, window, i]
			    {
				auto fl = ApiSystem::getInstance()->extractPdfImages(imagePath, i + 1, PAGESPERTHREAD);
				if (fl.size() == 0 || !g_isGuiImageViewerRunning)
					return;

				window->postToUiThread([this, i, fl]()
				{
					if (!g_isGuiImageViewerRunning)
						return;

					for (int f = 0; f < (int)fl.size(); f++)
						mGrid.setImage(fl[f], std::to_string(i + 1 + f));					
				}); });
		}

		mPdfThreads->start();
	}

	window->pushGui(new GuiLoading<std::vector<std::string>>(window, _("Loading..."), [imagePath](auto gui)
	    { return ApiSystem::getInstance()->extractPdfImages(imagePath, 1, INITIALPAGES); }, [this, window, imagePath](std::vector<std::string> fileList)
	    {
			if (fileList.size() == 0)
				return;
		
			for (int i = 0; i < (int)fileList.size(); i++)
				mGrid.setImage(fileList[i], std::to_string(i + 1));			

			window->pushGui(this); }));
}

static std::string _extractZipFile(const std::string& zipFileName, const std::string& fileToExtract)
{
	auto pdfFolder = Utils::FileSystem::getPdfTempPath();

	Utils::Zip::ZipFile zipFile;
	if (zipFile.load(zipFileName))
	{
		std::string fullPath = Utils::FileSystem::combine(pdfFolder, fileToExtract);
		std::string folder = Utils::FileSystem::getParent(fullPath);
		if (folder != pdfFolder)
			Utils::FileSystem::createDirectory(folder);

		if (zipFile.extract(fileToExtract, fullPath, true))
			if (Utils::FileSystem::exists(fullPath))
				return fullPath;
	}

	return "";
}

void GuiImageViewer::loadImages(std::vector<std::string>& images)
{
	if (images.size() == 0)
	{
		delete this;
		return;
	}

	Window* window = mWindow;

	mWindow->postToUiThread([images, window, this]
	    {
		for (int i = 0; i < (int)images.size(); i++)
			mGrid.add("", images[i], std::to_string(i + 1));

		window->pushGui(this); });
}

// A CBZ is a zip of images: the entries are sorted and extracted one by one, and the first page
// shows while the others arrive from the thread pool.
void GuiImageViewer::loadCbz(const std::string& imagePath)
{
	auto pdfFolder = Utils::FileSystem::getPdfTempPath();
	Utils::FileSystem::createDirectory(pdfFolder);
	Utils::FileSystem::deleteDirectoryFiles(pdfFolder);

	Window* window = mWindow;

	std::vector<std::string> files;
	std::vector<std::wstring> filesW;

	try
	{
		Utils::Zip::ZipFile zipFile;
		if (zipFile.load(imagePath))
		{
			for (const auto& file : zipFile.namelist())
			{
				auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(file));
				if (ext != ".jpg")
					continue;

				if (Utils::String::startsWith(file, "__") || !Utils::Zip::ZipFile::staysInFolder(file))
					continue;

				files.push_back(file);
			}

			std::sort(files.begin(), files.end(), [](const std::string& a, const std::string& b)
			    { return Utils::String::toLower(a) < Utils::String::toLower(b); });
		}
	}
	catch (...)
	{
		// Bad zip file
		delete this;
		return;
	}

	int pages = files.size();
	if (pages == 0)
	{
		delete this;
		return;
	}

	mPdf = imagePath;

	for (int i = 0; i < pages; i++)
		mGrid.add("", ":/blank.png", std::to_string(i + 1));

	if (pages > INITIALPAGES)
	{
		mPdfThreads = new Utils::ThreadPool("loadCbz", 1);

		for (int i = INITIALPAGES; i < pages; i += PAGESPERTHREAD)
		{
			const auto& fileToExtract = files[i];
			mPdfThreads->queueWorkItem([this, imagePath, fileToExtract, window, i]
			    {
				auto localFile = _extractZipFile(imagePath, fileToExtract);
				if (localFile.empty() || !g_isGuiImageViewerRunning)
					return;

				window->postToUiThread([this, i, localFile]()
				{
					if (!g_isGuiImageViewerRunning)
						return;

					mGrid.setImage(localFile, std::to_string(i + 1));
				}); });
		}

		mPdfThreads->start();
	}

	window->pushGui(new GuiLoading<std::vector<std::string>>(window, _("Loading..."), [imagePath, files](auto gui)
	    {
			std::vector<std::string> ret;

			for (size_t i = 0; i < INITIALPAGES && i < files.size(); i++)
			{
				const auto& fileToExtract = files[i];

				auto localFile = _extractZipFile(imagePath, fileToExtract);
				if (!localFile.empty())
					ret.push_back(localFile);
			}

			return ret; }, [this, window, imagePath](std::vector<std::string> fileList)
	    {
			if (fileList.size() == 0)
				return;

			for (size_t i = 0; i < fileList.size(); i++)
				mGrid.setImage(fileList[i], std::to_string(i + 1));

			window->pushGui(this); }));
}
