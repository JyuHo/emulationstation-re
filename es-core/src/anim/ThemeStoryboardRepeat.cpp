#include "anim/ThemeStoryboardParser.h"

#include "utils/StringUtil.h"

void parseStoryboardRepeat(const Utils::Xml::Node& root, const ThemeVariables& variables, int& repeat, int& repeatAt)
{
	auto resolve = [&variables](const std::string& value)
	{
		return variables.resolvePlaceholders(value);
	};

	std::string value = resolve(root.attribute("repeat"));
	if (value == "forever" || value == "infinite")
		repeat = 0;
	else if (!value.empty() && value != "none")
		repeat = Utils::String::toInteger(value);

	value = resolve(root.attribute("repeatAt"));
	if (value.empty())
		value = resolve(root.attribute("repeatat"));

	if (!value.empty())
	{
		repeat = 0;
		repeatAt = Utils::String::toInteger(value);
	}
}
