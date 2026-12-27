// Search of a controller in the files es_input.cfg. The first configuration that matches wins, in the order of
// the file. The rules are in es-utils/src/pad_config.rs.
#include "InputConfigFile.h"

#include "es_rust_inputs.h"
#include "utils/RustText.h"

#include <array>
#include <vector>

using Utils::Xml::Node;

namespace InputConfigFile
{
	static Node search(const Node& root, const std::string& guid, const std::string& name, EsPadSearch search)
	{
		using Utils::RustText::view;

		const auto nodes = root.children("inputConfig");
		std::vector<std::array<std::string, 3>> texts;
		for (const auto& node : nodes)
			texts.push_back({ node.attribute("type"), node.attribute("deviceGUID"), node.attribute("deviceName") });

		std::vector<EsPadConfig> configs;
		for (const auto& [type, itsGuid, itsName] : texts)
			configs.push_back({ view(type), view(itsGuid), view(itsName) });

		const size_t place = es_pad_config_find({ configs.data(), configs.size() }, view(guid), view(name), search);
		return place < nodes.size() ? nodes[place] : Node();
	}

	Node find(const Node& root, const std::string& guid, const std::string& name)
	{
		return search(root, guid, name, ES_PAD_EXACT);
	}

	Node findApproximate(const Node& root, const std::string& guid, const std::string& name)
	{
		return search(root, guid, name, ES_PAD_APPROXIMATE);
	}

	Node findBatocera(const Node& root, const std::string& guid, const std::string& name)
	{
		return search(root, guid, name, ES_PAD_BATOCERA);
	}
}   // namespace InputConfigFile
