#include "views/gamelist/GridGameListView.h"

#include "animations/LambdaAnimation.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "Settings.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "Window.h"
#include "SystemConf.h"
#include "guis/GuiGamelistOptions.h"
#include "GameNameFormatter.h"
#include "views/gamelist/GamePictures.h"
#include "utils/Randomizer.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"

GridGameListView::GridGameListView(Window* window, FolderData* root, const std::shared_ptr<ThemeData>& theme, std::string themeName, Vector2f gridSize) :
	ISimpleGameListView(window, root),
	mGrid(window),
	mDetails(this, &mGrid, mWindow, DetailedContainer::GridView)
{
	// Let DetailedContainer handle extras with activation scripts
	mExtraMode = ThemeData::ExtraImportType::WITHOUT_ACTIVATESTORYBOARD;

	setTag("grid");


	mGrid.longMouseClick += this;

	mGrid.setGridSizeOverride(gridSize);
	mGrid.setPosition(mSize.x() * 0.1f, mSize.y() * 0.1f);
	mGrid.setDefaultZIndex(20);
	mGrid.setCursorChangedCallback([&](const CursorState& /*state*/) { updateInfoPanel(); });
	addChild(&mGrid);
	
	if (!themeName.empty())
		setThemeName(themeName);

	setTheme(theme);

	populateList(mRoot->getChildrenListToDisplay());
	updateInfoPanel();
}

void GridGameListView::onShow()
{
	ISimpleGameListView::onShow();
	updateInfoPanel();
}

void GridGameListView::setThemeName(std::string name)
{
	ISimpleGameListView::setThemeName(name);
	mGrid.setThemeName(getName());
}

FileData* GridGameListView::getCursor()
{
	if (mGrid.size() == 0)
		return nullptr;

	return mGrid.getSelected();
}

void GridGameListView::resetLastCursor()
{
	mGrid.resetLastCursor();
}

// The tile shows the file that just appeared: made again even if its path did not change (the path
// may have been set while the file was missing: evicted from a cache, being downloaded...)
static bool showsFile(const std::string& tilePath, const std::string& changedFile)
{
	return !changedFile.empty() && !tilePath.empty() &&
	    Utils::FileSystem::getCanonicalPath(tilePath) == Utils::FileSystem::getCanonicalPath(changedFile);
}

void GridGameListView::refreshDetails(const std::string& changedFile)
{
	FileData* file = getCursor();
	if (file != nullptr && !file->isPlaceHolder())
	{
		std::string path = getImagePath(file);
		mGrid.setImage(path, file, showsFile(path, changedFile));
		mDetails.refreshMedia(file, changedFile);
	}
}

void GridGameListView::refreshEntry(FileData* entry, const std::string& changedFile)
{
	if (entry != nullptr && !entry->isPlaceHolder())
	{
		std::string path = getImagePath(entry);
		mGrid.setImage(path, entry, showsFile(path, changedFile));
	}
}

void GridGameListView::setCursor(FileData* cursor)
{
	if (cursor && !mGrid.setCursor(cursor) && !cursor->isPlaceHolder())
	{
		std::stack<FileData*> stack;
		auto childrenToDisplay = mRoot->findChildrenListToDisplayAtCursor(cursor, stack);
		if (childrenToDisplay != nullptr)
		{
			mCursorStack = stack;
			populateList(*childrenToDisplay.get());
			mGrid.setCursor(cursor);
		}
	}
}

std::string GridGameListView::getQuickSystemSelectRightButton()
{
	return quickSystemSelectButton(es_game_list_quick_buttons(EsGameListViewKind::Grid, false).right);
}

std::string GridGameListView::getQuickSystemSelectLeftButton()
{
	return quickSystemSelectButton(es_game_list_quick_buttons(EsGameListViewKind::Grid, false).left);
}

bool GridGameListView::input(InputConfig* config, Input input)
{
	/*
	if (!UIModeController::getInstance()->isUIModeKid() && config->isMappedTo("select", input) && input.value)
	{
		auto idx = mRoot->getSystem()->getIndex(false);
		if (idx != nullptr && idx->hasRelevency())
			return true;

		Sound::getFromTheme(mTheme, getName(), "menuOpen")->play();
		mWindow->pushGui(new GuiGamelistOptions(mWindow, this, this->mRoot->getSystem(), true));
		return true;

		// Ctrl-R to reload a view when debugging
	}
	*/
	if(config->isMappedLike("left", input) || config->isMappedLike("right", input))
		return GuiComponent::input(config, input);

	return ISimpleGameListView::input(config, input);
}

const std::string GridGameListView::getImagePath(FileData* file)
{
	return GamePictures::ofTile(file, mGrid.getImageSource());
}

