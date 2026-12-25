#pragma once
#ifndef ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H
#define ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H

#include "Log.h"
#include "components/IList.h"
#include "resources/TextureResource.h"
#include "GridTileComponent.h"
#include "animations/LambdaAnimation.h"
#include "Settings.h"
#include "Sound.h"
#include <algorithm>
#include <cmath>
#include "LocaleES.h"
#include "components/ScrollbarComponent.h"
#include "components/ImageGridGroupTemplate.h"
#include "components/TextComponent.h"
#include <set>
#include <map>
#include <numeric>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <unordered_map>
#include "InputManager.h"
#include "utils/Delegate.h"
#include "BindingManager.h"
#include "ImageGridSort.h"

#define EXTRAITEMS 2   // as in grid.rs
#define ALLOWANIMATIONS (Settings::PowerSaverMode() != "instant" && Settings::TransitionStyle() != "instant")
#define HOLD_TIME 1000

enum ScrollDirection
{
	SCROLL_VERTICALLY,
	SCROLL_HORIZONTALLY
};

enum ImageSource
{
	THUMBNAIL,
	IMAGE,
	MARQUEE,
	MARQUEEORTEXT,
	FANART,
	TITLESHOT,
	BOXART,
	CARTRIDGE,
	BOXBACK,
	MIX
};

enum CenterSelection
{
	FULL,
	PARTIAL,
	NEVER
};

struct ImageGridData
{
	std::shared_ptr<GridTileComponent> tile;
	std::string texturePath;
	int sourceIndex = 0;   // original insertion order (restored when ungrouping)
};

// Group of consecutive entries sharing the same property value (see setGroupBy)
struct ImageGridGroup
{
	std::string label;
	int firstIndex = 0;   // index of the group's first entry
	int count = 0;
	float y = 0;                           // top of the header (before padding / camera)
	std::shared_ptr<GuiComponent> header;   // created on demand: <groupTemplate>, else <text name="gridgroup">
	int scrollCol = 0;                     // band mode: first visible column of the band (target)
	float scrollX = 0;                     // band mode: current horizontal offset in px (animated)
};

// Sort value of an entry (sortBy): numeric if the whole text is a number, otherwise natural comparison
// Type trait to check if a type derives from IBindable
template <typename T>
struct is_bindable : std::is_base_of<IBindable, std::remove_pointer_t<T>>
{
};

template <typename T>
// Image grid component.
//
// Lays out GridTileComponents in rows/columns, supports grouping by a metadata
// property and animates horizontal/vertical band scrolling. The template
// implementation is split into ImageGridComponent*.inl files by responsibility
// (core, layout, groups, tiles, input, view); this header only keeps the
// declarations and the small bindable helpers. Group headers are rendered as
// separate labels between tiles, and the visible range is precomputed so only
// the tiles around the cursor are instantiated.
class ImageGridComponent : public IList<ImageGridData, T>
{
  protected:
	using IList<ImageGridData, T>::mEntries;
	using IList<ImageGridData, T>::listUpdate;
	using IList<ImageGridData, T>::listInput;
	using IList<ImageGridData, T>::listRenderTitleOverlay;
	using IList<ImageGridData, T>::getTransform;
	using IList<ImageGridData, T>::mSize;
	using IList<ImageGridData, T>::mCursor;
	using IList<ImageGridData, T>::mShowing;
	using IList<ImageGridData, T>::mVisible;
	using typename IList<ImageGridData, T>::Entry;
	using IList<ImageGridData, T>::mWindow;

  public:
	using IList<ImageGridData, T>::size;
	using IList<ImageGridData, T>::isScrolling;
	using IList<ImageGridData, T>::stopScrolling;
	using IList<ImageGridData, T>::updateBindings;

	ImageGridComponent(Window* window);

	std::string getThemeTypeName() override
	{
		return "imagegrid";
	}

	void add(const std::string& name, const std::string& imagePath, const T& obj);
	void clear() override;

