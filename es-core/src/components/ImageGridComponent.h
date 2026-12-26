#pragma once
#ifndef ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H
#define ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H

#include "Log.h"
#include "components/IList.h"
#include "components/RustCanvas.h"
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
#include <cstdlib>
#include <memory>
#include "InputManager.h"
#include "utils/Delegate.h"
#include "utils/RustTexts.h"
#include "es_rust_grid.h"
#include "BindingManager.h"

// Last cursor of a grid whose tile was already the selected one
#define SAME_TILE -9999
#define ALLOWANIMATIONS (Settings::PowerSaverMode() != "instant" && Settings::TransitionStyle() != "instant")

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

struct ImageGridData
{
	std::shared_ptr<GridTileComponent> tile;
	std::string texturePath;
	int sourceIndex = 0;   // original insertion order (restored when ungrouping)
};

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
// (core, setters, layout, groups, tiles, input, mouse, view, theme); this header
// only keeps the declarations and the small bindable helpers. Rust knows where the
// tiles are, which ones are needed, how the grid and its groups scroll, the keys
// and the mouse: rust/es-utils/src/grid_widget.rs.
class ImageGridComponent : public IList<ImageGridData, T>
{
  protected:
	using IList<ImageGridData, T>::mEntries;
	using IList<ImageGridData, T>::listUpdate;
	using IList<ImageGridData, T>::listInput;
	using IList<ImageGridData, T>::listRenderTitleOverlay;
	using IList<ImageGridData, T>::state;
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

	int getCursorIndex() override;

	// In insertion order, also when grouping reordered the entries (grid.getObjects() in scripts)
	std::vector<T> getObjects() override;

	void setCursorIndex(int index, bool force = false) override;

	Vector3f getCameraOffset();

	Delegate<ILongMouseClickEvent> longMouseClick;

	void preloadTiles();

	// Groups entries according to IBindable::getProperty(property). Empty = no groups.
	// Entries are physically reordered (stable sort) so that each group is contiguous; the original order
	// is restored when ungrouping. sortByLabel=true (default): groups in alphabetical order (case-insensitive);
	// false: groups in order of first appearance.
	void setGroupBy(const std::string& property, bool sortByLabel = true);

	const std::string& getGroupBy() const
	{
		return mGroupBy;
	}

	// Sorts entries according to IBindable::getProperty(property) (within each group if groups are active).
	// Numbers are compared numerically, text in case-insensitive natural order, missing values last.
	// Empty = original insertion order. Theme: <sortBy>name</sortBy> and <sortDescending>true</sortDescending>
	void setSortBy(const std::string& property, bool descending = false);

	const std::string& getSortBy() const
	{
		return mSortBy;
	}

	// Groups always placed at the end, in the given order, regardless of how groups are sorted (e.g. {"collections"}).
	// Case-insensitive comparison with the value of the groupBy property. To be called by the code that fills the grid.
	void setGroupsAtEnd(const std::vector<std::string>& labels);

	const std::vector<std::string>& getGroupsAtEnd() const
	{
		return mGroupsAtEnd;
	}

	// Groups always placed at the start, in the given order (e.g. {"favorites"}), before all the others.
	// Case-insensitive comparison with the value of the groupBy property.
	// Theme: <groupsAtStart>favorites;recent</groupsAtStart> and <groupsAtEnd>collections;other</groupsAtEnd>
	void setGroupsAtStart(const std::vector<std::string>& labels);

	const std::vector<std::string>& getGroupsAtStart() const
	{
		return mGroupsAtStart;
	}

	// Band mode (Netflix / Prime Video style): each group fits on a single row that scrolls horizontally,
	// the bands scroll vertically. No effect if groups are not active. Theme: <groupBands>true</groupBands>
	void setGroupBands(bool bands);

