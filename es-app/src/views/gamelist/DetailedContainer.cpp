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

DetailedContainer::DetailedContainer(ISimpleGameListView* parent, GuiComponent* list, Window* window, DetailedContainerType viewType)
    : mParent(parent), mList(list), mWindow(window), mViewType(viewType),
      mDescription(window),
      mIsPerGameExtrasPathBinding(false), mImage(nullptr), mThumbnail(nullptr), mVideo(nullptr),
      mFlag(nullptr), mHidden(nullptr), mFavorite(nullptr),
      mNotFavorite(nullptr), mKidGame(nullptr),
      mNotKidGame(nullptr), mCheevos(nullptr),
      mNotCheevos(nullptr), mNetplay(nullptr),
      mNotNetplay(nullptr), mManual(nullptr),
      mNoManual(nullptr), mMap(nullptr),
      mNoMap(nullptr), mSaveState(nullptr),
      mNoSaveState(nullptr), mGunGame(nullptr),
      mNotGunGame(nullptr), mWheelGame(nullptr),
      mNotWheelGame(nullptr), mTrackballGame(nullptr),
      mNotTrackballGame(nullptr), mSpinnerGame(nullptr),
      mNotSpinnerGame(nullptr), mLblRating(window),

      mLblReleaseDate(window), mLblDeveloper(window), mLblPublisher(window), mLblGenre(window),
      mLblPlayers(window), mLblLastPlayed(window), mLblPlayCount(window), mLblGameTime(window), mLblFavorite(window), mDeveloper(window),

      mPublisher(window), mGenre(window), mPlayers(window), mPlayCount(window),
      mName(window), mGameTime(window), mTextFavorite(window), mRating(window),
      mReleaseDate(window), mLastPlayed(window), mFolderView(nullptr), mState(true)
{
	std::vector<MdImage> mdl = {
		// Metadata that can be substituted if not found
		{ "md_marquee", { MetaDataId::Marquee, MetaDataId::Wheel } },
		{ "md_fanart", { MetaDataId::FanArt, MetaDataId::TitleShot, MetaDataId::Image } },
		{ "md_titleshot", { MetaDataId::TitleShot, MetaDataId::Image } },
		{ "md_boxart", { MetaDataId::BoxArt, MetaDataId::Thumbnail } },
		{ "md_wheel", { MetaDataId::Wheel, MetaDataId::Marquee } },
		{ "md_cartridge", { MetaDataId::Cartridge } },
		{ "md_boxback", { MetaDataId::BoxBack } },
		{ "md_mix", { MetaDataId::Mix, MetaDataId::Image, MetaDataId::Thumbnail } },

		// Medias  that can't be substituted even if not found
		{ "md_image_only", { MetaDataId::Image } },
		{ "md_thumbnail_only", { MetaDataId::Thumbnail } },
		{ "md_marquee_only", { MetaDataId::Marquee } },
		{ "md_wheel_only", { MetaDataId::Wheel } },
		{ "md_fanart_only", { MetaDataId::FanArt } },
		{ "md_titleshot_only", { MetaDataId::TitleShot } },
		{ "md_boxart_only", { MetaDataId::BoxArt } },
		{ "md_boxback_only", { MetaDataId::BoxBack } },
		{ "md_cartridge_only", { MetaDataId::Cartridge } },
		{ "md_boxback_only", { MetaDataId::BoxBack } },
		{ "md_mix_only", { MetaDataId::Mix } }
	};

	for (const auto& md : mdl)
		mdImages.push_back(md);

	const float padding = 0.01f;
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

	mDescription.setPosition(mSize.x() * padding, mSize.y() * 0.65f);
	mDescription.setSize(mSize.x() * (0.50f - 2 * padding), mSize.y() - mDescription.getPosition().y());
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
