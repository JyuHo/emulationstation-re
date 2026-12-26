#include "resources/Font.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "renderers/Renderer.h"
#include "renderers/VertexRust.h"
#include "resources/FontInternal.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"

#include <map>

TextCache* Font::buildTextCache(const std::string& _text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)
{
#ifdef HAVE_HARFBUZZ
	if (needsShaping(_text))
		return buildShapedTextCache(_text, offset, color, xLen, alignment, lineSpacing, letterSpacing);
#endif

	const std::string text = EsLocale::isRTL() ? processRTLText(_text) : _text;

	// What the Rust code asks, and the letters that it gives back (es-utils/src/text_drawing.rs)
	struct Drawing
	{
		Font* font;
		float letterSpacing;
		unsigned int pictureColor;

		FT_Face lastFace;
		FT_UInt lastIndex;
		FontTexture* texture;   // of the last letter
		std::map<FontTexture*, std::vector<Renderer::Vertex>> letters;

		std::shared_ptr<TextureResource> picture;
		std::vector<TextImageSubstitute> pictures;
	};

	Drawing drawing = { this, letterSpacing, Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu)), nullptr, 0, nullptr, {}, nullptr, {} };

	auto askGlyph = [](void* canvas, uint32_t letter, bool follows, EsGlyph* shape, float* kerning)
	{
		auto* drawing = static_cast<Drawing*>(canvas);
		const Glyph* glyph = drawing->font->getGlyph(letter);
		if (glyph == nullptr)
			return false;

		*shape = glyph->shape;
		*kerning = 0.0f;
		drawing->texture = glyph->texture;

		FT_Face face = drawing->font->getFaceForChar(letter);
		const FT_UInt index = face != nullptr ? FT_Get_Char_Index(face, letter) : 0;
		FT_Vector delta;
		if (follows && face != nullptr && drawing->lastFace == face && drawing->lastIndex != 0 && index != 0 &&
		    FT_Get_Kerning(face, drawing->lastIndex, index, FT_KERNING_DEFAULT, &delta) == 0)
			*kerning = delta.x / 64.0f;

		drawing->lastFace = face;
		drawing->lastIndex = index;
		return true;
	};

	using Size = float[2];
	auto askPicture = [](void* canvas, uint32_t letter, Size* size)
	{
		auto it = substituableChars.find(letter);
		if (it == substituableChars.cend() || !ResourceManager::getInstance()->fileExists(it->second))
			return false;

		auto* drawing = static_cast<Drawing*>(canvas);
		drawing->picture = TextureResource::get(it->second, true, true, true, false, true);
		if (drawing->picture == nullptr)
			return false;

		const auto pictureSize = drawing->picture->getPhysicalSize();
		(*size)[0] = pictureSize.x();
		(*size)[1] = pictureSize.y();
		return true;
	};

	auto lineWidth = [](void* canvas, EsText line)
	{
		const auto* drawing = static_cast<Drawing*>(canvas);
		return drawing->font->sizeText(Utils::RustText::text(line), 1.5f, drawing->letterSpacing).x();
	};

	auto addLetter = [](void* canvas, const EsVertex(*corners)[6])
	{
		auto* drawing = static_cast<Drawing*>(canvas);
		auto& vertices = drawing->letters[drawing->texture];
		vertices.insert(vertices.end(), Renderer::fromRust(*corners), Renderer::fromRust(*corners) + 6);
	};

	auto addPicture = [](void* canvas, EsRect area)
	{
		auto* drawing = static_cast<Drawing*>(canvas);
		const auto left = static_cast<float>(area.x);
		const auto top = static_cast<float>(area.y);
		const float right = left + static_cast<float>(area.width);
		const float bottom = top + static_cast<float>(area.height);
		const unsigned int color = drawing->pictureColor;
		drawing->pictures.push_back({ { { { left, bottom }, { 0.0f, 0.0f }, color }, { { left, top }, { 0.0f, 1.0f }, color }, { { right, bottom }, { 1.0f, 0.0f }, color }, { { right, top }, { 1.0f, 1.0f }, color } }, drawing->picture });
	};

	const EsTextStyle style = { { offset.x(), offset.y() }, xLen, getTopOfLetters(), Renderer::getScreenWidth() * 0.01f, Renderer::convertColor(color), static_cast<uint8_t>(alignment) };
	const EsFont font = layoutFont(lineSpacing, letterSpacing);
	const EsCanvas canvas = { &drawing, askGlyph, askPicture, lineWidth, addLetter, addPicture };
	es_text_draw(Utils::RustText::view(text), &style, &font, &canvas);

	TextCache* cache = new TextCache();
	cache->metrics = { sizeText(text, lineSpacing, letterSpacing) };
	cache->imageSubstitutes = drawing.pictures;
	cache->setLetters(drawing.letters);

	clearFaceCache();

	return cache;
}