void GridGameListView::populateList(const std::vector<FileData*>& files)
{
	updateHeaderLogoAndText();

	mGrid.resetLastCursor();
	mGrid.clear(); 
	mGrid.resetLastCursor();

	if (files.size() > 0)
	{
		bool showParentFolder = mRoot->getSystem()->getShowParentFolder();

		if (es_final_shows_parent_folder(showParentFolder, mCursorStack.size() != 0))
		{
			auto top = mCursorStack.top();
			SystemData* topSystem = top->getSystem();

			std::string imagePath;
			std::string themeLogo;
			std::string startPath;
			std::vector<std::string> paths;
			std::vector<std::string> images;
			std::vector<EsParentFolderChild> children;

			// Find logo image from original system
			if (mCursorStack.size() == 1 && topSystem->isGroupChildSystem())
			{
				startPath = topSystem->getStartPath();

				auto parent = topSystem->getParentGroupSystem();

				auto theme = parent->getTheme();
				if (theme)
				{
					const ThemeData::ThemeElement* logoElem = theme->getElement("system", "logo", "image");
					if (logoElem && logoElem->has("path"))
						themeLogo = logoElem->get<std::string>("path");
				}

				if (themeLogo.empty())
				{
					const auto nodes = parent->getRootFolder()->getChildren();
					paths.reserve(nodes.size());
					images.reserve(nodes.size());
					children.reserve(nodes.size());
					for (auto child : nodes)
					{
						paths.push_back(child->getPath());
						images.push_back(child->getMetadata(MetaDataId::Image));
					}
					for (size_t i = 0; i < paths.size(); i++)
						children.push_back({ Utils::RustText::view(paths[i]), Utils::RustText::view(images[i]) });
				}
			}

			es_game_list_parent_folder_image(mCursorStack.size(), topSystem->isGroupChildSystem(), Utils::RustText::view(themeLogo),
			    Utils::RustText::view(startPath), { children.data(), children.size() }, &imagePath, Utils::RustText::append);

			mGrid.add(". .", imagePath, createParentFolderData());
		}

		GameNameFormatter formatter(mRoot->getSystem());

		for (auto file : files)
			mGrid.add(formatter.getDisplayName(file, file->getType() == FOLDER && Utils::FileSystem::exists(getImagePath(file))), getImagePath(file), file);

		// if we have the ".." PLACEHOLDER, then select the first game instead of the placeholder
		if (es_game_list_starts_on_parent(showParentFolder, mCursorStack.size() != 0, mGrid.size(), mGrid.getCursorIndex()))
			mGrid.setCursorIndex(1);
	}
	else
		addPlaceholder();

	updateFolderPath();

	mGrid.update(0);

	if (mShowing)
		onShow();
}

void GridGameListView::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	ISimpleGameListView::onThemeChanged(theme);

	mGrid.applyTheme(theme, getName(), "gamegrid", ThemeFlags::ALL);
	mDetails.onThemeChanged(theme);
	updateInfoPanel();
}

void GridGameListView::updateInfoPanel()
{
	if (!mShowing)
		return;

	if (mRoot->getSystem()->isCollection())
		updateHelpPrompts();

	updateThemeExtrasBindings();

	mDetails.follow(mGrid, getCursor());
}

void GridGameListView::addPlaceholder()
{
	// empty grid - add a placeholder
	FileData* placeholder = createNoEntriesPlaceholder();
	mGrid.add(placeholder->getName(), "", placeholder);
}

Vector3f GridGameListView::getLaunchTarget(Vector2f* size)
{
	Vector3f target = mDetails.getLaunchTarget(size);
	if (target == Vector3f(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f, 0))
	{
		auto tile = mGrid.getSelectedTile();
		if (tile != nullptr)
		{
			target = mGrid.getPosition() + tile->getLaunchTarget() - mGrid.getCameraOffset();
			if (size != nullptr)
				*size = tile->getLaunchTargetSize();
		}
	}

	return target;
}

void GridGameListView::launch(FileData* game)
{
	Vector2f targetSize = Vector2f::Zero();
	Vector3f target = getLaunchTarget(&targetSize);

	ViewController::get()->launch(game, target, targetSize);
}

void GridGameListView::remove(FileData *game)
{
	mGrid.remove(game);

	mRoot->removeFromVirtualFolders(game);
	delete game;                                 // remove before repopulating (removes from parent)

	if (mGrid.size() == 0)
		addPlaceholder();

	ViewController::get()->reloadGameListView(this);
}

void GridGameListView::onFileChanged(FileData* file, FileChangeType change)
{
	if (change == FILE_METADATA_CHANGED)
	{
		// might switch to a detailed view
		ViewController::get()->reloadGameListView(this);
		return;
	}

	ISimpleGameListView::onFileChanged(file, change);
}

void GridGameListView::setCursorIndex(int cursor)
{
	mGrid.setCursorIndex(cursor);
}

int GridGameListView::getCursorIndex()
{
	return mGrid.getCursorIndex();
}

std::vector<FileData*> GridGameListView::getFileDataEntries()
{
	return mGrid.getObjects();
}

void GridGameListView::update(int deltaTime)
{
	mDetails.update(deltaTime);
	ISimpleGameListView::update(deltaTime);
}

void GridGameListView::moveToRandomGame()
{
	auto list = getFileDataEntries();

	unsigned int total = (int)list.size();
	if (total == 0)
		return;

	const int target = es_final_random_index(list.size(), Randomizer::random(total));
	if (target >= 0)
	{
		resetLastCursor();
		setCursor(list.at(target));
		if (isShowing())
			onShow();
	}
}

void GridGameListView::onLongMouseClick(GuiComponent* component)
{
	if (component != &mGrid)
		return;

	if (Settings::getInstance()->getBool("GameOptionsAtNorth"))
		showSelectedGameSaveSnapshots();
	else
		showSelectedGameOptions();
}

bool GridGameListView::onMouseWheel(int delta)
{
	return mGrid.onMouseWheel(delta);
}