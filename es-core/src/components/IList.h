#pragma once
#ifndef ES_CORE_COMPONENTS_ILIST_H
#define ES_CORE_COMPONENTS_ILIST_H

#include "components/ImageComponent.h"
#include "components/RustComponent.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "resources/Font.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Settings.h"
#include "es_rust_list.h"
#include <vector>
#include "Log.h"

enum CursorState
{
	CURSOR_STOPPED,
	CURSOR_SCROLLING
};

class ILongMouseClickEvent
{
  public:
	virtual void onLongMouseClick(GuiComponent* component) = 0;
};

template <typename EntryData, typename UserData>
class IList : public RustComponent
{
  public:
	// Base list component: owns the entries, the cursor and the scroll tiers.
	// Scrolling and title-overlay drawing are implemented in the .inl files
	// included at the bottom so the class declaration stays readable.
	struct Entry
	{
		std::string name;
		UserData object;
		EntryData data;
	};

  protected:
	int mCursor;

	EsListScroll mScroll;

	unsigned int mTitleOverlayColor;
	ImageComponent mGradient;
	std::shared_ptr<Font> mTitleOverlayFont;

	const EsListStyle mStyle;
	const EsListEnds mEnds;

	std::vector<Entry> mEntries;

  public:
	IList(Window* window, EsListStyle style = ES_LIST_QUICK, EsListEnds ends = ES_LIST_PAUSE)
	    : RustComponent(window),
	      mGradient(window), mStyle(style), mEnds(ends)
	{
		mCursor = 0;
		mScroll = {};

		mTitleOverlayColor = 0xFFFFFF00;
		mGradient.setResize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
		mGradient.setImage(ThemeData::getMenuTheme()->Background.fadePath);   // ":/scroll_gradient.png"

		mTitleOverlayFont = Font::get(FONT_SIZE_LARGE);
	}

	bool isScrolling() const
	{
		if (Settings::ScrollLoadMedias())
			return false;

		return (mScroll.velocity != 0 && mScroll.tier > 0);
	}

	int getScrollingVelocity()
	{
		if (Settings::ScrollLoadMedias())
			return 0;

		return mScroll.velocity;
	}

	void stopScrolling()
	{
		listInput(0);
		onCursorChanged(CURSOR_STOPPED);
	}

	void onHide() override
	{
		GuiComponent::onHide();

		if (mScroll.velocity != 0 && mScroll.tier > 0)
			stopScrolling();
	}

	virtual void setCursorIndex(int index, bool force = false)
	{
		if (mCursor == index && !force)
			return;

		if (index >= 0 && index < (int)mEntries.size())
		{
			mCursor = onBeforeScroll(index, 1);

			listInput(0);
			onCursorChanged(CURSOR_STOPPED);
		}
	}

	virtual int getCursorIndex()
	{
		return mCursor;
	}

	virtual void clear()
	{
		mEntries.clear();
		mCursor = 0;
		listInput(0);
		onCursorChanged(CURSOR_STOPPED);
	}

	inline const std::string& getSelectedName()
	{
		assert(size() > 0);
		return mEntries.at(mCursor).name;
	}

	inline const UserData& getSelected() const
	{
		assert(size() > 0);
		return mEntries.at(mCursor).object;
	}

	void setCursor(typename std::vector<Entry>::const_iterator& it)
	{
		assert(it != mEntries.cend());
		mCursor = it - mEntries.cbegin();
		onCursorChanged(CURSOR_STOPPED);
	}

	// returns true if successful (select is in our list), false if not
	bool setCursor(const UserData& obj)
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
		{
			if ((*it).object == obj)
			{
				mCursor = (int)(it - mEntries.cbegin());
				onCursorChanged(CURSOR_STOPPED);
				return true;
			}
		}

		return false;
	}

	typename std::vector<Entry>::iterator findEntry(const UserData& obj)
	{
		for (auto it = mEntries.begin(); it != mEntries.end(); it++)
			if ((*it).object == obj)
				return it;

		return mEntries.end();
	}

	typename std::vector<Entry>::iterator end()
	{
		return mEntries.end();
	}

	// entry management
	void add(const Entry& e)
	{
		mEntries.push_back(e);
	}

	bool remove(const UserData& obj)
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
		{
			if ((*it).object == obj)
			{
				remove(it);
				return true;
			}
		}

		return false;
	}

	inline int size() const
	{
		return (int)mEntries.size();
	}

	virtual std::vector<UserData> getObjects()
	{
		std::vector<UserData> objects;
		objects.reserve(mEntries.size());
		for (auto it = mEntries.begin(); it != mEntries.end(); it++)
			objects.push_back((*it).object);

		return objects;
	}

	void moveSelectionBy(int count)
	{
		listInput(count);
	}

  protected:
	bool listInput(int velocity);
	void listUpdate(int deltaTime);
	void listRenderTitleOverlay(const Transform4x4f& trans);
	void scroll(int amt);

	void remove(typename std::vector<Entry>::const_iterator& it)
	{
		int index = it - mEntries.cbegin();

		mEntries.erase(it);

		if (mEntries.size() > 0 && (index <= mCursor || mCursor >= (int)mEntries.size()))
		{
			if (index < mCursor || mCursor >= (int)mEntries.size())
				mCursor--;

			onCursorChanged(CURSOR_STOPPED);
		}
	}

	virtual void onCursorChanged(const CursorState& /*state*/) {}
	virtual void onScroll(int /*amt*/) {}

	virtual int onBeforeScroll(int cursor, int direction)
	{
		return cursor;
	}
};

#include "components/IListNavigation.inl"
#include "components/IListRender.inl"

#endif   // ES_CORE_COMPONENTS_ILIST_H
