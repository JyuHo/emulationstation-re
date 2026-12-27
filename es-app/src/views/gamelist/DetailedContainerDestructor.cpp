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

	delete mFolderView;
	delete mThumbnail;
	delete mImage;
	for (const auto& picture : mPictures)
		delete picture.component;

	delete mVideo;
	delete mFlag;

	for (const auto& badge : mBadges)
		delete badge.component;
}
