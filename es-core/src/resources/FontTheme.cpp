#include "resources/Font.h"   // theme font

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"   // theme font

#ifdef HAVE_FRIBIDI   // theme font
#include <fribidi.h>
#endif   // theme font

#ifdef HAVE_HARFBUZZ   // theme font
#include <hb.h>
#include <hb-ft.h>
#endif   // theme font

#include "resources/FontInternal.h"   // theme font

std::shared_ptr<Font> Font::getFromTheme(const ThemeData::ThemeElement* elem, unsigned int properties, const std::shared_ptr<Font>& orig, bool menu)   // theme font
{
	using namespace ThemeFlags;
	if (!(properties & FONT_PATH) && !(properties & FONT_SIZE))   // theme font
		return orig;                                              // theme font

	std::shared_ptr<Font> font;                                   // theme font
	int size = (orig ? orig->mSize : FONT_SIZE_MEDIUM);           // theme font
	std::string path = (orig ? orig->mPath : getDefaultPath());   // theme font

	float sh = (float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth());
	if (properties & FONT_SIZE && elem->has("fontSize"))   // theme font
	{
		if ((int)(sh * elem->get<float>("fontSize")) > 0)      // theme font
			size = (int)(sh * elem->get<float>("fontSize"));   // theme font
	}

	if (properties & FONT_PATH && elem->has("fontPath"))   // theme font
	{
		std::string tmppath = elem->get<std::string>("fontPath");   // theme font
		if (!tmppath.empty())
			path = tmppath;
	}

	return get(size, path, menu);
}

void Font::OnThemeChanged()
{
	static std::map<unsigned int, std::string> defaultMap = {
		{ 0xF300, ":/flags/au.png" },
		{ 0xF301, ":/flags/br.png" },
		{ 0xF302, ":/flags/ca.png" },
		{ 0xF303, ":/flags/cn.png" },
		{ 0xF304, ":/flags/de.png" },
		{ 0xF305, ":/flags/es.png" },
		{ 0xF306, ":/flags/eu.png" },
		{ 0xF307, ":/flags/fr.png" },
		{ 0xF308, ":/flags/gr.png" },
		{ 0xF309, ":/flags/in.png" },
		{ 0xF30A, ":/flags/it.png" },
		{ 0xF30B, ":/flags/jp.png" },
		{ 0xF30C, ":/flags/kr.png" },
		{ 0xF30D, ":/flags/nl.png" },
		{ 0xF30E, ":/flags/no.png" },
		{ 0xF30F, ":/flags/pt.png" },
		{ 0xF310, ":/flags/ru.png" },
		{ 0xF311, ":/flags/sw.png" },
		{ 0xF312, ":/flags/uk.png" },
		{ 0xF313, ":/flags/us.png" },
		{ 0xF314, ":/flags/wr.png" }
	};

	substituableChars = defaultMap;

	auto paths = ResourceManager::getInstance()->getResourcePaths();
	std::reverse(paths.begin(), paths.end());

	for (const auto& testPath : paths)
	{
		auto fontoverrides = Utils::FileSystem::combine(testPath, "fontoverrides");
		for (const auto& file : Utils::FileSystem::getDirectoryFiles(fontoverrides))
		{
			if (file.directory || file.hidden)
				continue;

			if (Utils::String::toLower(Utils::FileSystem::getExtension(file.path)) != ".png")
				continue;

			auto stem = Utils::FileSystem::getStem(file.path);

			auto val = Utils::String::fromHexString(stem);
			if (val >= 0xF000)
			{
				substituableChars.erase(val);
				substituableChars.insert(std::pair<unsigned int, std::string>(val, file.path));
			}
		}
	}
}