	bool getGroupBands() const
	{
		return mOptions->hasBands;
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
	void measureGrid();
	void remakeTiles();

	// The state that Rust keeps, once it knows the tiles
	EsComponent* rustGrid()
	{
		es_grid_set_items(state(), static_cast<int32_t>(mEntries.size()), mCursor);
		return state();
	}
	void moveGrid(bool animate);   // to the selected tile
	void moveBand(bool animate);

	void ensureVisibleTileExist();
	void showTile(int index);
	void hideTile(typename IList<ImageGridData, T>::Entry& entry);
	void loadTile(std::shared_ptr<GridTileComponent> tile, typename IList<ImageGridData, T>::Entry& entry);
	std::shared_ptr<GridTileComponent> createTile(int place);
	Transform4x4f getTileTransform(const Transform4x4f& trans, const std::shared_ptr<GridTileComponent>& tile);

	bool selectTile(Vector3f from, bool startsVideo = true);
	void unselectTiles(bool animate);
	bool selectCursorTile();

	void onMousePressed(int x, int y);
	void onMouseReleased(const EsGridReleased& released);

	void applyThemeLayout(const ThemeData::ThemeElement* elem, bool hasSize);
	void applyThemeSource(const ThemeData::ThemeElement* elem);
	void applyThemeScroll(const ThemeData::ThemeElement* elem);
	void applyThemeImages(const ThemeData::ThemeElement* elem);
	void applyThemeGroups(const ThemeData::ThemeElement* elem);
	void renderDebug(const Transform4x4f& trans);
	void renderTiles(const Transform4x4f& trans);
	void renderScrollbar(const Transform4x4f& parentTrans);

	Vector2f getTileSize() const
	{
		return Vector2f(mOptions->tile[0], mOptions->tile[1]);
	}

	std::string getGroupKey(const typename IList<ImageGridData, T>::Entry& entry);
	void computeLayout();
	void ensureGroupText(size_t group);

	bool arrangeEntries(std::vector<std::string>& groupKeys, bool grouped);
	bool restoreEntryOrder();
	std::string getSortValue(const typename IList<ImageGridData, T>::Entry& entry);

	std::string mSortBy;
	bool mSortDescending;

	std::vector<std::string> mGroupsAtStart;
	std::vector<std::string> mGroupsAtEnd;
	void applyEntryOrder(const std::vector<int>& order);

	bool mGroupSortByLabel;
	bool mEntriesReordered;   // mEntries has been permuted by grouping
	int mNextSourceIndex;

	std::string mGroupBy;
	const ThemeData::ThemeElement* mGroupTemplate = nullptr;   // <groupTemplate> of the theme (mTheme owns it)
	bool mLayoutDirty;

	EsGridOptions* mOptions;                               // what the theme asks for
	std::vector<std::shared_ptr<GuiComponent>> mHeaders;   // of each group, created on demand: <groupTemplate>, else <text name="gridgroup">

	bool mEntriesDirty;

	int mLastCursor;
	CursorState mLastCursorState;

	std::string mDefaultGameTexture;
	std::string mDefaultFolderTexture;
	std::string mDefaultLogoBackgroundTexture;

	std::vector<std::shared_ptr<GridTileComponent>> mVisibleTiles;

	// TILES
	bool mAnimateSelection;
	float mAutoLayoutZoom;
	Vector2f mGridSizeOverride;

	std::string mScrollSound;

	std::shared_ptr<ThemeData> mTheme;

	std::string mName;

	bool mAllowVideo;
	float mVideoDelay;

	// MISCELLANEOUS
	ImageSource mImageSource;

	ScrollbarComponent mScrollbar;

	std::function<void(CursorState state)> mCursorChangedCallback;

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
#include "ImageGridComponentSetters.inl"
#include "ImageGridComponentLayout.inl"
#include "ImageGridComponentGroups.inl"
#include "ImageGridComponentTiles.inl"
#include "ImageGridComponentInput.inl"
#include "ImageGridComponentMouse.inl"
#include "ImageGridComponentView.inl"
#include "ImageGridComponentTheme.inl"

#endif   // ES_CORE_COMPONENTS_IMAGE_GRID_COMPONENT_H
