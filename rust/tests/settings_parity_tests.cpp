// Compares the file of the settings read and written in Rust with pugixml, as Settings used it. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	struct Value
	{
		std::string name;
		std::string text;
		double number;
		EsSettingKind kind;

		bool operator==(const Value& other) const
		{
			return name == other.name && text == other.text && kind == other.kind && std::memcmp(&number, &other.number, sizeof(number)) == 0;
		}
	};
	typedef std::vector<Value> Values;

	// What Settings::loadFile did
	bool oldRead(const std::string& path, Values& values)
	{
		pugi::xml_document doc;
		if (!doc.load_file(path.c_str()))
			return false;

		pugi::xml_node root = doc;
		pugi::xml_node config = doc.child("config");
		if (config)
			root = config;

		for (pugi::xml_node node = root.child("bool"); node; node = node.next_sibling("bool"))
			values.push_back({ node.attribute("name").as_string(), "", node.attribute("value").as_bool() ? 1.0 : 0.0, ES_SETTING_BOOL });
		for (pugi::xml_node node = root.child("int"); node; node = node.next_sibling("int"))
			values.push_back({ node.attribute("name").as_string(), "", static_cast<double>(node.attribute("value").as_int()), ES_SETTING_INT });
		for (pugi::xml_node node = root.child("float"); node; node = node.next_sibling("float"))
			values.push_back({ node.attribute("name").as_string(), "", node.attribute("value").as_float(), ES_SETTING_FLOAT });
		for (pugi::xml_node node = root.child("string"); node; node = node.next_sibling("string"))
			values.push_back({ node.attribute("name").as_string(), node.attribute("value").as_string(), 0, ES_SETTING_TEXT });
		return true;
	}

	// What Settings::saveFile did
	void oldSave(const std::string& path, const Values& values)
	{
		pugi::xml_document doc;
		pugi::xml_node config = doc.append_child("config");
		for (const Value& value : values)
		{
			static const char* const KINDS[] = { "bool", "int", "float", "string" };
			pugi::xml_node node = config.append_child(KINDS[value.kind]);
			node.append_attribute("name").set_value(value.name.c_str());
			pugi::xml_attribute attribute = node.append_attribute("value");
			if (value.kind == ES_SETTING_BOOL)
				attribute.set_value(value.number != 0);
			else if (value.kind == ES_SETTING_INT)
				attribute.set_value(static_cast<int>(value.number));
			else if (value.kind == ES_SETTING_FLOAT)
				attribute.set_value(static_cast<float>(value.number));
			else
				attribute.set_value(value.text.c_str());
		}
		doc.save_file(path.c_str());
	}

	bool newRead(const std::string& path, Values& values)
	{
		std::string error;
		const bool success = es_settings_read(view(path), &values, [](void* out, const EsSetting* setting)
		    { static_cast<Values*>(out)->push_back({ text(setting->name), text(setting->text), setting->number, setting->kind }); }, &error, Utils::RustText::append);
		CHECK(success == error.empty(), error);
		return success;
	}

	bool newSave(const std::string& path, const Values& values)
	{
		std::vector<EsSetting> settings;
		for (const Value& value : values)
			settings.push_back({ view(value.name), view(value.text), value.number, value.kind });

		return es_settings_save(view(path), settings.data(), settings.size());
	}

	std::string readFile(const std::string& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	float randomFloat()
	{
		switch (generator() % 4)
		{
		case 0:
			return static_cast<float>(generator() % 100) / 4;
		case 1:
			return static_cast<float>(generator() % 1000000) / 1000 - 500;
		case 2:
			return static_cast<float>(static_cast<double>(generator()) * (generator() % 2 ? 1 : 1e-30));
		default:
		{
			const uint32_t bits = static_cast<uint32_t>(generator());
			float value = 0;
			std::memcpy(&value, &bits, sizeof(value));
			return value == value ? value : 0;   // not a NaN
		}
		}
	}

	Value randomValue()
	{
		Value value{ pick({ "Language", "a.b", "", "\xC3\xA9", "a \"b\"", "global.x[\"<y>\"]" }), "", 0, static_cast<EsSettingKind>(generator() % 4) };
		if (value.kind == ES_SETTING_BOOL)
			value.number = generator() % 2 ? 1 : 0;
		else if (value.kind == ES_SETTING_INT)
			value.number = static_cast<int>(generator() >> (generator() % 64));
		else if (value.kind == ES_SETTING_FLOAT)
			value.number = randomFloat();
		else
			for (size_t count = generator() % 4; count > 0; --count)
				value.text += pick({ "a", " ", "&", "<", ">", "\"", "'", "\n", "\r", "\t", "\x01", "\x1F", "\x7F", "\xC3\xA9", "\xFF", "&amp;", "/home/me" });
		return value;
	}

	void testSaving(const std::string& path, const std::string& oldPath)
	{
		for (int i = 0; i < 4000; ++i)
		{
			Values values;
			for (size_t count = generator() % 8; count > 0; --count)
				values.push_back(randomValue());

			CHECK(newSave(path, values), path);
			oldSave(oldPath, values);
			CHECK(readFile(path) == readFile(oldPath), readFile(path) + " / " + readFile(oldPath));

			Values newValues;
			Values oldValues;
			CHECK(newRead(path, newValues) && oldRead(oldPath, oldValues) && newValues == oldValues, readFile(path));
		}

		struct stat info{};
		CHECK(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, path);
		CHECK(!newSave(path + "/none", {}), path);
	}

	// Files that somebody wrote
	void testReading(const std::string& path)
	{
		for (int i = 0; i < 20000; ++i)
		{
			std::string data = pick({ "", "<?xml version=\"1.0\"?>\n" }) + pick({ "<config>", "<config>", "<config>", "" });
			for (size_t count = 1 + generator() % 5; count > 0; --count)
			{
				data += "<" + pick({ "bool", "int", "float", "string", "other" }) + pick({ "", " name=\"a\"", " name='b'" });
				data += " value='" + pick({ "", "true", "True", "yes", "1", "false", "no", "0", "12", "-12", "+7", " 8 ", "0x1F", "-0xff", "99999999999", "-99999999999", "0xFFFFFFFFF", "1.5", "1,5", "-1e3", "1e99", ".5", "x", "a&amp;b", "&#233;", "a\nb" }) + "'/>\n";
			}
			data += generator() % 10 ? (data.find("<config>") != std::string::npos ? "</config>" : "") : pick({ "<", "</a>", "text" });
			std::ofstream(path, std::ios::binary) << data;

			Values newValues;
			Values oldValues;
			CHECK(newRead(path, newValues) == oldRead(path, oldValues), data);
			CHECK(newValues == oldValues, data);
		}
	}
}

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-settings-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testSaving(folder + "/new.cfg", folder + "/old.cfg");
	testReading(folder + "/new.cfg");
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
