#include "es_rust_theme.h"
#include "utils/HtmlColor.h"
#include "utils/RustText.h"
#include "Log.h"

namespace Utils
{
	namespace HtmlColor
	{
		// Validation only: keeps parse() from logging for theme properties that are allowed to be empty or
		// use another color syntax.
		bool isHtmlColor(const std::string& str)
		{
			return es_color_is_valid(RustText::view(str));
		}

		// Accepts "transparent", a CSS name, "#RRGGBB"/"#RRGGBBAA" and the same hex forms without the
		// leading '#'. The result is in 0xRRGGBBAA order.
		unsigned int parse(const std::string& str)
		{
			uint32_t color = 0;
			if (!es_color_parse(RustText::view(str), &color))
				LOG(LogWarning) << "Invalid color (bad length, \"" << str << "\" - must be 6 or 8)";

			return color;
		}

		unsigned int applyColorOpacity(unsigned int color, unsigned char opacity)
		{
			// Multiplies the existing alpha by opacity/255 and leaves the RGB
			// channels untouched; used to fade themed colors with their parent.
			unsigned char red = (color >> 24) & 0xFF;
			unsigned char green = (color >> 16) & 0xFF;
			unsigned char blue = (color >> 8) & 0xFF;
			unsigned char alpha = color & 0xFF;

			return (red << 24) | (green << 16) | (blue << 8) | ((alpha * opacity) / 255);
		}

	}   // namespace HtmlColor
}   // namespace Utils
