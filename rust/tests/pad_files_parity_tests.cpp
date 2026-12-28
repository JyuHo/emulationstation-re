// Reads and writes the configurations of the pads with the Rust code and with the C++ code that it replaced
// (reference/OldPadFiles.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_pad_files.h"
#include "reference/OldPadFiles.h"
#include "utils/RustText.h"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <random>
#include <vector>

namespace
{
	namespace fs = std::filesystem;
	using OldPadFiles::Input;
	using OldPadFiles::Inputs;
	using OldPadFiles::Pad;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced
	size_t failures = 0;
	size_t foundCount = 0;
	std::string file;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	void check(bool isSame, const char* what, const std::string& data)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: not the same for\n%s\n", what, data.c_str());
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(list.size())];
	}

	std::string randomGuid()
	{
		return pick({ "", "-1", "0300", "030000005e0400008e02000010010000", "0300abcd5e0400008e02000010010000", "0300ABCD5E0400008E02000010010000", "03001234de280000ff11000001000000", "03000000de280000ff11000001000000" });
	}

	std::string randomName()
	{
		return pick({ "", "Keyboard", "X-Box 360 pad", "Steam Deck", "Pad & \xC3\xA9", "d'or \"1\" <x>" });
	}

	std::string escaped(std::string value)
	{
		for (const auto& [from, to] : { std::pair("&", "&amp;"), std::pair("<", "&lt;"), std::pair("\"", "&quot;") })
			value = Utils::String::replace(value, from, to);
		return value;
	}

	std::string randomInput()
	{
		std::string input = "<input name=\"" + pick({ "a", "A", "up", "Hotkey", "" }) + "\"";
		if (below(8) != 0)
			input += " type=\"" + pick({ "axis", "button", "hat", "key", "cec-button", "error", "Axis" }) + "\"";
		return input + " id=\"" + pick({ "0", "12", "-3", "1073741904", "99999999999", "x", "0x10" }) + "\" value=\"" + pick({ "1", "-1", "", "4" }) + "\"/>";
	}

	std::string randomFile()
	{
		const bool hasList = below(20) != 0;
		std::string data = hasList ? "<inputList>" : "<other>";
		for (size_t count = below(6); count > 0; --count)
		{
			data += "text<!-- a --><inputAction type=\"onfinish\"/>\n<inputConfig";
			if (below(8) != 0)
				data += " type=\"" + pick({ "joystick", "joystick", "keyboard" }) + "\"";
			if (below(8) != 0)
				data += " deviceName=\"" + escaped(randomName()) + "\"";
			if (below(8) != 0)
				data += " deviceGUID=\"" + randomGuid() + "\"";
			data += ">";
			for (size_t inputs = below(5); inputs > 0; --inputs)
				data += randomInput();
			data += "</inputConfig>";
		}
		data += hasList ? "</inputList>" : "</other>";
		return below(12) == 0 ? data.substr(0, below(data.size())) : data;
	}

	void write(const std::string& path, const std::string& data)
	{
		std::ofstream(path, std::ios::binary) << data;
	}

	std::string content(const std::string& path)
	{
		std::ifstream stream(path, std::ios::binary);
		return stream ? std::string(std::istreambuf_iterator<char>(stream), {}) : "(none)";
	}

	struct Reading
	{
		bool isFound = false;
		std::string guid;
		std::string name;
		Inputs inputs;
	};

	// As a pad whose buttons do not have the same numbers for RetroArch and for SDL
	bool convert(Input& input)
	{
		input.id += 3;
		return input.id < 10;
	}

	Reading read(const std::string& guid, const std::string& name, EsPadSearch search)
	{
		Reading reading;
		const EsPadReader reader = {
			.out = &reading,
			.found = [](void* out, EsText foundGuid, EsText foundName)
			{
			    static_cast<Reading*>(out)->guid = text(foundGuid);
			    static_cast<Reading*>(out)->name = text(foundName); },
			.add = [](void* out, EsText input, EsInput value)
			{ static_cast<Reading*>(out)->inputs[text(input)] = { value.kind, value.id, value.value }; },
			.warn = [](void*, bool, EsText) {},
			.convert = [](void*, EsInput* value)
			{
			    Input input = { value->kind, value->id, value->value };
			    const bool isKept = convert(input);
			    value->id = input.id;
			    return isKept; },
		};
		reading.isFound = es_pad_file_read(view(file), view(guid), view(name), search, &reader);
		return reading;
	}

	void compare(const Reading& now, pugi::xml_node old, const Inputs& inputs, const char* what, const std::string& data)
	{
		foundCount += now.isFound ? 1 : 0;
		check(now.isFound == static_cast<bool>(old) && now.inputs == inputs, what, data);
		check(now.guid == old.attribute("deviceGUID").value() && now.name == old.attribute("deviceName").value(), what, data);
	}

	void compareReading()
	{
		const std::string data = randomFile();
		write(file, data);
		pugi::xml_document old;
		pugi::xml_node root;
		if (old.load_string(data.c_str()))
			root = old.child("inputList");

		const std::string guid = randomGuid();
		const std::string name = randomName();
		pugi::xml_node node = OldPadFiles::find(root, guid, name, false);
		compare(read(guid, name, ES_PAD_EXACT), node, OldPadFiles::load(node), "exact", data);
		node = OldPadFiles::find(root, guid, name, true);
		compare(read(guid, name, ES_PAD_APPROXIMATE), node, OldPadFiles::load(node), "approximate", data);

		node = OldPadFiles::findBatocera(root, guid, name);
		Inputs converted;
		for (pugi::xml_node input = node.child("input"); input; input = input.next_sibling("input"))
		{
			const int type = OldInputs::stringToInputType(input.attribute("type").value());
			Input value = { type, input.attribute("id").as_int(), input.attribute("value").as_int() };
			if (type <= OldInputs::TYPE_HAT && convert(value))
				converted[Utils::String::toLower(input.attribute("name").value())] = value;
		}
		if (converted.empty())
			node = {};
		compare(read(guid, name, ES_PAD_BATOCERA), node, converted, "Batocera", data);
	}

	void compareWriting()
	{
		Pad pad = { pick({ "joystick", "keyboard", "cec" }), randomGuid(), randomName(), {} };
		for (size_t count = below(6); count > 0; --count)
			pad.inputs[pick({ "a", "b", "up", "hotkey", "x<y" })] = { static_cast<int>(below(5)), static_cast<int>(below(20)), static_cast<int>(below(3)) - 1 };

		std::vector<EsNamedInput> inputs;
		for (const auto& [name, input] : pad.inputs)
			inputs.push_back({ view(name), { input.type, input.id, input.value } });
		const EsPad lent = { view(pad.type), view(pad.guid), view(pad.name), { inputs.data(), inputs.size() } };

		const std::string oldFile = file + ".old";
		for (const auto& path : { file, oldFile, file + ".damaged", oldFile + ".damaged" })
			fs::remove(path);
		std::string data = "(no file)";
		if (below(10) != 0)
		{
			data = randomFile();
			write(file, data);
			write(oldFile, data);
		}

		std::string error;
		check(es_pad_file_save(view(file), &lent, &error, Utils::RustText::append), "written", data);
		OldPadFiles::save(oldFile, pad);
		check(content(file) == content(oldFile), "saved", data);
		check(content(file + ".damaged") == content(oldFile + ".damaged"), "copy of a damaged file", data);
		check(fs::exists(oldFile + ".damaged") == !error.empty(), "error", data);

		Utils::Xml::Document document;
		Utils::Xml::Node list = document.root().appendChild("inputList");
		std::vector<EsPad> pads(below(3), lent);
		for (size_t i = 0; i < pads.size(); ++i)
			OldPadFiles::writeToXML(list, pad);
		document.save(oldFile, true);
		check(es_pad_file_write(view(file), { pads.data(), pads.size() }) && content(file) == content(oldFile), "pads of the players", data);

		const int player = static_cast<int>(below(8)) + 1;
		std::string arguments;
		es_pad_arguments(player, lent.guid, lent.name, { player - 2, 11, 1, -1 }, &arguments, Utils::RustText::append);
		check(arguments == OldPadFiles::arguments(player, pad, player - 2, 11, 1, -1), "arguments", pad.name);
	}
}   // namespace

int main()
{
	file = (fs::temp_directory_path() / ("es-pad-files-" + std::to_string(getpid()))).string();
	for (int i = 0; i < 20000; ++i)
		compareReading();
	for (int i = 0; i < 2000; ++i)   // each one waits for the disk
		compareWriting();
	for (const char* end : { "", ".old", ".damaged", ".old.damaged" })
		fs::remove(file + end);

	printf("60000 searches (%zu found) and 2000 files, %zu different\n", foundCount, failures);
	return failures == 0 && foundCount > 10000 ? EXIT_SUCCESS : EXIT_FAILURE;
}
