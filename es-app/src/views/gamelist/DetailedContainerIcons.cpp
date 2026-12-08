// Updates the visibility of the flag, manual, map, save-state, genre and
// feature badges for the selected file.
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

void DetailedContainer::updateIcons(FileData* file)
{
	if (mFlag != nullptr)
	{
		if (file->getType() == GAME)
		{
			file->detectLanguageAndRegion(false);
			mFlag->setImage(":/flags/" + LangInfo::getFlag(file->getMetadata(MetaDataId::Language), file->getMetadata(MetaDataId::Region)) + ".png", false, mFlag->getMaxSizeInfo());
		}
		else
			mFlag->setImage(":/folder.svg");
	}

	if (mManual != nullptr || mNoManual != nullptr)
	{
		bool hasManualOrMagazine = Settings::getInstance()->getBool("PreloadMedias") ? !file->getMetadata(MetaDataId::Manual).empty() || !file->getMetadata(MetaDataId::Magazine).empty() : Utils::FileSystem::exists(file->getMetadata(MetaDataId::Manual)) || Utils::FileSystem::exists(file->getMetadata(MetaDataId::Magazine));

		if (mManual != nullptr)
			mManual->setVisible(hasManualOrMagazine);

		if (mNoManual != nullptr)
			mNoManual->setVisible(!hasManualOrMagazine);
	}

	if (mMap != nullptr || mNoMap != nullptr)
	{
		bool hasMap = Settings::getInstance()->getBool("PreloadMedias") ? !file->getMetadata(MetaDataId::Map).empty() : Utils::FileSystem::exists(file->getMetadata(MetaDataId::Map));

		if (mMap != nullptr)
			mMap->setVisible(hasMap);

		if (mNoMap != nullptr)
			mNoMap->setVisible(!hasMap);
	}

	// Save states
	bool hasSaveState = false;
	bool systemSupportsSaveStates = SaveStateRepository::isEnabled(file);

	if (systemSupportsSaveStates && (mSaveState != nullptr || mNoSaveState != nullptr))
		hasSaveState = file->getSourceFileData()->getSystem()->getSaveStateRepository()->hasSaveStates(file);

	if (mSaveState != nullptr)
		mSaveState->setVisible(systemSupportsSaveStates && hasSaveState);

	if (mNoSaveState != nullptr)
		mNoSaveState->setVisible(systemSupportsSaveStates && !hasSaveState);

	// Kid game
	if (mKidGame != nullptr)
		mKidGame->setVisible(file->getKidGame());

	if (mNotKidGame != nullptr)
		mNotKidGame->setVisible(!file->getKidGame());

	// Gun game
	if (mGunGame != nullptr)
		mGunGame->setVisible(file->isLightGunGame());

	if (mNotGunGame != nullptr)
		mNotGunGame->setVisible(!file->isLightGunGame());

	// Wheel game
	if (mWheelGame != nullptr)
		mWheelGame->setVisible(file->isWheelGame());

	if (mNotWheelGame != nullptr)
		mNotWheelGame->setVisible(!file->isWheelGame());

	// Trackball game
	if (mTrackballGame != nullptr)
		mTrackballGame->setVisible(file->isTrackballGame());

	if (mNotTrackballGame != nullptr)
		mNotTrackballGame->setVisible(!file->isTrackballGame());

	// Spinner game
	if (mSpinnerGame != nullptr)
		mSpinnerGame->setVisible(file->isSpinnerGame());

	if (mNotSpinnerGame != nullptr)
		mNotSpinnerGame->setVisible(!file->isSpinnerGame());

	bool systemHasCheevos =
	    SystemConf::getInstance()->getBool("global.retroachievements") && (file->getSourceFileData()->getSystem()->isCheevosSupported() || file->getSystem()->isCollection() || !file->getSystem()->isGameSystem());   // Fake cheevos supported if the game is in a collection cuz there are lot of games from different systems

	// Cheevos
	if (mCheevos != nullptr)
		mCheevos->setVisible(systemHasCheevos && file->hasCheevos());

	if (mNotCheevos != nullptr)
		mNotCheevos->setVisible(systemHasCheevos && !file->hasCheevos());

	// Netplay
	bool systemHasNetplay =
	    SystemConf::getInstance()->getBool("global.netplay") && (file->getSourceFileData()->getSystem()->isNetplaySupported() || file->getSystem()->isCollection() || !file->getSystem()->isGameSystem());

	if (mNetplay != nullptr)
		mNetplay->setVisible(systemHasNetplay && file->isNetplaySupported());

	if (mNotNetplay != nullptr)
		mNotNetplay->setVisible(systemHasNetplay && !file->isNetplaySupported());

	if (mFavorite != nullptr)
		mFavorite->setVisible(file->getFavorite());

	if (mNotFavorite != nullptr)
		mNotFavorite->setVisible(!file->getFavorite());

	if (mHidden != nullptr)
		mHidden->setVisible(file->getHidden());
}
