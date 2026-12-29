#pragma once
#ifndef ES_REFERENCE_OLD_PAD_FILES_H
#define ES_REFERENCE_OLD_PAD_FILES_H

// The C++ code of InputConfig.cpp, InputManagerConfig.cpp, InputManagerConfigLoad.cpp and InputManagerPlayersMisc.cpp
// that es-utils/src/pad_files.rs replaced. The files are read with pugixml, as it was before.

#include "OldInputs.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <cstring>
#include <filesystem>
#include <map>
#include <pugixml/src/pugixml.hpp>
#include <sstream>
#include <string>

namespace OldPadFiles
{
	struct Input
	{
		int type;
		int id;
		int value;

		bool operator==(const Input&) const = default;
	};
	using Inputs = std::map<std::string, Input>;

	struct Pad
	{
		std::string type;
		std::string guid;
		std::string name;
		Inputs inputs;
	};

	inline pugi::xml_node find(pugi::xml_node root, const std::string& deviceGuid, const std::string& name, bool allowApproximate)
	{
		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
			if (strcmp(deviceGuid.c_str(), item.attribute("deviceGUID").value()) == 0 && strcmp(name.c_str(), item.attribute("deviceName").value()) == 0)
				return item;

		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
		{
			std::string guid = deviceGuid;
			for (int i = 4; i < 8 && i < (int)guid.length(); i++)
				guid[i] = '0';

			if (guid != deviceGuid)
				if (strcmp(guid.c_str(), item.attribute("deviceGUID").value()) == 0 && strcmp(name.c_str(), item.attribute("deviceName").value()) == 0)
					return item;
		}

		if (!allowApproximate)
			return {};

		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
			if (strcmp(deviceGuid.c_str(), item.attribute("deviceGUID").value()) == 0)
				return item;

		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
			if (strcmp(name.c_str(), item.attribute("deviceName").value()) == 0)
				return item;

		return {};
	}

	inline std::string guidWithoutCrc(std::string guid)
	{
		guid = Utils::String::toLower(guid);
		if (guid.size() == 32)
			guid.replace(4, 4, "0000");
		return guid;
	}

	inline pugi::xml_node findBatocera(pugi::xml_node root, const std::string& deviceGuid, const std::string& name)
	{
		std::string guid = guidWithoutCrc(deviceGuid);
		pugi::xml_node configNode;
		for (bool withName : { true, false })
		{
			for (pugi::xml_node item = root.child("inputConfig"); item && !configNode; item = item.next_sibling("inputConfig"))
			{
				if (std::string(item.attribute("type").value()) != "joystick" || guidWithoutCrc(item.attribute("deviceGUID").value()) != guid)
					continue;
				if (!withName || name == item.attribute("deviceName").value())
					configNode = item;
			}
			if (configNode)
				break;
		}
		return configNode;
	}

	inline Inputs load(pugi::xml_node node)
	{
		Inputs inputs;
		for (pugi::xml_node input = node.child("input"); input; input = input.next_sibling("input"))
		{
			const int type = OldInputs::stringToInputType(input.attribute("type").value());
			if (type != OldInputs::TYPE_COUNT)
				inputs[Utils::String::toLower(input.attribute("name").value())] = { type, input.attribute("id").as_int(), input.attribute("value").as_int() };
		}
		return inputs;
	}

	inline void writeToXML(Utils::Xml::Node& parent, const Pad& pad)
	{
		Utils::Xml::Node cfg = parent.appendChild("inputConfig");
		cfg.addAttribute("type", pad.type);
		cfg.addAttribute("deviceName", pad.name);
		cfg.addAttribute("deviceGUID", pad.guid);
		for (const auto& [name, mapped] : pad.inputs)
		{
			Utils::Xml::Node input = cfg.appendChild("input");
			input.addAttribute("name", name);
			input.addAttribute("type", OldInputs::inputTypeToString(static_cast<OldInputs::InputType>(mapped.type)));
			input.addAttribute("id", std::to_string(mapped.id));
			input.addAttribute("value", std::to_string(mapped.value));
		}
	}

	inline void save(const std::string& path, const Pad& pad)
	{
		Utils::Xml::Document doc;
		if (std::filesystem::exists(path))
		{
			std::string error;
			if (!doc.read(path, error))
				std::filesystem::copy_file(path, path + ".damaged", std::filesystem::copy_options::overwrite_existing);
		}

		Utils::Xml::Node root = doc.root().child("inputList");
		if (!root)
			root = doc.root().appendChild("inputList");

		for (auto& item : root.children("inputConfig"))
		{
			if (item.attribute("deviceGUID") == pad.guid && item.attribute("deviceName") == pad.name)
			{
				item.remove();
				break;
			}
		}

		writeToXML(root, pad);
		doc.save(path);
	}

	// The name was between double quotes, that did not protect the shell from all its characters
	inline std::string arguments(int player, const Pad& pad, int index, int buttons, int hats, int axes)
	{
		std::stringstream command;
		command << "-p" << player << "index " << index;
		command << " -p" << player << "guid " << pad.guid;
		command << " -p" << player << "name " << Utils::String::shellQuote(pad.name);
		command << " -p" << player << "nbbuttons " << buttons;
		command << " -p" << player << "nbhats " << hats;
		command << " -p" << player << "nbaxes " << axes;
		command << " ";
		return command.str();
	}
}   // namespace OldPadFiles

#endif   // ES_REFERENCE_OLD_PAD_FILES_H
