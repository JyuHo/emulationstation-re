#include "MultiLineMenuEntry.h"
#include "Window.h"
#include "components/TextComponent.h"
#include "components/ComponentGrid.h"
#include "es_rust_multi_line_entry.h"
#include "math/Vector2i.h"
#include "math/Vector2f.h"
#include "ThemeData.h"
#include "utils/HtmlColor.h"
#include "utils/RustText.h"
#include "LocaleES.h"

#define SUBSTRING_OPACITY 192

namespace
{
	void applyLayout(ComponentGrid& grid, const EsMultiLineLayout& layout)
	{
		if (layout.isPercent)
		{
			grid.setRowHeightPerc(0, layout.heights[0]);
			grid.setRowHeightPerc(1, layout.heights[1]);
		}
		else
		{
			grid.setRowHeight(0, layout.heights[0]);
			grid.setRowHeight(1, layout.heights[1]);
		}

		grid.setSize(Vector2f(layout.size[0], layout.size[1]));
	}
}   // namespace

// Two-row menu entry: the label on top and a dimmed description underneath.
// In multi-line mode the row heights are recomputed from the wrapped text
// height whenever the available width changes.
MultiLineMenuEntry::MultiLineMenuEntry(Window* window, const std::string& text, const std::string& substring, bool multiLine)
    : ComponentGrid(window, Vector2i(1, 2)), mState(es_multi_line_new(multiLine, !substring.empty()))
{
	auto theme = ThemeData::getMenuTheme();

	mText = std::make_shared<TextComponent>(mWindow, text.c_str(), theme->Text.font, theme->Text.color);
	mText->setMultiLine(TextComponent::MultiLineType::SINGLELINE);
	mText->setVerticalAlignment(ALIGN_TOP);

	if (EsLocale::isRTL())
		mText->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	mSubstring = std::make_shared<TextComponent>(mWindow, substring.c_str(), theme->TextSmall.font, Utils::HtmlColor::applyColorOpacity(theme->Text.color, SUBSTRING_OPACITY));
	mSubstring->setVerticalAlignment(ALIGN_TOP);

	if (EsLocale::isRTL())
		mSubstring->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	if (!multiLine)
		mSubstring->setMultiLine(TextComponent::MultiLineType::SINGLELINE);

	setEntry(mText, Vector2i(0, 0), true, true);
	setEntry(mSubstring, Vector2i(0, 1), false, true);

	EsMultiLineLayout layout = {};
	es_multi_line_layout(mState, 0.0f, mText->getSize().y(), mSubstring->getSize().y(), &layout);
	applyLayout(*this, layout);
}

MultiLineMenuEntry::~MultiLineMenuEntry()
{
	es_multi_line_free(mState);
}

void MultiLineMenuEntry::setColor(unsigned int color)
{
	mText->setColor(color);
	mSubstring->setColor(Utils::HtmlColor::applyColorOpacity(color, SUBSTRING_OPACITY));
}

std::string MultiLineMenuEntry::getDescription()
{
	return mSubstring->getText();
}

void MultiLineMenuEntry::setDescription(const std::string& description)
{
	es_multi_line_set_description(mState, Utils::RustText::view(description));
	mSubstring->setText(description);
	onSizeChanged();
}

void MultiLineMenuEntry::onSizeChanged()
{
	ComponentGrid::onSizeChanged();

	// setSize() re-enters onSizeChanged(); the guard keeps the row ratio
	// computation from recursing while the entry is being measured.
	if (es_multi_line_begin_size_change(mState, mSubstring != nullptr, mSize.x()))
	{
		mText->setSize(mSize.x(), 0);
		mSubstring->setSize(mSize.x(), 0);

		EsMultiLineLayout layout = {};
		es_multi_line_layout(mState, mSize.x(), mText->getSize().y(), mSubstring->getSize().y(), &layout);
		applyLayout(*this, layout);

		es_multi_line_end_size_change(mState);
	}
}

void MultiLineMenuEntry::onFocusGained()
{
	ComponentGrid::onFocusGained();

	EsMultiLineScroll scroll = ES_MULTI_LINE_SCROLL_NONE;
	if (es_multi_line_focus(mState, mSubstring != nullptr, true, &scroll))
		mSubstring->setAutoScroll(scroll == ES_MULTI_LINE_SCROLL_HORIZONTAL ? TextComponent::AutoScrollType::HORIZONTAL : TextComponent::AutoScrollType::NONE);
}

void MultiLineMenuEntry::onFocusLost()
{
	ComponentGrid::onFocusLost();

	EsMultiLineScroll scroll = ES_MULTI_LINE_SCROLL_NONE;
	if (es_multi_line_focus(mState, mSubstring != nullptr, false, &scroll))
		mSubstring->setAutoScroll(scroll == ES_MULTI_LINE_SCROLL_HORIZONTAL ? TextComponent::AutoScrollType::HORIZONTAL : TextComponent::AutoScrollType::NONE);
}
