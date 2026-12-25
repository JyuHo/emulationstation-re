#pragma once
#ifndef ES_APP_COMPONENTS_TEXT_LIST_COMPONENT_H
#define ES_APP_COMPONENTS_TEXT_LIST_COMPONENT_H

#include "components/IList.h"
#include "math/Misc.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Sound.h"
#include <memory>
#include "components/ScrollbarComponent.h"
#include "Settings.h"
#include "Window.h"
#include "InputManager.h"
#include "utils/Delegate.h"
#include "CarouselComponent.h"
#include "BindingManager.h"

#define HOLD_TIME 1000

class TextCache;

struct TextListData
{
	unsigned int colorId;
	std::shared_ptr<TextCache> textCache;
	std::shared_ptr<GuiComponent> itemTemplate;
};

template <typename T>
struct is_textlist_bindable : std::is_base_of<IBindable, std::remove_pointer_t<T>>
{
};

// A graphical list. Supports multiple colors for rows and scrolling.
template <typename T>
class TextListComponent : public IList<TextListData, T>
{
  protected:
	using IList<TextListData, T>::mEntries;                 // list rows
	using IList<TextListData, T>::listUpdate;               // base scrolling
	using IList<TextListData, T>::listInput;                // base navigation
	using IList<TextListData, T>::listRenderTitleOverlay;   // overlay
	using IList<TextListData, T>::getTransform;             // local transform
	using IList<TextListData, T>::mSize;                    // component size
	using IList<TextListData, T>::mCursor;                  // selected row
	using IList<TextListData, T>::mIsMouseOver;             // hover state
	using IList<TextListData, T>::mScroll;                  // scroll speed
	using IList<TextListData, T>::mWindow;                  // parent window
	using typename IList<TextListData, T>::Entry;

  public:
	using IList<TextListData, T>::size;            // row count
	using IList<TextListData, T>::getSize;         // component size
	using IList<TextListData, T>::getChild;        // child lookup
	using IList<TextListData, T>::getChildCount;   // child count
	using IList<TextListData, T>::isScrolling;     // scrolling state
	using IList<TextListData, T>::stopScrolling;   // stop scrolling
	using IList<TextListData, T>::setOpacity;      // fade support
	using IList<TextListData, T>::getOpacity;      // fade support
	using IList<TextListData, T>::onShow;          // visibility
	using IList<TextListData, T>::onHide;          // visibility
	using IList<TextListData, T>::isShowing;       // visibility

	TextListComponent(Window* window);

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	void onShow() override;
	void onHide() override;
	void setOpacity(unsigned char opacity) override;

	void add(const std::string& name, const T& obj, unsigned int colorId);

	enum Alignment
	{
		ALIGN_LEFT,
		ALIGN_CENTER,
		ALIGN_RIGHT
	};

	std::string getThemeTypeName() override;

	void setAlignment(Alignment align);
	void setCursorChangedCallback(const std::function<void(CursorState state)>& func);
	void setFont(const std::shared_ptr<Font>& font);
	void setUppercase(bool uppercase);
	void setSelectorHeight(float selectorScale);
	void setSelectorOffsetY(float selectorOffsetY);
	void setSelectorColor(unsigned int color);
	void setSelectorColorEnd(unsigned int color);
	void setSelectorColorGradientHorizontal(bool horizontal);
	void setSelectedColor(unsigned int color);
	using GuiComponent::setColor;
	void setColor(unsigned int id, unsigned int color);
	void setLineSpacing(float lineSpacing);
	void setBonusTextColor(unsigned int color);
	void setBonusSelectedTextColor(unsigned int color);

	void onSizeChanged() override;

	void resetLastCursor();
	int getLastCursor();

	bool onMouseClick(int button, bool pressed, int x, int y) override;
	void onMouseMove(int x, int y) override;
	bool onMouseWheel(int delta) override;
	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;

	Delegate<ILongMouseClickEvent> longMouseClick;

  protected:
	void onScroll(int amt) override;
	void onCursorChanged(const CursorState& state) override;

  private:
	void updateCameraOffset();
	// rows the camera shows, with two extra template rows on either side
	void getRowRange(float rowHeight, int& first, int& end) const;
	float getRowHeight() const;
	float getTotalRowHeight() const;

	ThemeData::ThemeElement mItemTemplate;

	int mMarqueeOffset;
	int mMarqueeOffset2;
	int mMarqueeTime;

	int mLineCount;

	int mLastCursor;
	CursorState mLastCursorState;

	Alignment mAlignment;
	float mHorizontalMargin;

	std::function<void(CursorState state)> mCursorChangedCallback;

	// Appearance and layout loaded from the theme.
	std::shared_ptr<Font> mFont;
	bool mUppercase;
	std::string mMarqueeText;
	float mMarqueeTextLength = 0.0f;
	float mLineSpacing;
	float mSelectorHeight;
	float mSelectorOffsetY;
	unsigned int mSelectorColor;
	unsigned int mSelectorColorEnd;
	bool mSelectorColorGradientHorizontal = true;
	unsigned int mSelectedColor;

	unsigned int mBonusColor;
	bool mHasBonusColor = false;
	unsigned int mBonusSelectedColor;
	bool mHasBonusSelectedColor = false;

	std::string mScrollSound;
	static const unsigned int COLOR_ID_COUNT = 2;
	unsigned int mColors[COLOR_ID_COUNT];

	unsigned int mGlowColor;
	unsigned int mGlowSize;
	Vector2f mGlowOffset;

	ImageComponent mSelectorImage;

	ScrollbarComponent mScrollbar;
	float mCameraOffset;

	int mHotRow;
	int mPressedRow;
	Vector2i mPressedPoint;
	int mTimeHoldingButton;

	// Handle pointer types derived from IBindable
	template <typename U = T>
	typename std::enable_if<is_textlist_bindable<U>::value, IBindable*>::type
	getBindable(const typename IList<TextListData, T>::Entry& entry)
	{
		IBindable* bindingPtr = static_cast<IBindable*>(entry.object);
		return bindingPtr;
	}

	// Handle other types
	template <typename U = T>
	typename std::enable_if<!is_textlist_bindable<U>::value, IBindable*>::type
	getBindable(const typename IList<TextListData, T>::Entry& entry)
	{
		return nullptr;
	}
};

#include "components/TextListComponentConstructor.h"
#include "components/TextListComponentRender.h"
#include "components/TextListComponentInput.h"
#include "components/TextListComponentItems.h"
#include "components/TextListComponentRange.h"
#include "components/TextListComponentCursor.h"
#include "components/TextListComponentTheme.h"
#include "components/TextListComponentMouse.h"
#include "components/TextListComponentVisibility.h"
#include "components/TextListComponentSetters.h"

#endif   // ES_APP_COMPONENTS_TEXT_LIST_COMPONENT_H
