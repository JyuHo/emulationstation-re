#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::render(const Transform4x4f& parentTrans)
{
	// Early exits keep the per-frame cost low for empty or off-screen lists.
	Transform4x4f trans = parentTrans * getTransform();   // component transform

	std::shared_ptr<Font>& font = mFont;   // font used by every row

	if (size() == 0)   // nothing to draw
		return;

	auto rect = Renderer::getScreenRect(trans, mSize);   // clip rectangle
	if (!Renderer::isVisibleOnScreen(rect))              // off-screen list
		return;

	if (Settings::DebugMouse() && mIsMouseOver)   // debug hover box
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033, 0xFF000033);   // hover bounds
	}

	float opacity = getOpacity() / 255.0;   // inherited fade

	float entrySize = getRowHeight();                                               // uniform row height
	int startEntry = mCameraOffset / entrySize;                                     // first visible row
	int screenCount = mLineCount > 0 ? mLineCount : (int)(mSize.y() / entrySize);   // visible rows
	int lastEntry = Math::min((int)mEntries.size(), startEntry + screenCount + 1);

	int listCutoff = startEntry + screenCount;   // rows before the cutoff
	if (listCutoff > size())
		listCutoff = size();

	int loopStart = startEntry;   // template preload range
	int loopEnd = lastEntry;      // template preload range

	if (!mItemTemplate.type.empty())
	{
		startEntry = Math::max(0, startEntry - 2);
		lastEntry = Math::min((int)mEntries.size(), lastEntry + 2);

		loopStart = 0;
		loopEnd = mEntries.size();
	}

	// Only the visible slice of rows is clipped and drawn; item templates get a
	// small preload margin so their animations start before they appear.
	Renderer::pushClipRect(rect);   // keep rows inside the list

	float y = startEntry * entrySize - mCameraOffset;   // first row position

	for (int i = loopStart; i < loopEnd; i++)   // mEntries.size()
	{
		typename IList<TextListData, T>::Entry& entry = mEntries.at((unsigned int)i);   // current row

		if (i < startEntry || i >= lastEntry)   // outside the preload margin
		{
			if (entry.data.itemTemplate)   // recycle off-screen template
			{
				if (entry.data.itemTemplate->isShowing())
					entry.data.itemTemplate->onHide();

				if (entry.data.itemTemplate->isVisible())
					entry.data.itemTemplate->setVisible(false);
			}

			continue;
		}

		// A row without a template creates one lazily from the theme's
		// itemTemplate and binds it to the row object.
		if (!entry.data.itemTemplate && !mItemTemplate.type.empty())
		{
			auto bindable = getBindable(entry);   // row data for template
			if (bindable != nullptr)
			{
				CarouselItemTemplate* templ = new CarouselItemTemplate(entry.name, mWindow);
				templ->setScaleOrigin(0.0f);            // rows are laid out from their top-left
				templ->setSize(mSize.x(), entrySize);   // fill the row
				templ->isShowing() = isShowing();
				templ->setAmbientOpacity(getOpacity());         // inherit list fade
				templ->loadTemplatedChildren(&mItemTemplate);   // build theme children
				templ->updateBindings(bindable);                // bind row data

				entry.data.itemTemplate = std::shared_ptr<GuiComponent>(templ);

				if (mCursor == i && (entry.data.itemTemplate->selectStoryboard("activate") || entry.data.itemTemplate->selectStoryboard()))
				{
					entry.data.itemTemplate->startStoryboard();   // selected animation
					entry.data.itemTemplate->update(0);
				}
			}
		}

		if (entry.data.itemTemplate)
		{
			if (!entry.data.itemTemplate->isVisible())
				entry.data.itemTemplate->setVisible(true);

			if (isShowing() && !entry.data.itemTemplate->isShowing())
				entry.data.itemTemplate->onShow();   // template became visible

			entry.data.itemTemplate->setPosition(0.0f, y);   // place the row
			entry.data.itemTemplate->render(trans);          // draw template row
		}
		else
		{
			// Plain text rows build a text cache the first time they are drawn;
			// the cache is then reused until the row changes.
			unsigned int color;
			if (mCursor == i && mSelectedColor)
				color = mSelectedColor;
			else
				color = mColors[entry.data.colorId];   // row color from the theme

			if (!entry.data.textCache)
				entry.data.textCache = std::unique_ptr<TextCache>(font->buildTextCache(mUppercase ? Utils::String::toUpper(entry.name) : entry.name, 0, 0, 0x000000FF));   // build once

			if (mCursor == i && mHasBonusSelectedColor)
				entry.data.textCache->setColors(color, mBonusSelectedColor);
			else if (mHasBonusColor)
				entry.data.textCache->setColors(color, mBonusColor);
			else
				entry.data.textCache->setColor(color);

			Vector3f offset(0, y, 0);   // text position

			if (mLineCount > 0)                                                                 // Vertical center
				offset[1] += (int)((entrySize - entry.data.textCache->metrics.size.y()) / 2);   // center vertically

			// Horizontal alignment is applied to the cached text metrics.
			switch (mAlignment)
			{
			case ALIGN_LEFT:
				offset[0] = mHorizontalMargin;   // align left
				break;
			case ALIGN_CENTER:
				offset[0] = (int)((mSize.x() - entry.data.textCache->metrics.size.x()) / 2);   // center
				if (offset[0] < mHorizontalMargin)
					offset[0] = mHorizontalMargin;
				break;
			case ALIGN_RIGHT:
				offset[0] = (mSize.x() - entry.data.textCache->metrics.size.x());   // align right
				offset[0] -= mHorizontalMargin;
				if (offset[0] < mHorizontalMargin)
					offset[0] = mHorizontalMargin;
				break;
			}

			// render text
			Transform4x4f drawTrans = trans;   // text draw transform

			// currently selected item text might be scrolling
			if ((mCursor == i) && (mMarqueeOffset > 0))
				drawTrans.translate(offset - Vector3f((float)mMarqueeOffset, 0, 0));   // scrolling text
			else
				drawTrans.translate(offset);   // static text

			if (Settings::DebugText())
			{
				Renderer::setMatrix(drawTrans);
				auto sz = mFont->sizeText(mUppercase ? Utils::String::toUpper(entry.name) : entry.name);
				Renderer::drawRect(0.0f, 0.0f, sz.x(), sz.y(), 0xFF000033, 0xFF000033);
			}

			// The selected row is drawn either with the theme image or with a
			// gradient rectangle.
			if (mCursor == i)
			{
				if (mSelectorImage.hasImage())
				{
					// mSelectorImage.setPosition(0.f, y, 0.f);
					mSelectorImage.setPosition(0.f, y + mSelectorOffsetY, 0.f);
					mSelectorImage.render(trans);   // selector image
				}
				else
				{
					Renderer::setMatrix(trans);
					Renderer::drawRect(0.0f, y + mSelectorOffsetY, mSize.x(), mSelectorHeight,   // selector gradient
					    (mSelectorColor & 0xFFFFFF00) | (unsigned char)((mSelectorColor & 0xFF) * opacity),
					    (mSelectorColorEnd & 0xFFFFFF00) | (unsigned char)((mSelectorColorEnd & 0xFF) * opacity),
					    mSelectorColorGradientHorizontal);
				}
			}
			// The hovered row only gets a faint version of the selector.
			else if (i == mHotRow)
			{
				Renderer::setMatrix(trans);

				float hotOpacity = 0.1f;
				Renderer::drawRect(0.0f, y + mSelectorOffsetY, mSize.x(), entrySize,
				    (mSelectorColor & 0xFFFFFF00) | (unsigned char)((mSelectorColor & 0xFF) * opacity * hotOpacity),
				    (mSelectorColorEnd & 0xFFFFFF00) | (unsigned char)((mSelectorColorEnd & 0xFF) * opacity * hotOpacity),
				    mSelectorColorGradientHorizontal);
			}

			font->renderTextCacheEx(entry.data.textCache.get(), drawTrans, mGlowSize, mGlowColor, mGlowOffset, getOpacity());   // draw text

			// Render the selected text a second time when the marquee has
			// scrolled far enough for it to repeat.
			// render currently selected item text again if
			// marquee is scrolled far enough for it to repeat
			if (mCursor == i && mMarqueeOffset2 < 0)
			{
				drawTrans = trans;
				drawTrans.translate(offset - Vector3f((float)mMarqueeOffset2, 0, 0));

				font->renderTextCacheEx(entry.data.textCache.get(), drawTrans, mGlowSize, mGlowColor, mGlowOffset, getOpacity());
			}
		}

		y += entrySize;   // next row
		if (mItemTemplate.type.empty() && y > mSize.y())
			break;
	}

	Renderer::popClipRect();

	listRenderTitleOverlay(trans);   // optional A-Z overlay

	GuiComponent::renderChildren(trans);   // child components

	// The scrollbar is drawn last so it stays above the rows.
	if (mScrollbar.isEnabled())
	{
		mScrollbar.setContainerBounds(GuiComponent::getPosition(), GuiComponent::getSize());
		mScrollbar.setRange(0, entrySize * mEntries.size(), mSize.y());
		mScrollbar.setScrollPosition(startEntry * entrySize);
		mScrollbar.render(parentTrans);
	}
}
