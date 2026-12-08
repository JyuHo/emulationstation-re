#include "anim/ThemeStoryboardParser.h"

#include "utils/StringUtil.h"

void parseStoryboardRepeat(const pugi::xml_node& root, const ThemeVariables& variables, int& repeat, int& repeatAt)
{
	auto resolve = [&variables](const char* value)
	{
		return variables.resolvePlaceholders(value);
	};

	std::string value = resolve(root.attribute("repeat").as_string());
	if (value == "forever" || value == "infinite")
		repeat = 0;
	else if (!value.empty() && value != "none")
		repeat = Utils::String::toInteger(value);

	value = resolve(root.attribute("repeatAt").as_string());
	if (value.empty())
		value = resolve(root.attribute("repeatat").as_string());

	if (!value.empty())
	{
		repeat = 0;
		repeatAt = Utils::String::toInteger(value);
	}
}
