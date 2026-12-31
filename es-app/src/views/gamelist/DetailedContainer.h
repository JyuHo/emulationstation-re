#pragma once

#include "components/DateTimeComponent.h"
#include "components/RatingComponent.h"
#include "components/ScrollableContainer.h"
#include "views/gamelist/BasicGameListView.h"
#include "views/gamelist/GameBadges.h"
#include "es_rust_details_motion.h"

class VideoComponent;
class ComponentGrid;

struct MdComponent
{
	std::string expectedType;

	std::string id;
	GuiComponent* component;

	std::string labelid;
	TextComponent* label;
};

class DetailedContainer
{
	friend class DetailedContainerHost;

  public:
	enum DetailedContainerType
	{
		DetailedView,
		VideoView,
		GridView
	};

	DetailedContainer(ISimpleGameListView* parent, GuiComponent* list, Window* window, DetailedContainerType viewType);
	~DetailedContainer();

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme);
	Vector3f getLaunchTarget(Vector2f* size = nullptr);

	// updateControls() is split into four stages so each file remains focused:
	// media paths, icon visibility, text rows and the fade/storyboard
	// transitions. They are only called from updateControls(), in that order.
	void updateMedia(FileData* file);
	void updateIcons(FileData* file);
	void updateText(FileData* file);
	// Applies the show/hide animations and activation storyboards after the
	// content has been refreshed or cleared.
	void updateAppearance(bool state, bool isClearing, int moveBy, bool isDeactivating, bool mediaOnly);
	void updateControls(FileData* file, bool isClearing, int moveBy = 0, bool isDeactivating = false, bool mediaOnly = false);

  protected:
	void initMDLabels();
	void initMDValues();

	std::vector<GuiComponent*> getComponents();
	std::vector<MdComponent> getMetaComponents();

	const char* getName()
	{
		return mParent->getName();
	}
	void addChild(GuiComponent* cmp)
	{
		mParent->addChild(cmp);
	}
	void removeChild(GuiComponent* cmp)
	{
		mParent->removeChild(cmp);
	}
	bool isChild(GuiComponent* cmp)
	{
		return mParent->isChild(cmp);
	}

	std::string mainPicture(FileData* file) const;
	void updateDetailsForFolder(FolderData* folder);
	void showFolderDescription(const std::vector<FileData*>& games);
	void showFolderPictures(const std::vector<FileData*>& games);
	std::string findGameExtras(FileData* file);
	void updateFolderViewAmbiantProperties();

	void disableComponent(GuiComponent* comp);

	static EsStories storiesOf(GuiComponent* comp);
	void fade(GuiComponent* comp, bool comes, int time);

	bool anyComponentHasStoryBoard();
	bool anyComponentHasStoryBoardRunning();

	void handleStoryBoard(GuiComponent* comp, bool activate, int moveBy, bool recursive = true);

	ISimpleGameListView* mParent;
	GuiComponent* mList;
	Window* mWindow;

	DetailedContainerType mViewType;

	TextComponent mDescription;

	void createVideo();
	void createImageComponent(ImageComponent** pImage, bool forceLoad = false, bool allowFading = false);
	void loadIfThemed(ImageComponent** pImage, const std::shared_ptr<ThemeData>& theme, const std::string& element, bool forceLoad = false, bool loadPath = false);
	void loadThemedExtras(FileData* file);
	void resetThemedExtras();

	std::string mPerGameExtrasPath;
	bool mIsPerGameExtrasPathBinding;

	ImageComponent* mImage;
	ImageComponent* mThumbnail;
	VideoComponent* mVideo;

	ImageComponent* mFlag;

	TextComponent mLblRating, mLblReleaseDate, mLblDeveloper, mLblPublisher, mLblGenre, mLblPlayers, mLblLastPlayed, mLblPlayCount, mLblGameTime, mLblFavorite;
	TextComponent mDeveloper, mPublisher, mGenre, mPlayers, mPlayCount, mName, mGameTime, mTextFavorite;

	RatingComponent mRating;
	DateTimeComponent mReleaseDate, mLastPlayed;

	std::vector<GamePicture> mPictures;
	std::vector<GameBadge> mBadges;

	std::vector<GuiComponent*> mThemeExtras;

	void createFolderGrid(Vector2f targetSize, std::vector<std::string> thumbs);
	ComponentGrid* mFolderView;

	std::shared_ptr<ThemeData> mTheme;
	std::shared_ptr<ThemeData> mCustomTheme;

	bool mState;
};

class DetailedContainerHost
{
  public:
	DetailedContainerHost(ISimpleGameListView* parent, GuiComponent* list, Window* window, DetailedContainer::DetailedContainerType viewType);
	~DetailedContainerHost();

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme);
	Vector3f getLaunchTarget(Vector2f* size = nullptr);

	// Shows the selected game of a list, or none while it moves fast
	template <typename List>
	void follow(List& list, FileData* selected)
	{
		updateForList(list.size(), list.getCursorIndex(), list.getLastCursor(), list.getScrollingVelocity(), list.isScrolling(), selected);
	}
	void updateControls(FileData* file, bool isClearing, int moveBy = 0);
	void refreshMedia(FileData* file, const std::string& changedFile);
	void update(int deltaTime);

  private:
	void updateForList(size_t size, int cursorIndex, int lastCursor, int scrollingVelocity, bool isScrolling, FileData* selected);
	void replace(int moveBy);

	FileData* mActiveFile;

	ISimpleGameListView* mParent;
	GuiComponent* mList;
	Window* mWindow;
	DetailedContainer::DetailedContainerType mViewType;

	DetailedContainer* mContainer;
	std::vector<DetailedContainer*> mContainers;
	std::shared_ptr<ThemeData> mTheme;
};
