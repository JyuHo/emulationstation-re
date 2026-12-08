#include "guis/GuiTextEditPopupKeyboardLayouts.h"
#include "utils/StringUtil.h"

const KeyboardLayout& getKeyboardLayout(const std::string& language)
{
	std::string shortName = language;

	// Regional variants such as fr_CA or ko_KR use the base language layout.
	auto divider = shortName.find('_');
	if (divider != std::string::npos)
		shortName = Utils::String::toLower(shortName.substr(0, divider));

	if (shortName == "fr")
		return getFrKeyboardLayout();

	if (shortName == "ko")
		return getKrKeyboardLayout();

	return getUsKeyboardLayout();
}
