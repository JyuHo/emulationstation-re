#include "views/gamelist/DetailedGameListView.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "es_rust_ui_final_views.h"

DetailedGameListView::DetailedGameListView(Window* window, FolderData* root) : 
	BasicGameListView(window, root), 
	mDetails(this, &mList, mWindow, DetailedContainer::DetailedView)
{
	// Let DetailedContainer handle extras with activation scripts
	mExtraMode = ThemeData::ExtraImportType::WITHOUT_ACTIVATESTORYBOARD;

	const EsFinalSplitLayout layout = es_final_split_list_layout(mSize.x());

	mList.setPosition(layout.x, mList.getPosition().y());
	mList.setSize(layout.width, mList.getSize().y());
	mList.setAlignment(TextListComponent<FileData*>::ALIGN_LEFT);
	mList.setCursorChangedCallback([&](const CursorState& /*state*/) { updateInfoPanel(); });

	updateInfoPanel();
}

void DetailedGameListView::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	BasicGameListView::onThemeChanged(theme);

	mDetails.onThemeChanged(theme);	
	updateInfoPanel();
}

void DetailedGameListView::updateInfoPanel()
{
	if (!mShowing)
		return;

	if (mRoot->getSystem()->isCollection())
		updateHelpPrompts();

	updateThemeExtrasBindings();

	mDetails.follow(mList, getCursor());
}

Vector3f DetailedGameListView::getLaunchTarget(Vector2f* size)
{
	return mDetails.getLaunchTarget(size);
}

void DetailedGameListView::launch(FileData* game)
{
	Vector2f targetSize = Vector2f::Zero();
	Vector3f target = getLaunchTarget(&targetSize);
	
	ViewController::get()->launch(game, target, targetSize);
}

void DetailedGameListView::onShow()
{
	BasicGameListView::onShow();
	updateInfoPanel();
}

void DetailedGameListView::update(int deltaTime)
{
	mDetails.update(deltaTime);
	BasicGameListView::update(deltaTime);
}
