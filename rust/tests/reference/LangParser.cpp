// The C++ code of LangInfo that es-utils/src/language.rs replaced.
#include "LangParser.h"

#include "utils/StringUtil.h"

#include <algorithm>
#include <set>
#include <vector>

namespace Reference
{
std::string sLocale;

struct LangData
{
	std::vector<std::string> value;
	std::string lang;
	std::string region;
};

void LangInfo::extractLang(const std::string& val)
{
	static std::vector<LangData> langDatas =
	{
		{ { "usa", "us", "u" }, "en", "us" },

		{ { "europe", "eu", "e", "ue", "euro" }, "", "eu" },

		{ { "w", "wor", "world" }, "en", "wr" },
		{ { "uk", "gb"}, "en", "eu"},
		{ { "es", "spain", "s" }, "es", "eu" },
		{ { "fr", "france", "fre", "french", "f" }, "fr", "eu" },
		{ { "de", "germany", "d" }, "de", "eu" },
		{ { "it", "italy", "i" }, "it", "eu" },
		{ { "nl", "netherlands" }, "nl", "eu" },
		{ { "gr", "greece" }, "gr", "eu" },
		{ { "no" }, "no", "eu" },
		{ { "sw", "sweden", "se" }, "sw", "eu" },
		{ { "pt", "portugal" }, "pt", "eu" },
		{ { "pl", "poland" }, "pl", "eu" },

		{ { "en" }, "en", "" },

		{ { "jp", "japan", "ja", "j" }, "jp", "jp" },

		{ { "br", "brazil" }, "br", "br" },
		{ { "ru", "r" }, "ru", "ru" },
		{ { "kr", "korea", "k" }, "kr", "kr" },
		{ { "cn", "china", "hong", "kong", "ch", "hk", "as", "tw" }, "cn", "cn" },

		{ { "canada", "ca", "c", "fc" }, "fr", "wr" },

		{ { "in", "ìndia" }, "in", "in" },
	};

	static std::set<std::string> hardRegions =
	{
		"usa", "us",
		"europe", "eu",
		"brazil", "br",
		"japan", "jp",
		"kr", "korea"
	};

    std::string locale = sLocale;

	std::string systemLang = "en";
	std::string systemRegion = std::string();
	auto shortNameDivider = locale.find('_');
	if (shortNameDivider != std::string::npos)
	{
		systemLang = Utils::String::toLower(locale.substr(0, shortNameDivider));
		systemRegion = Utils::String::toLower(locale.substr(shortNameDivider).substr(1));
		for (const auto& langData : langDatas)
		{
			if (std::find(langData.value.cbegin(), langData.value.cend(), systemRegion) != langData.value.cend())
			{
				systemRegion = langData.region;
			}
		}
	}

	for (auto s : Utils::String::splitAny(val, "_, "))
	{
		bool clearLang = s.find("t-") != std::string::npos;

		s = Utils::String::replace(s, "_", "");
		s = Utils::String::replace(s, "t+", "");
		s = Utils::String::replace(s, "t-", "");

		for (const auto& langData : langDatas)
		{
			if (std::find(langData.value.cbegin(), langData.value.cend(), s) != langData.value.cend())
			{
				if (!langData.lang.empty())
				{
					if (clearLang)
						languages.clear();

					languages.insert(langData.lang);
				}

				if (!langData.region.empty())
				{
					bool newHardRegion = hardRegions.find(s) != hardRegions.cend();;
					if (!mHardRegion)
					{
						region = langData.region;
						mHardRegion = newHardRegion;
					}
					else if (newHardRegion && region != systemRegion)
					{
						if (langData.region == systemRegion || langData.lang == systemLang)
							region = langData.region;		
						else if (langData.lang.empty() && langData.region == "eu")
						{
							for (const auto& ld : langDatas)
							{
								if (ld.region == "eu" && ld.lang == systemLang)
								{
									region = ld.region;
								}
							}
						}
					}				
				}
			}
		}
	}
}

LangInfo LangInfo::parse(const std::string& fileName, const std::string& system, bool isArcade)
{
	LangInfo info;
	for (const auto& s : Utils::String::extractStrings(fileName, "(", ")"))
		info.extractLang(s);

	for (const auto& s : Utils::String::extractStrings(fileName, "[", "]"))
		info.extractLang(s);

	for (const auto& s : Utils::String::extractStrings(fileName, "_", "_"))
		info.extractLang(s);

	if (!system.empty())
	{
		static std::string japanDefaults = "pc88|pc98|pcenginecd|pcfx|satellaview|sg1000|sufami|wswan|wswanc|x68000";

		if (info.region.empty())
		{
			if (japanDefaults.find(system) != std::string::npos)
				info.region = "jp";
			else if (isArcade)
			{
				if (fileName.find("j.zip") != std::string::npos)
					info.region = "jp";
				else
					info.region = "us";
			}
			else if (system == "thomson")
				info.region = "eu";
		}

		if (info.languages.size() == 0)
		{
			if (japanDefaults.find(system) != std::string::npos)
				info.languages.insert("jp");
			else if (system == "thomson")
				info.languages.insert("fr");
			else if (isArcade && fileName.find("j.zip") != std::string::npos)
				info.languages.insert("jp");
			else
				info.languages.insert("en");
		}
	}

	return info;
}

std::string LangInfo::getFlag(const std::string& lang, const std::string& region)
{	
	if (lang.empty() && region.empty())
		return "us";

	std::string locale = sLocale;
	if (locale.empty())
		locale = "en";
	else
	{
		auto shortNameDivider = locale.find('_');
		if (shortNameDivider != std::string::npos)
			locale = Utils::String::toLower(locale.substr(0, shortNameDivider));
	}

	auto langs = Utils::String::split(lang, ',');
	if (locale != "en" && std::find(langs.cbegin(), langs.cend(), locale) != langs.cend())
		return locale;

	if (langs.size() >= 1 && region.empty() && langs[0] == "en")
		return "us";
	else if (langs.size() == 1 && lang != "en")
		return lang;
		
	if (region == "eu" && langs.size() == 1 && std::find(langs.cbegin(), langs.cend(), "en") != langs.cend())
		return "uk";
	
	if (region == "jp" && langs.size() == 1 && lang != "jp")
	{
		if (lang == "en")
			return "us";

		return lang;
	}
	
	if (!region.empty())
		return region;

	return "eu";
}
}   // namespace Reference
