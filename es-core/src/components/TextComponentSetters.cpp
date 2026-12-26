#include "components/TextComponent.h"

#include "es_rust_label.h"

void TextComponent::setUppercase(bool uppercase)
{
	if (mOptions->isUppercase == uppercase)
		return;

	mOptions->isUppercase = uppercase;
	onTextChanged();
}

void TextComponent::setVerticalAlignment(Alignment align)
{
	mOptions->vertical = align == ALIGN_BOTTOM ? 1 : (align == ALIGN_CENTER ? 0 : -1);
}

void TextComponent::setLineSpacing(float spacing)
{
	if (mOptions->lineSpacing == spacing)
		return;

	mOptions->lineSpacing = spacing;
	onTextChanged();
}

void TextComponent::setLetterSpacing(float spacing)
{
	if (mOptions->letterSpacing == spacing)
		return;

	mOptions->letterSpacing = spacing;
	onTextChanged();
}