	void setImage(const std::string& imagePath, const T& obj, bool force = false);
	std::string getImage(const T& obj);

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	void onSizeChanged() override;
	inline void setCursorChangedCallback(const std::function<void(CursorState state)>& func)
	{
		mCursorChangedCallback = func;
	}

	void setThemeName(std::string name)
	{
		mName = std::move(name);
	};

	void topWindow(bool isTop) override;
	void onShow() override;
	void onHide() override;
	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;

	void setOpacity(unsigned char opacity) override;

	ImageSource getImageSource()
	{
		return mImageSource;
	};

	void setGridSizeOverride(Vector2f size);

	std::shared_ptr<GridTileComponent> getSelectedTile();

	void resetLastCursor()
	{
		mLastCursor = -1;
		mLastCursorState = CursorState::CURSOR_STOPPED;
	}
	int getLastCursor()
	{
		return mLastCursor;
	}

	bool onMouseClick(int button, bool pressed, int x, int y) override;
	void onMouseMove(int x, int y) override;
	bool onMouseWheel(int delta) override;
	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;

	int getCursorIndex() override
	{
		if (mEntriesReordered && mCursor >= 0 && mCursor < (int)mEntries.size())
			return mEntries[mCursor].data.sourceIndex;

		return mCursor;
	}

	// In insertion order, also when grouping reordered the entries (grid.getObjects() in scripts)
	std::vector<T> getObjects() override;

	void setCursorIndex(int index, bool force = false) override
	{
		if (mEntriesReordered && index >= 0 && index < (int)mEntries.size())
		{
			int current = -1;

			if (mEntries[index].data.sourceIndex == index)   // common case: entry stayed in place
				current = index;
			else
			{
				for (int i = 0; i < (int)mEntries.size(); i++)
				{
					if (mEntries[i].data.sourceIndex == index)
					{
						current = i;
						break;
					}
				}
			}

			if (current < 0)
				return;

			index = current;
		}

		IList<ImageGridData, T>::setCursorIndex(index, force);
	}

	Vector3f getCameraOffset()
	{
		if (isVertical())
			return Vector3f(0, mCameraOffset, 0);

		return Vector3f(mCameraOffset, 0, 0);
	}

	Delegate<ILongMouseClickEvent> longMouseClick;

	void preloadTiles();

	// Groups entries according to IBindable::getProperty(property). Empty = no groups.
	// Entries are physically reordered (stable sort) so that each group is contiguous; the original order
	// is restored when ungrouping. sortByLabel=true (default): groups in alphabetical order (case-insensitive);
	// false: groups in order of first appearance.
	void setGroupBy(const std::string& property, bool sortByLabel = true)
	{
		if (mGroupBy == property && mGroupSortByLabel == sortByLabel)
			return;

		mGroupBy = property;
		mGroupSortByLabel = sortByLabel;

		for (auto& entry : mEntries)
			entry.data.tile = nullptr;

		resetGrid();
	}

	const std::string& getGroupBy() const
	{
		return mGroupBy;
	}

	// Sorts entries according to IBindable::getProperty(property) (within each group if groups are active).
	// Numbers are compared numerically, text in case-insensitive natural order, missing values last.
	// Empty = original insertion order. Theme: <sortBy>name</sortBy> and <sortDescending>true</sortDescending>
	void setSortBy(const std::string& property, bool descending = false)
	{
		if (mSortBy == property && mSortDescending == descending)
			return;

		mSortBy = property;
		mSortDescending = descending;

		for (auto& entry : mEntries)
			entry.data.tile = nullptr;

		resetGrid();
	}

	const std::string& getSortBy() const
	{
		return mSortBy;
	}

	// Groups always placed at the end, in the given order, regardless of how groups are sorted (e.g. {"collections"}).
	// Case-insensitive comparison with the value of the groupBy property. To be called by the code that fills the grid.
	void setGroupsAtEnd(const std::vector<std::string>& labels)
	{
		if (mGroupsAtEnd == labels)
			return;

		mGroupsAtEnd = labels;

		for (auto& entry : mEntries)
			entry.data.tile = nullptr;

		resetGrid();
	}

