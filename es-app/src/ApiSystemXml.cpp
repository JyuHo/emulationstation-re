// Reading of what the scripts of the system write: controllers, hotkeys and keyboards.
#include "ApiSystemXml.h"

#include "Log.h"
#include "utils/StringUtil.h"

Utils::Xml::Node ApiSystemXml::parse(Utils::Xml::Document& document, const std::vector<std::string>& lines, const std::string& tag)
{
	const std::string text = Utils::String::join(lines, "\n");
	if (text.empty())
	{
		LOG(LogError) << "The list of <" << tag << "> is empty";
		return {};
	}

	std::string error;
	if (!document.parse(text, error))
	{
		LOG(LogError) << "Unable to parse <" << tag << ">: " << error;
		return {};
	}

	auto root = document.root().child(tag);
	if (!root)
		LOG(LogError) << "Could not find <" << tag << "> node";

	return root;
}
