// Image viewer: the grid of images of one game, with the zoomable full screen view, and the
// entry points that choose between a single image, a folder and a PDF or CBZ document. The PDF and
// CBZ loading lives in GuiImageViewerDocuments.cpp, the zoom view in GuiImageViewerZoom.cpp.
#include "guis/GuiImageViewer.h"
#include "guis/GuiImageViewerInternal.h"
#include "guis/GuiImageViewerZoom.h"

#include "ApiSystem.h"
#include "GuiLoading.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

bool g_isGuiImageViewerRunning = false;

GuiImageViewer::GuiImageViewer(Window* window, bool linearSmooth) :
	GuiComponent(window), mGrid(window), mPdfThreads(nullptr)
{
	g_isGuiImageViewerRunning = true;

	setPosition(0, 0);
	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		
	mGrid.setPosition(0, 0);
	mGrid.setSize(mSize);
	mGrid.setDefaultZIndex(20);
	addChild(&mGrid);

	std::string xml =
		"<theme defaultView=\"Tiles\">"
		"<formatVersion>7</formatVersion>"
		"<view name = \"grid\">"
		"<imagegrid name=\"gamegrid\">"
		"  <margin>0 0</margin>"
		"  <padding>0 0</padding>"
		"  <pos>0 0</pos>"
		"  <size>1 1</size>"
		"  <scrollDirection>horizontal</scrollDirection>"		
		"  <autoLayout>1 1</autoLayout>"
		"  <autoLayoutSelectedZoom>1</autoLayoutSelectedZoom>"
		"  <animateSelection>false</animateSelection>"
		"  <centerSelection>true</centerSelection>"
		"  <scrollLoop>true</scrollLoop>"
		"  <showVideoAtDelay>10</showVideoAtDelay>"
		"</imagegrid>"
		"<gridtile name=\"default\">"
		"  <backgroundColor>FFFFFF00</backgroundColor>"		
		"  <selectionMode>image</selectionMode>"
		"  <padding>4 4</padding>"
		"  <imageColor>FFFFFFFF</imageColor>"
		"</gridtile>"
		"<gridtile name=\"selected\">"
		"  <backgroundColor>FFFFFF00</backgroundColor>"
		"</gridtile>"
		"<image name=\"gridtile.image\">"
		"  <linearSmooth>true</linearSmooth>"
		"</image>"
		"</view>"
		"</theme>";

	if (!linearSmooth)
		xml = Utils::String::replace(xml, "<linearSmooth>true</linearSmooth>", "<linearSmooth>false</linearSmooth>");

	mTheme = std::shared_ptr<ThemeData>(new ThemeData());
	std::map<std::string, std::string> emptyMap;
	mTheme->loadFile("imageviewer", emptyMap, xml, false);

	mGrid.applyTheme(mTheme, "grid", "gamegrid", 0);

	animateTo(Vector2f(0, Renderer::getScreenHeight()), Vector2f(0, 0));
}

GuiImageViewer::~GuiImageViewer()
{
	g_isGuiImageViewerRunning = false;

	if (mPdfThreads != nullptr)
	{
		mPdfThreads->stop();
		delete mPdfThreads;
	}

	auto pdfFolder = Utils::FileSystem::getPdfTempPath();
	Utils::FileSystem::deleteDirectoryFiles(pdfFolder, true);
}

bool GuiImageViewer::input(InputConfig* config, Input input)
{
	if (input.value != 0 && config->isMappedTo(BUTTON_OK, input))
	{		
		std::string path = mGrid.getSelected();
		if (!path.empty())
		{			
			if (!mPdf.empty())
			{
				if (Utils::String::toLower(Utils::FileSystem::getExtension(mPdf)) != ".pdf")
				{
					path = mGrid.getImage(path);
					mWindow->pushGui(new ZoomableImageComponent(mWindow, path));
				}
				else
				{
					// path = mGrid.getImage(path);
					int page = mGrid.getCursorIndex() + 1;

					Window* window = mWindow;
					window->pushGui(new GuiLoading<std::string>(window, _("Loading..."),
						[this, path, page](auto gui)
						{
							auto files = ApiSystem::getInstance()->extractPdfImages(mPdf, page, 1, 300);
							if (files.size() == 1)
								return files[0];

							return path;
						},
						[window](std::string file)
						{
							window->pushGui(new ZoomableImageComponent(window, file));
						})
					);
				}
			}
			else
				mWindow->pushGui(new ZoomableImageComponent(mWindow, path));
		}

		return true;
	}

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{		
		delete this;
		return true;
	}

	return GuiComponent::input(config, input);
}

std::vector<HelpPrompt> GuiImageViewer::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("CLOSE"), [&] { delete this; }));
	
	if (!mPdf.empty())
		prompts.push_back(HelpPrompt(BUTTON_OK, _("ZOOM")));

	return prompts;
}

void GuiImageViewer::add(const std::string imagePath)
{
	if (!Utils::FileSystem::exists(imagePath))
		return;
	/*
	std::string img;
	std::string vid;

	if (Utils::FileSystem::isAudio(imagePath))
	{
		vid = imagePath;
		img = imagePath;

		if (ResourceManager::getInstance()->fileExists(":/mp3.jpg"))
			img = ":/mp3.jpg";
	}
	else if (Utils::FileSystem::isVideo(imagePath))
		vid = imagePath;
	else
		img = imagePath;
	*/
	mGrid.add("", imagePath, imagePath); // vid, "", false, false, false, false, 
}

void GuiImageViewer::setCursor(const std::string imagePath)
{
	mGrid.resetLastCursor();
	mGrid.setCursor(imagePath);
	mGrid.onShow();
}

void GuiImageViewer::showImage(Window* window, const std::string imagePath, bool zoomSingleFile)
{
	if (!Utils::FileSystem::exists(imagePath))
		return;

	if (Utils::String::toLower(Utils::FileSystem::getExtension(imagePath)) == ".cbz")
	{
		showCbz(window, imagePath);
		return;
	}

	if (Utils::String::toLower(Utils::FileSystem::getExtension(imagePath)) == ".pdf") 
	{
		showPdf(window, imagePath);
		return;
	}

	if (zoomSingleFile)
	{
		window->pushGui(new ZoomableImageComponent(window, imagePath));
		return;
	}

	auto imgViewer = new GuiImageViewer(window, false);
	imgViewer->add(imagePath);
	imgViewer->setCursor(imagePath);
	window->pushGui(imgViewer);
}

void GuiImageViewer::showPdf(Window* window, const std::string imagePath)
{
	auto imgViewer = new GuiImageViewer(window, true);	

	std::string ext = Utils::FileSystem::getExtension(imagePath);
	if (ext == ".cbz")
		imgViewer->loadCbz(imagePath);
	else
		imgViewer->loadPdf(imagePath);	
}

void GuiImageViewer::showImages(Window* window, std::vector<std::string>& images)
{
	auto imgViewer = new GuiImageViewer(window, false);
	imgViewer->loadImages(images);
}

void GuiImageViewer::showCbz(Window* window, const std::string imagePath)
{
	auto imgViewer = new GuiImageViewer(window, true);
	imgViewer->loadCbz(imagePath);
}