	const std::vector<std::string>& getGroupsAtEnd() const
	{
		return mGroupsAtEnd;
	}

	// Groups always placed at the start, in the given order (e.g. {"favorites"}), before all the others.
	// Case-insensitive comparison with the value of the groupBy property.
	// Theme: <groupsAtStart>favorites;recent</groupsAtStart> and <groupsAtEnd>collections;other</groupsAtEnd>
	void setGroupsAtStart(const std::vector<std::string>& labels)
	{
		if (mGroupsAtStart == labels)
			return;

		mGroupsAtStart = labels;

		for (auto& entry : mEntries)
			entry.data.tile = nullptr;

		resetGrid();
	}

	const std::vector<std::string>& getGroupsAtStart() const
	{
		return mGroupsAtStart;
	}

	// Band mode (Netflix / Prime Video style): each group fits on a single row that scrolls horizontally,
	// the bands scroll vertically. No effect if groups are not active. Theme: <groupBands>true</groupBands>
	void setGroupBands(bool bands)
	{
		if (mGroupBands == bands)
			return;

		mGroupBands = bands;

		for (auto& entry : mEntries)
			entry.data.tile = nullptr;

		resetGrid();
	}

	bool getGroupBands() const
	{
		return mGroupBands;
	}

  protected:
	void onCursorChanged(const CursorState& state) override;
	void onScroll(int /*amt*/) override
	{
		if (!mScrollSound.empty())
			Sound::get(mScrollSound)->play();
	}

  private:
	void resetGrid();
	void calcGridDimension();

	void ensureVisibleTileExist();
	Vector2i getVisibleRange();
	void loadTile(std::shared_ptr<GridTileComponent> tile, typename IList<ImageGridData, T>::Entry& entry);
	std::shared_ptr<GridTileComponent> createTile(int i, Vector2f tileDistance, Vector2f startPosition);

	// The tiles, as Rust knows them
	EsGrid getGrid()
	{
		return { { mTileSize.x(), mTileSize.y() }, { mMargin.x(), mMargin.y() }, { mGridDimension.x(), mGridDimension.y() }, isVertical(), mLastRowPartial };
	}

	EsGridCenter getCenter() const
	{
		return static_cast<EsGridCenter>(mCenterSelection);
	}

	inline bool isVertical()
	{
		return mScrollDirection == SCROLL_VERTICALLY;
	};

	// GROUPS (vertical scrolling only, without centerSelection)
	inline bool hasGroups()
	{
		return !mGroupBy.empty() && isVertical() && mCenterSelection == CenterSelection::NEVER;
	}

	std::string getGroupKey(const typename IList<ImageGridData, T>::Entry& entry);
	void computeLayout();
	float getGroupedCameraOffset();
	int moveByRows(int rows);
	void ensureGroupText(ImageGridGroup& group);

	bool arrangeEntries(std::vector<std::string>& groupKeys, bool grouped);
	bool restoreEntryOrder();
	std::string getSortValue(const typename IList<ImageGridData, T>::Entry& entry);

	std::string mSortBy;
	bool mSortDescending;

	std::vector<std::string> mGroupsAtStart;
	std::vector<std::string> mGroupsAtEnd;
	static int findGroupLabel(const std::vector<std::string>& labels, const std::string& label);
	int getGroupAtStartIndex(const std::string& label);
	int getGroupAtEndIndex(const std::string& label);
	void applyEntryOrder(const std::vector<int>& order);

	bool mGroupSortByLabel;
	bool mEntriesReordered;   // mEntries has been permuted by grouping
	int mNextSourceIndex;

	// BANDS
	inline bool hasBands()
	{
		return hasGroups() && mGroupBands;
	}

