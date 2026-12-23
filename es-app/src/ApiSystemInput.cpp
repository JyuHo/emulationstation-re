#include "ApiSystem.h"
#include "ApiSystemXml.h"
#include "Log.h"
#include "utils/StringUtil.h"

std::vector<PadInfo> ApiSystem::getPadsInfo()
{
	LOG(LogInfo) << "ApiSystem::getPadsInfo";

	std::vector<PadInfo> ret;

	auto res = executeEnumerationScript("batocera-padsinfo");
	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "pads");

	for (const auto& pad : root.children("pad"))
	{
		PadInfo pi;

		if (pad.hasAttribute("device"))
			pi.device = pad.attribute("device");

		if (pad.hasAttribute("id"))
			pi.id = Utils::String::toInteger(pad.attribute("id"));

		if (pad.hasAttribute("name"))
			pi.name = pad.attribute("name");

		if (pad.hasAttribute("battery"))
			pi.battery = Utils::String::toInteger(pad.attribute("battery"));

		if (pad.hasAttribute("status"))
			pi.status = pad.attribute("status");

		if (pad.hasAttribute("path"))
			pi.path = pad.attribute("path");

		ret.push_back(pi);
	}

	return ret;
}
