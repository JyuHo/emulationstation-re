// Simple game list view: the theme elements the concrete views share (header logo and text, folder
// path, background and extras), and the theme change that rebuilds them. Navigation, input, actions,
// letter jumps and the help prompts have their own files.
#include "views/gamelist/ISimpleGameListView.h"

#include "ThemeData.h"
#include "utils/FileSystemUtil.h"

#include <memory>
#include <string>

#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"
#include "views/gamelist/ISimpleGameListView.h"

#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "Settings.h"
#include "Sound.h"
#include "SystemData.h"
#include "SystemConf.h"
#include "guis/GuiMsgBox.h"
#include "Window.h"
#include "LocaleES.h"
#include "guis/GuiSettings.h"
#include <set>
#include "components/SwitchComponent.h"
#include "ApiSystem.h"
#include "animations/LambdaAnimation.h"
#include "guis/GuiGameOptions.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "SaveStateRepository.h"
#include "guis/GuiSaveState.h"
#include "guis/GuiGamelistOptions.h"
#include "BasicGameListView.h"
#include "utils/Randomizer.h"
#include "BindingManager.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiGameAchievements.h"
#include "watchers/NetworkStateWatcher.h"

ISimpleGameListView::ISimpleGameListView(Window* window, FolderData* root, bool temporary)
    : IGameListView(window, root),
      mLastParentFolderData(nullptr), mHeaderText(window), mHeaderImage(window), mBackground(window), mFolderPath(window),
      mOKButton("OK"), mXButton("x"), mYButton("y"), mSelectButton("select")
{
	mExtraMode = ThemeData::ExtraImportType::ALL_EXTRAS;

	mHeaderText.setText("Logo Text");
	mHeaderText.setSize(mSize.x(), 0);
	mHeaderText.setPosition(0, 0);
	mHeaderText.setHorizontalAlignment(ALIGN_CENTER);
	mHeaderText.setDefaultZIndex(50);

	mHeaderImage.setResize(0, mSize.y() * 0.185f);
	mHeaderImage.setOrigin(0.5f, 0.0f);
	mHeaderImage.setPosition(mSize.x() / 2, 0);
	mHeaderImage.setDefaultZIndex(50);

	mBackground.setResize(mSize.x(), mSize.y());
	mBackground.setDefaultZIndex(0);

	mFolderPath.setHorizontalAlignment(ALIGN_CENTER);
	mFolderPath.setDefaultZIndex(55);
	mFolderPath.setVisible(false);

	addChild(&mHeaderText);
	addChild(&mBackground);
	addChild(&mFolderPath);
	WatchersManager::RegisterNotify(this);
}


ISimpleGameListView::~ISimpleGameListView()
{
	WatchersManager::UnregisterNotify(this);
	if (mLastParentFolderData != nullptr)
	{
		delete mLastParentFolderData;
		mLastParentFolderData = nullptr;
	}
	for (auto extra : mThemeExtras)
		delete extra;
}

void ISimpleGameListView::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	using namespace ThemeFlags;
	mBackground.applyTheme(theme, getName(), "background", ALL);
	mHeaderImage.applyTheme(theme, getName(), "logo", ALL);
	mHeaderText.applyTheme(theme, getName(), "logoText", ALL);
	mFolderPath.applyTheme(theme, getName(), "folderpath", ALL);

	// Remove old theme extras
	for (auto extra : mThemeExtras)
	{
		removeChild(extra);
		delete extra;
	}
	mThemeExtras.clear();

	// Add new theme extras
	mThemeExtras = ThemeData::makeExtras(theme, getName(), mWindow, false, mExtraMode);

	for (auto extra : mThemeExtras)
		addChild(extra);

	if(mHeaderImage.hasImage())
	{
		removeChild(&mHeaderText);
		addChild(&mHeaderImage);
	}
	else
	{
		addChild(&mHeaderText);
		removeChild(&mHeaderImage);
	}
}

void ISimpleGameListView::updateHeaderLogoAndText()
{
	SystemData* rootSystem = mRoot->getSystem();
	const bool fromStack = mCursorStack.size() != 0 &&
	    es_final_header_uses_stack(true, rootSystem->isGameSystem(), rootSystem->isGroupSystem());
	SystemData* system = fromStack ? mCursorStack.top()->getSystem() : rootSystem;

	auto groupTheme = system->getTheme();
	if (groupTheme && mHeaderImage.hasImage())
	{
		const ThemeData::ThemeElement* logoElem = groupTheme->getElement(getName(), "logo", "image");
		if (logoElem && logoElem->has("path") && Utils::FileSystem::exists(logoElem->get<std::string>("path")))
			mHeaderImage.setImage(logoElem->get<std::string>("path"), false, mHeaderImage.getMaxSizeInfo());
	}

	mHeaderText.setText(system->getFullName());
}

void ISimpleGameListView::updateFolderPath()
{
	if (mCursorStack.size())
	{
		auto top = mCursorStack.top();
		mFolderPath.setText(top->getBreadCrumbPath());
	}
	else
		mFolderPath.setText("");
}

std::string ISimpleGameListView::quickSystemSelectButton(EsQuickButton button)
{
	return Utils::RustText::text(es_final_quick_button_name(button));
}
