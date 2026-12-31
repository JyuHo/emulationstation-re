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
#include "views/gamelist/GameListViewHosts.h"

void DetailedContainer::updateIcons(FileData* file)
{
	if (mFlag != nullptr)
	{
		const std::string path = GameListViewHosts::flagImage(file);
		if (file->getType() == GAME)
			mFlag->setImage(path, false, mFlag->getMaxSizeInfo());
		else
			mFlag->setImage(path);
	}

	GameBadges::update(mBadges, file);
}
