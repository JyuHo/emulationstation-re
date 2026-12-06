// Releases the media components and themed extras owned by the container.
//
// Components added as children are not deleted here: GuiComponent removes
// them from its child list on destruction unless they are marked as extras,
// which the container owns explicitly.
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

DetailedContainer::~DetailedContainer()
{
	for (auto extra : mThemeExtras)
		delete extra;

	mThemeExtras.clear();

	if (mFolderView != nullptr)
		delete mFolderView;

	if (mThumbnail != nullptr)
		delete mThumbnail;

	if (mImage != nullptr)
		delete mImage;

	for (auto& md : mdImages)
		if (md.component != nullptr)
			delete md.component;

	mdImages.clear();

	if (mVideo != nullptr)
		delete mVideo;

	if (mFlag != nullptr)
		delete mFlag;

	if (mManual != nullptr)
		delete mManual;

	if (mNoManual != nullptr)
		delete mNoManual;

	if (mMap != nullptr)
		delete mMap;

	if (mNoMap != nullptr)
		delete mNoMap;

	if (mSaveState != nullptr)
		delete mSaveState;

	if (mNoSaveState != nullptr)
		delete mNoSaveState;

	if (mKidGame != nullptr)
		delete mKidGame;

	if (mNotKidGame != nullptr)
		delete mNotKidGame;

	if (mGunGame != nullptr)
		delete mGunGame;

	if (mNotGunGame != nullptr)
		delete mNotGunGame;

	if (mWheelGame != nullptr)
		delete mWheelGame;

	if (mNotWheelGame != nullptr)
		delete mNotWheelGame;

	if (mTrackballGame != nullptr)
		delete mTrackballGame;

	if (mNotTrackballGame != nullptr)
		delete mNotTrackballGame;

	if (mSpinnerGame != nullptr)
		delete mSpinnerGame;

	if (mNotSpinnerGame != nullptr)
		delete mNotSpinnerGame;

	if (mCheevos != nullptr)
		delete mCheevos;

	if (mNotCheevos != nullptr)
		delete mNotCheevos;

	if (mNetplay != nullptr)
		delete mNetplay;

	if (mNotNetplay != nullptr)
		delete mNotNetplay;

	if (mFavorite != nullptr)
		delete mFavorite;

	if (mNotFavorite != nullptr)
		delete mNotFavorite;

	if (mHidden != nullptr)
		delete mHidden;
}
