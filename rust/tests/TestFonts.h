#pragma once

// Fonts without FreeType, for the parity tests of the components that write texts: the letters are rectangles, whose
// width depends on the letter. What is drawn goes in the current recorder, as 'f'.

#include "es_rust_fonts.h"
#include "WidgetRecorder.h"

class TestFonts
{
public:
	// Where the letters are drawn. Null: nowhere
	static WidgetRecorder*& recorder()
	{
		static WidgetRecorder* current = nullptr;
		return current;
	}

	// To close
	static EsFont* open(int size)
	{
		static const EsFonts* const fonts = es_fonts_open(&FUNCTIONS);
		static const char PATH[] = ":/letters";
		return es_font_open(fonts, { reinterpret_cast<const uint8_t*>(PATH), sizeof(PATH) - 1 }, size);
	}

private:
	static int sizeOf(void* face)
	{
		return *static_cast<int*>(face);
	}

	static bool drawLetter(void* face, uint32_t index, EsFontLetter* out) noexcept
	{
		static constexpr uint8_t PIXELS[64] = {};
		const auto height = static_cast<float>(sizeOf(face));
		*out = { 8, 8, { 1, height * 0.7f }, height * static_cast<float>(3 + index % 7) / 10.0f, PIXELS, 8, false };
		return true;
	}

	static void draw(EsVertex* letters, size_t count, const EsFontLook*, bool) noexcept
	{
		if (recorder() == nullptr)
			return;
		Drawing drawing = { 'f', {}, {} };
		for (size_t i = 0; i < count; ++i)
		{
			drawing.numbers.insert(drawing.numbers.end(), letters[i].place, letters[i].place + 4);
			drawing.colors.push_back(letters[i].color);
		}
		recorder()->drawings.push_back(std::move(drawing));
	}

	static constexpr EsFontFunctions FUNCTIONS = {
		.open = [](const uint8_t*, size_t, int32_t size) -> void*
		{ return new int(size); },
		.close = [](void* face)
		{ delete static_cast<int*>(face); },
		.index = [](void*, uint32_t letter)
		{ return letter; },
		.drawLetter = drawLetter,
		.kerning = [](void*, uint32_t, uint32_t)
		{ return 0.0f; },
		.join = nullptr,
		.fromRight = [](EsText, void*, EsAppend)
		{ return false; },
		.read = [](EsText path, void* out, EsAppend append)
		{ append(out, path.data, path.length); },
		.hasFile = [](EsText)
		{ return true; },
		.folders = [](void*, EsAppend) {},
		.picture = [](EsText, float (*)[2]) -> void*
		{ return nullptr; },
		.freePicture = [](void*) {},
		.screenWidth = []()
		{ return 1280; },
		.isBetweenPixels = []()
		{ return true; },
		.error = [](EsText) {},
		.create = [](int32_t) -> uint32_t
		{ return 1; },
		.update = [](uint32_t, const int32_t (*)[4], const uint8_t*) {},
		.destroy = [](uint32_t) {},
		.bind = [](uint32_t) {},
		.setMatrix = [](const float (*)[16]) {},
		.draw = draw,
		.drawPicture = [](void*, EsVertex (*)[4]) {},
	};
};
