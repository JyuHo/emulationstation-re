// Localized name of a genre: the system language picks one of the translated names, falling back
// to English when the translation is empty.
#include "Genres.h"

#include "SystemConf.h"
#include "utils/StringUtil.h"

#include <string>

std::string& GameGenre::getLocalizedName()
{
	static int locale = -1;

	if (locale < 0)
	{
		std::string lang = SystemConf::getInstance()->get("system.language");

		auto shortNameDivider = lang.find('_');
		if (shortNameDivider != std::string::npos)
			lang = Utils::String::toLower(lang.substr(0, shortNameDivider));

		if (lang == "fr")
			locale = 1;
		else if (lang == "pt" || lang == "br")
			locale = 2;
		else if (lang == "de")
			locale = 3;
		else if (lang == "es")
			locale = 4;
		else if (lang == "ja")
			locale = 5;
		else
			locale = 0;
	}

	if (locale == 1 && !nom_fr.empty())
		return nom_fr;

	if (locale == 2 && !nom_pt.empty())
		return nom_pt;

	if (locale == 3 && !nom_de.empty())
		return nom_de;

	if (locale == 4 && !nom_es.empty())
		return nom_es;

	if (locale == 5 && !nom_ja.empty())
		return nom_ja;

	return nom_en;
}
