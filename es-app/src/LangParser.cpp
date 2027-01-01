#include "LangParser.h"

// Language and region parser for ROM names: recognises the usual tags (USA, Europe, Japan,
// languages and t-... overrides) in parentheses, brackets or between underscores, and resolves
// the language and flag shown by the gamelist, in Rust (rust/es-utils/src/language.rs). Arcade sets are first translated through MameNames
// so their full titles can be parsed, and systems without a tag fall back to their usual region.
// The locale configured in ES decides which flag is displayed when several languages match. A
// tag can clear previously parsed languages (t-), while hard region tags such as USA or Japan
// take precedence over the softer European ones. The class is also used when importing gamelists,
// where only the parsed fields are stored.

#include "es_rust.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "SystemData.h"
#include "FileData.h"
#include "LocaleES.h"
#include "MameNames.h"

namespace
{
	void appendRealName(void*, EsText stem, void* out, EsAppend append)
	{
		const std::string realName = MameNames::getInstance()->getRealName(Utils::RustText::text(stem));
		append(out, reinterpret_cast<const uint8_t*>(realName.data()), realName.size());
	}
}   // namespace

std::string LangInfo::getLanguageString()
{
	std::string data;

	for (const auto& line : languages)
	{
		if (!data.empty())
			data += ',';

		data += line;
	}

	return data;
}

LangInfo LangInfo::parse(const std::string& rom, SystemData* system)
{
	LangInfo info;
	const bool isImageViewer = system && system->hasPlatformId(PlatformIds::IMAGEVIEWER);
	const bool isArcadeOrNeogeo = system && (system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO));
	std::string fileName;
	if (!es_language_prepare_name(Utils::RustText::view(rom), isImageViewer, isArcadeOrNeogeo, nullptr, appendRealName, &fileName, Utils::RustText::append))
		return info;

	const std::string locale = EsLocale::language();
	const std::string systemName = system ? system->getName() : "";
	const bool isArcade = system && system->hasPlatformId(PlatformIds::ARCADE);
	es_language_parse(Utils::RustText::view(fileName), Utils::RustText::view(systemName), isArcade, Utils::RustText::view(locale), &info.region, Utils::RustText::append, &info.languages, [](void* out, const uint8_t* data, size_t length)
	    { static_cast<std::unordered_set<std::string>*>(out)->emplace(reinterpret_cast<const char*>(data), length); });
	return info;
}

std::string LangInfo::getFlag(const std::string& lang, const std::string& region)
{
	const std::string locale = EsLocale::language();
	std::string flag;
	es_language_flag(Utils::RustText::view(lang), Utils::RustText::view(region), Utils::RustText::view(locale), &flag, Utils::RustText::append);
	return flag;
}
