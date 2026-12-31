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
#include "es_rust_ui_final_views.h"

DetailedContainer::DetailedContainer(ISimpleGameListView* parent, GuiComponent* list, Window* window, DetailedContainerType viewType)
    : mParent(parent), mList(list), mWindow(window), mViewType(viewType),
      mDescription(window),
      mIsPerGameExtrasPathBinding(false), mImage(nullptr), mThumbnail(nullptr), mVideo(nullptr),
      mFlag(nullptr), mPictures(GamePicture::all()), mBadges(GameBadge::all()),
      mLblRating(window),

      mLblReleaseDate(window), mLblDeveloper(window), mLblPublisher(window), mLblGenre(window),
      mLblPlayers(window), mLblLastPlayed(window), mLblPlayCount(window), mLblGameTime(window), mLblFavorite(window), mDeveloper(window),

      mPublisher(window), mGenre(window), mPlayers(window), mPlayCount(window),
      mName(window), mGameTime(window), mTextFavorite(window), mRating(window),
      mReleaseDate(window), mLastPlayed(window), mFolderView(nullptr), mState(true)
{
	auto mSize = mParent->getSize();

	if (mViewType == DetailedContainerType::GridView)
	{
		mLblRating.setVisible(false);
		mLblReleaseDate.setVisible(false);
		mLblDeveloper.setVisible(false);
		mLblPublisher.setVisible(false);
		mLblGenre.setVisible(false);
		mLblPlayers.setVisible(false);
		mLblLastPlayed.setVisible(false);
		mLblPlayCount.setVisible(false);
		mName.setVisible(false);
		mPlayCount.setVisible(false);
		mLastPlayed.setVisible(false);
		mPlayers.setVisible(false);
		mGenre.setVisible(false);
		mPublisher.setVisible(false);
		mDeveloper.setVisible(false);
		mReleaseDate.setVisible(false);
		mRating.setVisible(false);
		mDescription.setVisible(false);
	}

	// metadata labels + values
	mLblGameTime.setVisible(false);
	mGameTime.setVisible(false);
	mLblFavorite.setVisible(false);
	mTextFavorite.setVisible(false);

	// image
	if (mViewType == DetailedContainerType::DetailedView)
		createImageComponent(&mImage);

	mLblRating.setText(_("Rating") + ": ");
	addChild(&mLblRating);
	addChild(&mRating);
	mLblReleaseDate.setText(_("Released") + ": ");
	addChild(&mLblReleaseDate);
	addChild(&mReleaseDate);
	mLblDeveloper.setText(_("Developer") + ": ");
	addChild(&mLblDeveloper);
	addChild(&mDeveloper);
	mLblPublisher.setText(_("Publisher") + ": ");
	addChild(&mLblPublisher);
	addChild(&mPublisher);
	mLblGenre.setText(_("Genre") + ": ");
	addChild(&mLblGenre);
	addChild(&mGenre);
	mLblPlayers.setText(_("Players") + ": ");
	addChild(&mLblPlayers);
	addChild(&mPlayers);
	mLblLastPlayed.setText(_("Last played") + ": ");
	addChild(&mLblLastPlayed);
	mLastPlayed.setDisplayRelative(true);
	addChild(&mLastPlayed);
	mLblPlayCount.setText(_("Times played") + ": ");
	addChild(&mLblPlayCount);
	addChild(&mPlayCount);
	mLblGameTime.setText(_("Game time") + ": ");
	addChild(&mLblGameTime);
	addChild(&mGameTime);
	mLblFavorite.setText(_("Favorite") + ": ");
	addChild(&mLblFavorite);
	addChild(&mTextFavorite);

	mName.setPosition(mSize.x(), mSize.y());
	mName.setDefaultZIndex(40);
	mName.setColor(0xAAAAAAFF);
	mName.setFont(Font::get(FONT_SIZE_MEDIUM));
	mName.setHorizontalAlignment(ALIGN_CENTER);
	addChild(&mName);

	const float screen[] = { mSize.x(), mSize.y() };
	const EsFinalLayoutRect description = es_final_description_layout(screen);
	mDescription.setPosition(description.x, description.y);
	mDescription.setSize(description.width, description.height);
	mDescription.setDefaultZIndex(40);
	mDescription.setFont(Font::get(FONT_SIZE_SMALL));
	mDescription.setVerticalAlignment(ALIGN_TOP);
	mDescription.setAutoScroll(TextComponent::AutoScrollType::VERTICAL);
	addChild(&mDescription);

	initMDLabels();
	initMDValues();
}

std::vector<MdComponent> DetailedContainer::getMetaComponents()
{
	std::vector<MdComponent> mdl = {
		{ "rating", "md_rating", &mRating, "md_lbl_rating", &mLblRating },
		{ "datetime", "md_releasedate", &mReleaseDate, "md_lbl_releasedate", &mLblReleaseDate },
		{ "text", "md_developer", &mDeveloper, "md_lbl_developer", &mLblDeveloper },
		{ "text", "md_publisher", &mPublisher, "md_lbl_publisher", &mLblPublisher },
		{ "text", "md_genre", &mGenre, "md_lbl_genre", &mLblGenre },
		{ "text", "md_players", &mPlayers, "md_lbl_players", &mLblPlayers },
		{ "datetime", "md_lastplayed", &mLastPlayed, "md_lbl_lastplayed", &mLblLastPlayed },
		{ "text", "md_playcount", &mPlayCount, "md_lbl_playcount", &mLblPlayCount },
		{ "text", "md_gametime", &mGameTime, "md_lbl_gametime", &mLblGameTime },
		{ "text", "md_favorite", &mTextFavorite, "md_lbl_favorite", &mLblFavorite }
	};
	return mdl;
}
