#include "components/TextComponent.h"

#include "es_rust_label.h"

void TextComponent::setAutoScroll(bool scroll)
{
	setAutoScroll(scroll ? AutoScrollType::HORIZONTAL : AutoScrollType::NONE);
}

void TextComponent::setAutoScroll(AutoScrollType value)
{
	if (getAutoScroll() == value)
		return;

	mOptions->scroll = static_cast<EsTextScroll>(value);
	es_label_wait(state(), !mText.empty());
	onSizeChanged();
}

void TextComponent::onShow()
{
	GuiComponent::onShow();
	es_label_restart(state(), !mText.empty());
}

void TextComponent::setMultiLine(MultiLineType value)
{
	if (getMultiLine() == value)
		return;

	mOptions->lines = static_cast<uint8_t>(value);
	onTextChanged();
}
