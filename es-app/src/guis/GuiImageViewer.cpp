// The window that shows pictures. The documents are in ViewerDocument.cpp, and the zoom in GuiImageViewerZoom.cpp.
#include "guis/GuiImageViewer.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "guis/GuiImageViewerZoom.h"
#include "guis/GuiLoading.h"
#include "es_rust_views.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <utility>

namespace
{
	const char* const THEME = R"(
		<theme defaultView="Tiles">
			<formatVersion>7</formatVersion>
			<view name = "grid">
				<imagegrid name="gamegrid">
					<margin>0 0</margin>
					<padding>0 0</padding>
					<pos>0 0</pos>
					<size>1 1</size>
					<scrollDirection>horizontal</scrollDirection>
					<autoLayout>1 1</autoLayout>
					<autoLayoutSelectedZoom>1</autoLayoutSelectedZoom>
					<animateSelection>false</animateSelection>
					<centerSelection>true</centerSelection>
					<scrollLoop>true</scrollLoop>
					<showVideoAtDelay>10</showVideoAtDelay>
				</imagegrid>
				<gridtile name="default">
					<backgroundColor>FFFFFF00</backgroundColor>
					<selectionMode>image</selectionMode>
					<padding>4 4</padding>
					<imageColor>FFFFFFFF</imageColor>
				</gridtile>
				<gridtile name="selected">
					<backgroundColor>FFFFFF00</backgroundColor>
				</gridtile>
				<image name="gridtile.image">
					<linearSmooth>%SMOOTH%</linearSmooth>
				</image>
			</view>
		</theme>
	)";

}   // namespace

GuiImageViewer::GuiImageViewer(Window* window, bool linearSmooth)
    : GuiComponent(window), mGrid(window)
{
	setPosition(0, 0);
	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());

	mGrid.setPosition(0, 0);
	mGrid.setSize(mSize);
	mGrid.setDefaultZIndex(20);
	addChild(&mGrid);

	mTheme = std::make_shared<ThemeData>();
	const std::string theme = Utils::String::replace(THEME, "%SMOOTH%", linearSmooth ? "true" : "false");
	mTheme->loadFile("imageviewer", std::map<std::string, std::string>(), theme, false);
	mGrid.applyTheme(mTheme, "grid", "gamegrid", 0);

	animateTo(Vector2f(0, Renderer::getScreenHeight()), Vector2f(0, 0));
}

GuiImageViewer::~GuiImageViewer()
{
	if (mLoader != nullptr)
		mLoader->stop();
	mLoader.reset();   // it waits for the page that is being made

	Utils::FileSystem::deleteDirectoryFiles(Utils::FileSystem::getPdfTempPath(), true);
}

bool GuiImageViewer::input(InputConfig* config, Input input)
{
	if (input.value != 0 && config->isMappedTo(BUTTON_OK, input))
	{
		zoom();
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
	return { HelpPrompt(BUTTON_BACK, _("CLOSE"), [this]
		         { delete this; }),
		HelpPrompt(BUTTON_OK, _("ZOOM")) };
}

void GuiImageViewer::zoom()
{
	const std::string selected = mGrid.getSelected();
	if (selected.empty())
		return;

	const std::string shown = mGrid.getImage(selected);
	if (mDocument.largePage == nullptr)
	{
		mWindow->pushGui(new ZoomableImageComponent(mWindow, shown));
		return;
	}

	const auto make = [largePage = mDocument.largePage, shown, place = mGrid.getCursorIndex()](auto*)
	{
		const std::string picture = largePage(place);
		return picture.empty() ? shown : picture;
	};
	mWindow->pushGui(new GuiLoading<std::string>(mWindow, _("Loading..."), make, [window = mWindow](const std::string& picture)
	    { window->pushGui(new ZoomableImageComponent(window, picture)); }));
}

void GuiImageViewer::showImage(Window* window, const std::string& path, bool zoomSingleFile)
{
	if (isDocument(path))
		showPdf(window, path);
	else if (!zoomSingleFile)
		showImages(window, { path }, path);
	else if (Utils::FileSystem::exists(path))
		window->pushGui(new ZoomableImageComponent(window, path));
}

void GuiImageViewer::showImages(Window* window, const std::vector<std::string>& images, const std::string& first)
{
	const auto views = Utils::RustText::views(images);
	std::vector<size_t> places;
	EsShownImages shown = {};
	es_image_viewer_shown_images({ views.data(), views.size() }, Utils::RustText::view(first), nullptr, [](void*, EsText path)
	    { return Utils::FileSystem::exists(Utils::RustText::text(path)); }, &places, [](void* out, size_t place)
	    { static_cast<std::vector<size_t>*>(out)->push_back(place); }, &shown);
	if (places.empty())
		return;

	auto* viewer = new GuiImageViewer(window, false);
	for (size_t at = 0; at < places.size(); ++at)
		viewer->mGrid.add("", images[places[at]], std::to_string(at + 1));

	if (shown.hasSelection)
	{
		viewer->mGrid.resetLastCursor();
		viewer->mGrid.setCursor(std::to_string(shown.selected + 1));
		viewer->mGrid.onShow();
	}
	window->pushGui(viewer);
}

bool GuiImageViewer::isDocument(const std::string& path)
{
	return es_image_viewer_is_document(Utils::RustText::view(path));
}

// The viewer opens with the first page. Without it there is nothing to show
void GuiImageViewer::showPdf(Window* window, const std::string& path)
{
	if (!Utils::FileSystem::exists(path))
		return;

	Utils::FileSystem::deleteDirectoryFiles(Utils::FileSystem::getPdfTempPath());

	using Opened = std::pair<ViewerDocument, std::string>;
	const auto open = [path, isComic = es_image_viewer_is_comic_book(Utils::RustText::view(path))](auto*)
	{
		Opened opened(ViewerDocument::open(path, isComic), "");
		if (opened.first.pageCount > 0)
			opened.second = opened.first.page(0);
		return opened;
	};
	window->pushGui(new GuiLoading<Opened>(window, _("Loading..."), open, [window](const Opened& opened)
	    {
		if (opened.second.empty())
			return;

		auto* viewer = new GuiImageViewer(window, true);
		viewer->addPages(opened.first, opened.second);
		window->pushGui(viewer); }));
}

// The other pages come when they are ready
void GuiImageViewer::addPages(const ViewerDocument& document, const std::string& firstPage)
{
	mDocument = document;
	for (size_t place = 0; place < document.pageCount; ++place)
		mGrid.add("", ":/blank.png", std::to_string(place + 1));
	mGrid.setImage(firstPage, "1");

	if (document.pageCount < 2)
		return;

	mLoader = std::make_unique<Utils::ThreadPool>("document pages", 1);
	for (size_t place = 1; place < document.pageCount; ++place)
		mLoader->queueWorkItem([this, window = mWindow, page = document.page, alive = std::weak_ptr<bool>(mAlive), place]
		    {
			const std::string picture = page(place);
			if (picture.empty())
				return;

			window->postToUiThread([this, alive, place, picture]
			    {
				if (!alive.expired())
					mGrid.setImage(picture, std::to_string(place + 1)); }); });
	mLoader->start();
}
