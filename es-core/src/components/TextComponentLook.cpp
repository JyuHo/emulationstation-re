// The colors of a text, of its glow and of the box behind it. Rust keeps them.
#include "components/TextComponent.h"

#include "es_rust_label.h"

//  Set the color of the font/text
void TextComponent::setColor(unsigned int color)
{
	if (mOptions->color == color)
		return;

	mOptions->color = color;
	onColorChanged();
}

unsigned int TextComponent::getColor()
{
	return mOptions->color;
}

void TextComponent::setBonusTextColor(unsigned int color)
{
	if (mBonusColor == color)
		return;

	mBonusColor = color;
	mHasBonusColor = true;
	onColorChanged();
}

void TextComponent::onColorChanged()
{
	if (!mTextCache)
		return;

	const unsigned int color = es_color_fade_text(mOptions->color, getOpacity());
	if (mHasBonusColor)
		mTextCache->setColors(color, mBonusColor);
	else
		mTextCache->setColor(color);
}

void TextComponent::onOpacityChanged()
{
	onColorChanged();
}

// The box behind the text
void TextComponent::setBackgroundColor(unsigned int color)
{
	mOptions->background = color;
}

void TextComponent::setRenderBackground(bool render)
{
	mOptions->hasBackground = render;
}

void TextComponent::setGlowColor(unsigned int color)
{
	mOptions->glowColor = color;
}

void TextComponent::setGlowSize(unsigned int size)
{
	mOptions->glowSize = size;
}

void TextComponent::setGlowOffset(float x, float y)
{
	mOptions->glowOffset[0] = x;
	mOptions->glowOffset[1] = y;
}