	int remapBandMove(int from, int axis, int step);
	void scrollBandToCursor(bool animate);
	float getBandScrollX(const std::shared_ptr<GridTileComponent>& tile);
	bool isInBandWindow(int i);
	void animateBandTo(int band, float targetX, bool animate);
	int getBandAtScreenY(int y);
	void dragBand(int dx);
	void endBandDrag();

	int mDragAxis;   // mouse drag in band mode: 0 = undecided, 1 = horizontal, 2 = vertical
	int mDragBand;   // band grabbed at press time
	int mScreenY;    // top of the component on screen (updated at render)
	float mScreenScaleY;

	bool mGroupBands;
	int mBandAxis;           // keyboard-driven movement: 0 = none, 1 = horizontal, 2 = vertical
	int mBandStep;           // number of bands per vertical step (page up/down)
	int mWantedSlot;         // visual column kept during vertical moves
	int mWantedSlotCursor;   // cursor to which mWantedSlot applies

	std::string mGroupBy;
	const ThemeData::ThemeElement* mGroupTemplate = nullptr;   // <groupTemplate> of the theme (mTheme owns it)
	float mGroupHeaderHeight;   // px
	float mGroupSpacing;        // px between the end of a group and the next header
	bool mLayoutDirty;
	float mGroupCamera;   // camera target (independent of the animation in progress)

	std::vector<ImageGridGroup> mGroups;
	std::vector<Vector2i> mCells;    // (col, row) of each entry
	std::vector<float> mRowTop;      // y of the top of each row
	std::vector<float> mRowReveal;   // y to make visible in order to show the row (header if first row of the group)
	std::vector<int> mRowFirst;      // index of the first entry of each row

	bool mEntriesDirty;

	int mLastCursor;
	CursorState mLastCursorState;

	std::string mDefaultGameTexture;
	std::string mDefaultFolderTexture;
	std::string mDefaultLogoBackgroundTexture;

	std::vector<std::shared_ptr<GridTileComponent>> mVisibleTiles;
	int mLastVisibleStart = -1;
	int mLastVisibleEnd = -1;

	// TILES
	bool mLastRowPartial;
	bool mAnimateSelection;
	Vector2f mAutoLayout;
	float mAutoLayoutZoom;
	Vector4f mPadding;
	Vector2f mMargin;
	Vector2f mTileSize;
	Vector2i mGridDimension;
	Vector2f mGridSizeOverride;

	std::string mScrollSound;

	std::shared_ptr<ThemeData> mTheme;

	std::string mName;

	int mStartPosition;

	bool mAllowVideo;
	float mVideoDelay;

	// MISCELLANEOUS
	CenterSelection mCenterSelection;

	bool mScrollLoop;

	ScrollDirection mScrollDirection;
	ImageSource mImageSource;

	ScrollbarComponent mScrollbar;

	std::function<void(CursorState state)> mCursorChangedCallback;

	// Mouse
	int mPressedCursor;
	Vector2i mPressedPoint;
	bool mIsDragging;
	int mTimeHoldingButton;

	float mTotalHeight;
	float mCameraOffset;

	std::map<int, std::shared_ptr<GridTileComponent>> mScrollLoopTiles;

	// Handle pointer types derived from IBindable
	template <typename U = T>
	typename std::enable_if<is_bindable<U>::value, IBindable*>::type
	getBindable(const typename IList<ImageGridData, T>::Entry& entry)
	{
		IBindable* bindingPtr = static_cast<IBindable*>(entry.object);
		return bindingPtr;
	}

	// Handle other types
	template <typename U = T>
	typename std::enable_if<!is_bindable<U>::value, IBindable*>::type
	getBindable(const typename IList<ImageGridData, T>::Entry& entry)
	{
		return nullptr;
	}
};

#include "ImageGridComponentCore.inl"
#include "ImageGridComponentLayout.inl"
#include "ImageGridComponentGroups.inl"
#include "ImageGridComponentTiles.inl"
#include "ImageGridComponentInput.inl"
#include "ImageGridComponentView.inl"

#endif   // ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H
