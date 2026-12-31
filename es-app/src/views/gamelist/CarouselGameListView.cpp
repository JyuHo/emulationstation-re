#include "views/gamelist/CarouselGameListView.h"

// Carousel game list: the horizontally scrolling list used by the default system view. It keeps
// the detailed container in sync with the selected entry, formats the display names through
// GameNameFormatter and forwards launching and removal to the view controller.

#include "utils/FileSystemUtil.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "Settings.h"
#include "SystemData.h"
#include "SystemConf.h"
#include "FileData.h"
#include "LocaleES.h"
#include "GameNameFormatter.h"
#include "es_rust_ui_final_views.h"

CarouselGameListView::CarouselGameListView(Window* window, FolderData* root)
	: ISimpleGameListView(window, root),
	mList(window), mDetails(this, &mList, mWindow, DetailedContainer::DetailedView)
{
	// Let DetailedContainer handle extras with activation scripts
	mExtraMode = ThemeData::ExtraImportType::WITHOUT_ACTIVATESTORYBOARD;

	const float screen[] = { mSize.x(), mSize.y() };
	const EsFinalLayoutRect layout = es_final_basic_list_layout(screen);
	mList.setSize(layout.width, layout.height);
	mList.setPosition(layout.x, layout.y);
	mList.setDefaultZIndex(20);	
	mList.setCursorChangedCallback([&](const CursorState& /*state*/) { updateInfoPanel(); });

	updateInfoPanel();
		
	addChild(&mList);

	populateList(root->getChildrenListToDisplay());
}

void CarouselGameListView::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	ISimpleGameListView::onThemeChanged(theme);

	mList.applyTheme(theme, getName(), "gamecarousel", ThemeFlags::ALL);
	mDetails.onThemeChanged(theme);

	sortChildren();
	updateInfoPanel();
}

void CarouselGameListView::updateInfoPanel()
{
	if (mRoot->getSystem()->isCollection())
		updateHelpPrompts();
	
	updateThemeExtrasBindings();

	mDetails.follow(mList, getCursor());
}

void CarouselGameListView::onFileChanged(FileData* file, FileChangeType change)
{
	if(change == FILE_METADATA_CHANGED)
	{
		// might switch to a detailed view
		ViewController::get()->reloadGameListView(this);
		return;
	}

	ISimpleGameListView::onFileChanged(file, change);
}

void CarouselGameListView::populateList(const std::vector<FileData*>& files)
{
	updateHeaderLogoAndText();

	mList.clear();

	if (files.size() > 0)
	{
		bool showParentFolder = mRoot->getSystem()->getShowParentFolder();
		if (es_final_shows_parent_folder(showParentFolder, mCursorStack.size() != 0))
			mList.add(". .", createParentFolderData());

		GameNameFormatter formatter(mRoot->getSystem());

		for (auto file : files)		
			mList.add(formatter.getDisplayName(file), file);

		// if we have the ".." PLACEHOLDER, then select the first game instead of the placeholder
		if (es_game_list_starts_on_parent(showParentFolder, mCursorStack.size() != 0, mList.size(), mList.getCursorIndex()))
			mList.setCursorIndex(1);
	}
	else
	{
		addPlaceholder();
	}

	updateFolderPath();

	if (mShowing)
		onShow();
}

void CarouselGameListView::onShow()
{
	ISimpleGameListView::onShow();
	updateInfoPanel();
}

FileData* CarouselGameListView::getCursor()
{
	if (mList.size() == 0)
		return nullptr;

	return dynamic_cast<FileData*>(mList.getSelected());	
}

void CarouselGameListView::resetLastCursor()
{
	mList.resetLastCursor();
}

void CarouselGameListView::setCursor(FileData* cursor)
{
	if (cursor && !mList.setCursor(cursor) && !cursor->isPlaceHolder())
	{
		std::stack<FileData*> stack;
		auto childrenToDisplay = mRoot->findChildrenListToDisplayAtCursor(cursor, stack);
		if (childrenToDisplay != nullptr)
		{
			mCursorStack = stack;
			populateList(*childrenToDisplay.get());
			mList.setCursor(cursor);
		}
	}
}

void CarouselGameListView::addPlaceholder()
{
	// empty list - add a placeholder
	FileData* placeholder = createNoEntriesPlaceholder();
	mList.add(placeholder->getName(), placeholder);
}

std::string CarouselGameListView::getQuickSystemSelectRightButton()
{
	const EsQuickButtons buttons = es_game_list_quick_buttons(EsGameListViewKind::Carousel, mList.isHorizontalCarousel());
	return quickSystemSelectButton(buttons.right);
}

std::string CarouselGameListView::getQuickSystemSelectLeftButton()
{
	const EsQuickButtons buttons = es_game_list_quick_buttons(EsGameListViewKind::Carousel, mList.isHorizontalCarousel());
	return quickSystemSelectButton(buttons.left);
}

Vector3f CarouselGameListView::getLaunchTarget(Vector2f* size)
{
	return mDetails.getLaunchTarget(size);
}

void CarouselGameListView::launch(FileData* game)
{
	Vector2f targetSize = Vector2f::Zero();
	Vector3f target = getLaunchTarget(&targetSize);
	ViewController::get()->launch(game, target, targetSize);
}

void CarouselGameListView::remove(FileData *game)
{
	mList.remove(game);
	mRoot->removeFromVirtualFolders(game);
	delete game;

	if (mList.size() == 0)
		addPlaceholder();

	ViewController::get()->reloadGameListView(this);
}

void CarouselGameListView::setCursorIndex(int cursor)
{
	mList.setCursorIndex(cursor);
}

int CarouselGameListView::getCursorIndex()
{
	return mList.getCursorIndex();
}

std::vector<FileData*> CarouselGameListView::getFileDataEntries()
{
	std::vector<FileData*> ret;

	for (auto item : mList.getObjects())
	{
		FileData* data = dynamic_cast<FileData*>(item);
		if (data != nullptr)
			ret.push_back(data);
	}

	return ret;
}

void CarouselGameListView::update(int deltaTime)
{
	mDetails.update(deltaTime);
	ISimpleGameListView::update(deltaTime);
}

bool CarouselGameListView::onMouseWheel(int delta)
{
	return mList.onMouseWheel(delta);
}