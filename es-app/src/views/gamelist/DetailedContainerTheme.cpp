#include "DetailedContainer.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "LangParser.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "Window.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "utils/FileSystemUtil.h"
#include <set>
#include "BindingManager.h"

#include "components/VideoVlcComponent.h"

void DetailedContainer::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	using namespace ThemeFlags;

	std::string viewName = getName();

	if (theme != mCustomTheme)
	{
		mTheme = theme;

		const ThemeData::ThemeElement* elem = theme->getElement(viewName, "gameextras", "gameextras");

		if (elem && elem->has("path_binding"))
		{
			mPerGameExtrasPath = elem->get<std::string>("path_binding");
			mIsPerGameExtrasPathBinding = true;
		}
		else if (elem && elem->has("path"))
		{
			mIsPerGameExtrasPathBinding = false;
			mPerGameExtrasPath = elem->get<std::string>("path");
		}
		else
			mPerGameExtrasPath = "";

		initMDLabels();
		initMDValues();
	}

	mName.applyTheme(theme, viewName, "md_name", ALL);

	auto velem = theme->getElement(viewName, "md_video", "video");
	if (velem && (!velem->has("visible") || velem->get<bool>("visible")))
	{
		createVideo();
		mVideo->applyTheme(theme, viewName, "md_video", ALL ^ (PATH));
	}
	else if (mVideo != nullptr)
	{
		removeChild(mVideo);
		delete mVideo;
		mVideo = nullptr;
	}

	loadIfThemed(&mImage, theme, "md_image", (mVideo == nullptr && mViewType == DetailedContainerType::DetailedView));
	loadIfThemed(&mThumbnail, theme, "md_thumbnail");
	loadIfThemed(&mFlag, theme, "md_flag");

	for (auto& md : mdImages)
		loadIfThemed(&md.component, theme, md.id);

	loadIfThemed(&mKidGame, theme, "md_kidgame", false, true);
	loadIfThemed(&mNotKidGame, theme, "md_notkidgame", false, true);

	loadIfThemed(&mGunGame, theme, "md_gungame", false, true);
	loadIfThemed(&mNotGunGame, theme, "md_notgungame", false, true);

	loadIfThemed(&mWheelGame, theme, "md_wheelgame", false, true);
	loadIfThemed(&mNotWheelGame, theme, "md_notwheelgame", false, true);

	loadIfThemed(&mTrackballGame, theme, "md_trackballgame", false, true);
	loadIfThemed(&mNotTrackballGame, theme, "md_nottrackballgame", false, true);

	loadIfThemed(&mSpinnerGame, theme, "md_spinnergame", false, true);
	loadIfThemed(&mNotSpinnerGame, theme, "md_notspinnergame", false, true);

	loadIfThemed(&mCheevos, theme, "md_cheevos", false, true);
	loadIfThemed(&mNotCheevos, theme, "md_notcheevos", false, true);

	loadIfThemed(&mNetplay, theme, "md_netplay", false, true);
	loadIfThemed(&mNotNetplay, theme, "md_notnetplay", false, true);

	loadIfThemed(&mFavorite, theme, "md_favorite", false, true);
	loadIfThemed(&mNotFavorite, theme, "md_notfavorite", false, true);

	loadIfThemed(&mHidden, theme, "md_hidden", false, true);
	loadIfThemed(&mManual, theme, "md_manual", false, true);
	loadIfThemed(&mNoManual, theme, "md_nomanual", false, true);
	loadIfThemed(&mMap, theme, "md_map", false, true);
	loadIfThemed(&mNoMap, theme, "md_nomap", false, true);
	loadIfThemed(&mSaveState, theme, "md_savestate", false, true);
	loadIfThemed(&mNoSaveState, theme, "md_nosavestate", false, true);

	for (const auto& comp : getComponents())
		disableComponent(comp);

	for (const auto& ctrl : getMetaComponents())
	{
		if (ctrl.label != nullptr && theme->getElement(viewName, ctrl.labelid, "text"))
			ctrl.label->applyTheme(theme, viewName, ctrl.labelid, ALL);

		if (ctrl.component != nullptr && theme->getElement(viewName, ctrl.id, ctrl.expectedType))
			ctrl.component->applyTheme(theme, viewName, ctrl.id, ALL);
	}

	if (theme->getElement(viewName, "md_description", "text"))
	{
		mDescription.applyTheme(theme, viewName, "md_description", ALL);
		mDescription.setAutoScroll(TextComponent::AutoScrollType::VERTICAL);

		if (!isChild(&mDescription))
			addChild(&mDescription);
	}
	else if (mViewType == DetailedContainerType::GridView)
		removeChild(&mDescription);

	// Add new theme extras
	for (const auto& extra : mThemeExtras)
	{
		removeChild(extra);
		delete extra;
	}

	mThemeExtras.clear();
	mThemeExtras = ThemeData::makeExtras(theme, viewName, mWindow, false, (ThemeData::ExtraImportType)(ThemeData::ExtraImportType::WITH_ACTIVATESTORYBOARD | ThemeData::ExtraImportType::PERGAMEEXTRAS));
	for (const auto& extra : mThemeExtras)
		addChild(extra);

	mParent->sortChildren();
}

GuiComponent* findGameMedia(GuiComponent* comp)
{
	if (!comp->isVisible())
		return nullptr;

	auto bindings = comp->getBindingExpressions();
	auto path = bindings.find("path");
	if (path != bindings.cend() && path->second.find("{game:") != std::string::npos)
	{
		auto image = dynamic_cast<ImageComponent*>(comp);
		auto video = dynamic_cast<VideoComponent*>(comp);
		if ((image != nullptr && image->hasImage()) || (video != nullptr && !video->getVideoPath().empty()))
			return comp;
	}

	for (unsigned int i = 0; i < comp->getChildCount(); i++)
		if (auto media = findGameMedia(comp->getChild(i)))
			return media;

	return nullptr;
}
