#include "resources/Font.h"

#include "math/Misc.h"
#include "renderers/Renderer.h"
#include "resources/FontHost.h"

std::shared_ptr<Font> Font::getFromTheme(const ThemeData::ThemeElement* elem, unsigned int properties, const std::shared_ptr<Font>& orig, bool menu)
{
	using namespace ThemeFlags;
	if (!(properties & FONT_PATH) && !(properties & FONT_SIZE))
		return orig;

	std::shared_ptr<Font> font;
	int size = (orig ? orig->mSize : FONT_SIZE_MEDIUM);
	std::string path = (orig ? orig->mPath : getDefaultPath());

	float sh = (float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth());
	if (properties & FONT_SIZE && elem->has("fontSize"))
	{
		if ((int)(sh * elem->get<float>("fontSize")) > 0)
			size = (int)(sh * elem->get<float>("fontSize"));
	}

	if (properties & FONT_PATH && elem->has("fontPath"))
	{
		std::string tmppath = elem->get<std::string>("fontPath");
		if (!tmppath.empty())
			path = tmppath;
	}

	return get(size, path, menu);
}

void Font::OnThemeChanged()
{
	es_fonts_find_pictures(FontHost::fonts());
}
