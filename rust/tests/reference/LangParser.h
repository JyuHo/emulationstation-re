#pragma once
#ifndef ES_REFERENCE_LANG_PARSER_H
#define ES_REFERENCE_LANG_PARSER_H

#include <string>
#include <unordered_set>

namespace Reference
{
	extern std::string sLocale;   // the setting system.language

	class LangInfo
	{
	public:
		LangInfo() { mHardRegion = false; }

		static LangInfo parse(const std::string& fileName, const std::string& system, bool isArcade);
		static std::string getFlag(const std::string& lang, const std::string& region);

		std::string region;
		std::unordered_set<std::string> languages;

	private:
		void extractLang(const std::string& val);

		bool mHardRegion;
	};
}   // namespace Reference

#endif   // ES_REFERENCE_LANG_PARSER_H
