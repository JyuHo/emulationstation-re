// Search of a controller in the files es_input.cfg. The first configuration that matches wins, in the order of
// the file.
#include "InputConfigFile.h"

#include "utils/StringUtil.h"

#include <algorithm>

using Utils::Xml::Node;

namespace InputConfigFile
{
	template <typename F>
	static Node first(const Node& root, F matches)
	{
		const auto configs = root.children("inputConfig");
		const auto it = std::find_if(configs.cbegin(), configs.cend(), matches);
		return it == configs.cend() ? Node() : *it;
	}

	Node find(const Node& root, const std::string& guid, const std::string& name)
	{
		const auto isDevice = [&name](const std::string& guid)
		{
			return [&name, guid](const Node& item)
			{ return item.attribute("deviceGUID") == guid && item.attribute("deviceName") == name; };
		};

		Node config = first(root, isDevice(guid));
		if (config)
			return config;

		// Without the CRC-16 that SDL 2.26 and later put in the GUID
		std::string oldGuid = guid;
		for (size_t i = 4; i < 8 && i < oldGuid.length(); i++)
			oldGuid[i] = '0';

		return first(root, isDevice(oldGuid));
	}

	Node findApproximate(const Node& root, const std::string& guid, const std::string& name)
	{
		Node config = first(root, [&guid](const Node& item)
		    { return item.attribute("deviceGUID") == guid; });
		if (config)
			return config;

		return first(root, [&name](const Node& item)
		    { return item.attribute("deviceName") == name; });
	}

	static std::string guidWithoutCrc(std::string guid)
	{
		guid = Utils::String::toLower(guid);
		if (guid.size() == 32)
			guid.replace(4, 4, "0000");
		return guid;
	}

	Node findBatocera(const Node& root, const std::string& guid, const std::string& name)
	{
		const std::string shortGuid = guidWithoutCrc(guid);
		const auto isPad = [&shortGuid](const Node& item)
		{ return item.attribute("type") == "joystick" && guidWithoutCrc(item.attribute("deviceGUID")) == shortGuid; };

		Node config = first(root, [&](const Node& item)
		    { return isPad(item) && item.attribute("deviceName") == name; });
		return config ? config : first(root, isPad);
	}
}   // namespace InputConfigFile
