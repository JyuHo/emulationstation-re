// Fills the text rows for the selected file and forwards folder selections
// to the folder-specific detail builder.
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
#include "utils/StringUtil.h"
#include "utils/RustText.h"
#include "es_rust.h"

void DetailedContainer::updateText(FileData* file)
{
	mDescription.setText(file->getMetadata(MetaDataId::Desc));

	auto valueOrUnknown = [](const std::string& value)
	{ return value.empty() ? _("Unknown") : value; };
	mRating.setValue(file->getMetadata(MetaDataId::Rating));
	mReleaseDate.setValue(file->getMetadata(MetaDataId::ReleaseDate));
	mDeveloper.setValue(valueOrUnknown(file->getMetadata(MetaDataId::Developer)));
	mPublisher.setValue(valueOrUnknown(file->getMetadata(MetaDataId::Publisher)));
	mGenre.setValue(valueOrUnknown(file->getGenre()));

	if (mPlayers.getOriginalThemeText() == "1")
	{
		const std::string value = file->getMetadata(MetaDataId::Players);
		std::string players;
		es_most_players(Utils::RustText::view(value), &players, Utils::RustText::append);
		mPlayers.setValue(players);
	}
	else
		mPlayers.setValue(valueOrUnknown(file->getMetadata(MetaDataId::Players)));

	mName.setValue(file->getMetadata(MetaDataId::Name));
	mTextFavorite.setText(file->getFavorite() ? _("YES") : _("NO"));

	if (file->getType() == GAME)
	{
		mLastPlayed.setValue(file->getMetadata(MetaDataId::LastPlayed));
		mPlayCount.setValue(file->getMetadata(MetaDataId::PlayCount));
		mGameTime.setValue(Utils::Time::secondsToString(Utils::String::toInteger(file->getMetadata(MetaDataId::GameTime))));
	}
	else if (file->getType() == FOLDER)
		updateDetailsForFolder((FolderData*)file);

	for (auto extra : mThemeExtras)
		BindingManager::updateBindings(extra, file);
}
