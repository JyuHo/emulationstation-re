#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::render(const Transform4x4f& parentTrans)
{
	mOptions->isPointed = Settings::DebugMouse() && mIsMouseOver;
	updateRows();

	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f trans;
	if (!es_widget_render(state(), rustNumbers(parentTrans), &canvas, &trans.r0().x()))
		return;

	int32_t seen[2];
	es_text_list_seen(state(), seen);

	// templates outside the range are still visited, so they receive onHide()
	const bool hasTemplates = mOptions->hasTemplates;
	const int end = hasTemplates ? (int)mEntries.size() : seen[1];
	for (int i = hasTemplates ? 0 : seen[0]; i < end; i++)
	{
		Entry& entry = mEntries.at((unsigned int)i);
		if (i < seen[0] || i >= seen[1])
		{
			hideTemplate(entry);
			continue;
		}

		if (hasTemplates && !entry.data.itemTemplate)
			createTemplate(entry, mCursor == i);

		if (entry.data.itemTemplate)
			renderTemplate(entry, i, trans);
		else
			renderRow(entry, i, trans);
	}

	es_widget_render_over(state(), rustNumbers(trans), &canvas);

	listRenderTitleOverlay(trans);   // optional A-Z overlay

	GuiComponent::renderChildren(trans);   // child components

	// The scrollbar is drawn last so it stays above the rows.
	renderScrollbar(parentTrans, seen[0]);
}

template <typename T>
void TextListComponent<T>::renderRow(Entry& entry, int row, const Transform4x4f& trans)
{
	// The text cache is built the first time the row is drawn, and reused until the row changes.
	auto& cache = entry.data.textCache;
	if (!cache)
		cache = std::unique_ptr<TextCache>(mFont->buildTextCache(mUppercase ? Utils::String::toUpper(entry.name) : entry.name, 0, 0, 0x000000FF));

	EsRowText text;
	es_text_list_text(state(), row, &cache->metrics.size.x(), entry.data.colorId, &text);
	if (text.hasExtra)
		cache->setColors(text.color, text.extra);
	else
		cache->setColor(text.color);

	const auto placeAt = [&](float x)
	{
		Transform4x4f place = trans;
		return place.translate(Vector3f(x, text.place[1], 0));
	};

	if (Settings::DebugText())
	{
		Renderer::setMatrix(placeAt(text.place[0]));
		auto sz = mFont->sizeText(mUppercase ? Utils::String::toUpper(entry.name) : entry.name);
		Renderer::drawRect(0.0f, 0.0f, sz.x(), sz.y(), 0xFF000033, 0xFF000033);
	}

	renderSelector(row, trans);

	mFont->renderTextCacheEx(cache.get(), placeAt(text.place[0]), mGlowSize, mGlowColor, mGlowOffset, getOpacity());
	if (text.isRepeated)
		mFont->renderTextCacheEx(cache.get(), placeAt(text.again), mGlowSize, mGlowColor, mGlowOffset, getOpacity());
}

template <typename T>
void TextListComponent<T>::renderSelector(int row, const Transform4x4f& trans)
{
	if (mCursor == row && mSelectorImage.hasImage())
	{
		mSelectorImage.setPosition(0.f, es_text_list_top(state(), row) + mOptions->selectorTop, 0.f);
		mSelectorImage.render(trans);
		return;
	}

	const EsWidgetCanvas canvas = rustCanvas(this);
	es_text_list_draw_bar(state(), row, rustNumbers(trans), &canvas);
}

template <typename T>
void TextListComponent<T>::renderScrollbar(const Transform4x4f& parentTrans, int first)
{
	if (!mScrollbar.isEnabled())
		return;

	const float rowHeight = es_text_list_row_height(state());
	mScrollbar.setContainerBounds(GuiComponent::getPosition(), GuiComponent::getSize());
	mScrollbar.setRange(0, rowHeight * mEntries.size(), mSize.y());
	mScrollbar.setScrollPosition(first * rowHeight);
	mScrollbar.render(parentTrans);
}
