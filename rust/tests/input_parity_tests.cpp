// Compares the search of controllers in es_input.cfg with the old code on pugixml. Built with -DES_TESTS=ON, run
// with ctest.

#include "InputConfigFile.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	int found = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	pugi::xml_node oldFind(pugi::xml_node root, const std::string& deviceGuid, const std::string& name, bool allowApproximate)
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

	std::string guidWithoutCrc(std::string guid)
	{
		guid = Utils::String::toLower(guid);
		if (guid.size() == 32)
			guid.replace(4, 4, "0000");
		return guid;
	}

	pugi::xml_node oldFindBatocera(pugi::xml_node root, const std::string& deviceGuid, const std::string& name)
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

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomGuid()
	{
		return pick({ "", "-1", "0300", "030000005e0400008e02000010010000", "0300abcd5e0400008e02000010010000", "0300ABCD5E0400008E02000010010000", "03001234de280000ff11000001000000", "03000000de280000ff11000001000000" });
	}

	std::string randomName()
	{
		return pick({ "", "Keyboard", "X-Box 360 pad", "Steam Deck", "Pad &amp; \xC3\xA9" });
	}

	// Each configuration has its number, and the same numbers must be found
	void compare(const Utils::Xml::Node& node, pugi::xml_node old, const std::string& data)
	{
		found += node ? 1 : 0;
		CHECK(static_cast<bool>(node) == static_cast<bool>(old), data);
		CHECK(node.attribute("number") == old.attribute("number").value(), data);

		const auto inputs = node.children("input");
		size_t count = 0;
		for (pugi::xml_node input = old.child("input"); input; input = input.next_sibling("input"), ++count)
		{
			CHECK(count < inputs.size() && inputs[count].integerAttribute("id") == input.attribute("id").as_int(), data);
			CHECK(count < inputs.size() && inputs[count].integerAttribute("value") == input.attribute("value").as_int(), data);
		}
		CHECK(count == inputs.size(), data);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 40000; ++i)
	{
		std::string data = generator() % 20 ? "<inputList>" : "<other>";
		const std::string end = data == "<other>" ? "</other>" : "</inputList>";
		for (size_t count = generator() % 6; count > 0; --count)
		{
			data += "text<inputAction type=\"onfinish\"/>\n<inputConfig number=\"" + std::to_string(count) + "\"";
			if (generator() % 8)
				data += " type=\"" + pick({ "joystick", "joystick", "keyboard" }) + "\"";
			if (generator() % 8)
				data += " deviceName=\"" + randomName() + "\"";
			if (generator() % 8)
				data += " deviceGUID=\"" + randomGuid() + "\"";
			data += "><input id=\"" + pick({ "0", "12", "-3", "1073741904", "99999999999", "x", "0x10" }) + "\" value=\"" + pick({ "1", "-1", "" }) + "\"/><input/></inputConfig>";
		}
		data += end;

		Utils::Xml::Document document;
		pugi::xml_document old;
		std::string error;
		CHECK(document.parse(data, error) && old.load_string(data.c_str()), data);
		const Utils::Xml::Node root = document.root().child("inputList");
		const pugi::xml_node oldRoot = old.child("inputList");

		const std::string guid = randomGuid();
		const std::string name = Utils::String::replace(randomName(), "&amp;", "&");
		Utils::Xml::Node node = InputConfigFile::find(root, guid, name);
		compare(node, oldFind(oldRoot, guid, name, false), data);
		if (!node)
			node = InputConfigFile::findApproximate(root, guid, name);
		compare(node, oldFind(oldRoot, guid, name, true), data);
		compare(InputConfigFile::findBatocera(root, guid, name), oldFindBatocera(oldRoot, guid, name), data);
	}
	CHECK(found > 10000, "enough controllers found: " + std::to_string(found));

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
