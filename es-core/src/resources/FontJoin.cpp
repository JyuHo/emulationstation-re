#include "resources/FontLibrary.h"

#ifdef HAVE_HARFBUZZ
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>
#include <hb.h>

namespace
{
	void join(void* open, EsText line, void* out, EsAddJoined add) noexcept
	{
		const FT_Face face = static_cast<FT_Face>(open);
		hb_font_t* font = hb_ft_font_create_referenced(face);
		hb_buffer_t* buffer = hb_buffer_create();
		const auto length = static_cast<int>(line.length);
		hb_buffer_add_utf8(buffer, reinterpret_cast<const char*>(line.data), length, 0, length);
		hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);
		hb_buffer_guess_segment_properties(buffer);
		hb_shape(font, buffer, nullptr, 0);

		// HarfBuzz already gives them at the size of the face, in 64ths of a pixel
		const auto pixels = [](hb_position_t value)
		{ return static_cast<float>(value) / 64.0f; };

		unsigned int count = 0;
		const hb_glyph_info_t* letters = hb_buffer_get_glyph_infos(buffer, &count);
		const hb_glyph_position_t* places = hb_buffer_get_glyph_positions(buffer, &count);
		for (unsigned int i = 0; i < count; ++i)
		{
			const EsJoinedLetter letter = { letters[i].codepoint, pixels(places[i].x_advance), { pixels(places[i].x_offset), pixels(places[i].y_offset) } };
			add(out, &letter);
		}

		hb_buffer_destroy(buffer);
		hb_font_destroy(font);
	}
}   // namespace
#endif

void FontLibrary::addJoin(EsFontFunctions& functions)
{
#ifdef HAVE_HARFBUZZ
	functions.join = join;
#endif
}
