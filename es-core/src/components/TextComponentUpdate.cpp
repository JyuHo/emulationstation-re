// How a text that is too long moves: Rust finds where it is, and asks its font for its size.
#include "components/TextComponent.h"

#include "es_rust_label.h"

void TextComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	EsLabelFont font = {};
	font.context = this;
	font.letters = [](void* text)
	{ return static_cast<TextComponent*>(text)->mFont->getAlphabetWidth(); };
	font.length = [](void* context, bool hasLines)
	{
		const auto* text = static_cast<TextComponent*>(context);
		const EsTextOptions& options = *text->mOptions;
		if (!hasLines)
			return text->mFont->sizeText(text->getShownText()).x();
		return text->mFont->sizeWrappedText(text->getShownText(), text->getSize().x(), options.lineSpacing, options.letterSpacing).y();
	};
	es_label_go_on(state(), deltaTime, &font);
}
