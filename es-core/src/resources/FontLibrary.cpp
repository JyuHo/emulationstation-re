#include "resources/FontLibrary.h"

#include "utils/RustText.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#ifdef HAVE_HARFBUZZ
#include <hb-ft.h>
#include <hb.h>
#endif

namespace
{
	FT_Library library()
	{
		static FT_Library opened = []
		{
			FT_Library created = nullptr;
			return FT_Init_FreeType(&created) == 0 ? created : nullptr;
		}();
		return opened;
	}

	FT_Face toFace(void* face)
	{
		return static_cast<FT_Face>(face);
	}

	void* open(const uint8_t* file, size_t length, int32_t size) noexcept
	{
		FT_Face face = nullptr;
		if (library() == nullptr || length == 0 || FT_New_Memory_Face(library(), file, static_cast<FT_Long>(length), 0, &face) != 0)
			return nullptr;

		FT_Set_Pixel_Sizes(face, 0, size);
		return face;
	}

	void close(void* face) noexcept
	{
		FT_Done_Face(toFace(face));
	}

	uint32_t index(void* face, uint32_t letter) noexcept
	{
		return FT_Get_Char_Index(toFace(face), letter);
	}

	bool drawLetter(void* face, uint32_t index, EsFontLetter* out) noexcept
	{
		if (FT_Load_Glyph(toFace(face), index, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)   // NOLINT(bugprone-signed-bitwise)
			return false;

		const auto pixels = [](FT_Pos value)
		{ return static_cast<float>(value) / 64.0f; };
		const FT_GlyphSlot slot = toFace(face)->glyph;
		const FT_Bitmap& bitmap = slot->bitmap;
		const FT_Glyph_Metrics& metrics = slot->metrics;
		*out = { static_cast<int32_t>(bitmap.width), static_cast<int32_t>(bitmap.rows), { pixels(metrics.horiBearingX), pixels(metrics.horiBearingY) }, pixels(metrics.horiAdvance), bitmap.buffer, bitmap.pitch, bitmap.pixel_mode == FT_PIXEL_MODE_MONO };
		return true;
	}

	float kerning(void* face, uint32_t before, uint32_t index) noexcept
	{
		FT_Vector move;
		return FT_Get_Kerning(toFace(face), before, index, FT_KERNING_DEFAULT, &move) == 0 ? static_cast<float>(move.x) / 64.0f : 0.0f;
	}

#ifdef HAVE_HARFBUZZ
	void join(void* open, EsText line, void* out, EsAddJoined add) noexcept
	{
		const FT_Face face = toFace(open);
		hb_font_t* font = hb_ft_font_create_referenced(face);
		hb_buffer_t* buffer = hb_buffer_create();
		const auto length = static_cast<int>(line.length);
		hb_buffer_add_utf8(buffer, reinterpret_cast<const char*>(line.data), length, 0, length);
		hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);
		hb_buffer_guess_segment_properties(buffer);
		hb_shape(font, buffer, nullptr, 0);

		// In pixels
		const float units = face->units_per_EM > 0 ? static_cast<float>(face->units_per_EM) : 1.0f;
		const auto x = [&](hb_position_t value)
		{ return static_cast<float>(value) * static_cast<float>(face->size->metrics.x_ppem) / units; };
		const auto y = [&](hb_position_t value)
		{ return static_cast<float>(value) * static_cast<float>(face->size->metrics.y_ppem) / units; };

		unsigned int count = 0;
		const hb_glyph_info_t* letters = hb_buffer_get_glyph_infos(buffer, &count);
		const hb_glyph_position_t* places = hb_buffer_get_glyph_positions(buffer, &count);
		for (unsigned int i = 0; i < count; ++i)
		{
			const EsJoinedLetter letter = { letters[i].codepoint, x(places[i].x_advance), { x(places[i].x_offset), y(places[i].y_offset) } };
			add(out, &letter);
		}

		hb_buffer_destroy(buffer);
		hb_font_destroy(font);
	}
#endif
}   // namespace

void FontLibrary::addTo(EsFontFunctions& functions)
{
	functions.open = open;
	functions.close = close;
	functions.index = index;
	functions.drawLetter = drawLetter;
	functions.kerning = kerning;
#ifdef HAVE_HARFBUZZ
	functions.join = join;
#endif
}
