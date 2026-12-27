// Compares the settings kept in Rust with the C++ code that they replaced (reference/OldSettings.h): their first values, their
// changes and their file. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_settings.h"
#include "reference/OldSettings.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace
{
	using OldSettings = old_settings::Settings;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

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

	// The new settings, as Settings uses them
	class NewSettings
	{
	  public:
		explicit NewSettings(uint64_t memory)
		    : mValues(es_settings_new(memory)) {}
		~NewSettings()
		{
			es_settings_free(mValues);
		}
		NewSettings(const NewSettings&) = delete;
		NewSettings& operator=(const NewSettings&) = delete;

		std::vector<std::string> changedNames;

		bool set(const std::string& name, EsSettingKind kind, double number, const std::string& value = "")
		{
			const EsSetting setting{ view(name), view(value), number, kind };
			const bool isChanged = es_settings_set(mValues, &setting);
			if (isChanged)
				changedNames.push_back(name);
			return isChanged;
		}

		bool loadFile(const std::string& path)
		{
			std::string error;
			const bool success = es_settings_load(mValues, view(path), &changedNames, Utils::RustText::addItem, &error, Utils::RustText::append);
			CHECK(success == error.empty(), error);
			return success;
		}

		EsSettingsSaved saveFile(const std::string& path)
		{
			return es_settings_save(mValues, view(path));
		}

		std::string getString(const std::string& name) const
		{
			std::string value;
			es_settings_text(mValues, view(name), &value, Utils::RustText::append);
			return value;
		}

		double get(EsSettingKind kind, const std::string& name) const
		{
			return es_settings_number(mValues, kind, view(name));
		}

		EsSettingKind kind(const std::string& name) const
		{
			return es_settings_kind(mValues, view(name));
		}

		std::vector<std::string> names(bool onlyTexts) const
		{
			std::vector<std::string> result;
			es_settings_names(mValues, onlyTexts, &result, Utils::RustText::addItem);
			return result;
		}

	  private:
		EsSettings* mValues;
	};

	EsSettingKind kindOf(const OldSettings& settings, const std::string& name)
	{
		if (settings.mStringMap.count(name) != 0)
			return ES_SETTING_TEXT;
		if (settings.mBoolMap.count(name) != 0)
			return ES_SETTING_BOOL;
		if (settings.mIntMap.count(name) != 0)
			return ES_SETTING_INT;
		return settings.mFloatMap.count(name) != 0 ? ES_SETTING_FLOAT : ES_SETTING_NONE;
	}

	template <typename V>
	double valueOf(const std::map<std::string, V>& map, const std::string& name)
	{
		const auto item = map.find(name);
		return item != map.cend() ? static_cast<double>(item->second) : 0.0;
	}

	// All the values of both
	void compare(const OldSettings& old, const NewSettings& now, const std::string& what)
	{
		const std::vector<std::string> names = old.names();
		CHECK(now.names(false) == names, what);
		CHECK(now.names(true) == std::vector<std::string>(names.cbegin(), names.cbegin() + old.mStringMap.size()), what);
		CHECK(now.changedNames == old.changedNames, what);
		for (const std::string& name : names)
		{
			const auto text = old.mStringMap.find(name);
			CHECK(now.getString(name) == (text != old.mStringMap.cend() ? text->second : ""), name + " of " + what);
			CHECK(now.get(ES_SETTING_BOOL, name) == valueOf(old.mBoolMap, name), name + " of " + what);
			CHECK(now.get(ES_SETTING_INT, name) == valueOf(old.mIntMap, name), name + " of " + what);
			CHECK(now.get(ES_SETTING_FLOAT, name) == valueOf(old.mFloatMap, name), name + " of " + what);
			CHECK(now.kind(name) == kindOf(old, name), name + " of " + what);
		}
		CHECK(now.kind("none") == ES_SETTING_NONE && now.getString("none").empty(), what);
	}

	std::string randomText()
	{
		std::string text;
		for (size_t count = generator() % 4; count > 0; --count)
			text += pick({ "a", " ", "&", "<", ">", "\"", "'", "\n", "\r", "\t", "\x01", "\x1F", "\x7F", "\xC3\xA9", "\xFF", "&amp;", "/home/me" });
		return text;
	}

	// The same change in both
	void change(OldSettings& old, NewSettings& now)
	{
		const std::string name = pick({ "Language", "a.b", "", "\xC3\xA9", "a \"b\"", "global.x[\"<y>\"]", "VSync", "MaxVRAM", "Windowed", "WindowWidth", "UIMode", "GunMoveTolerence", "ScreenSaverTime" });
		bool isOld = false;
		bool isNew = false;
		if (generator() % 4 == 0)
		{
			const bool value = generator() % 2;
			isOld = old.set(old.mBoolMap, name, value);
			isNew = now.set(name, ES_SETTING_BOOL, value ? 1 : 0);
		}
		else if (generator() % 3 == 0)
		{
			const int value = generator() % 3 ? static_cast<int>(generator() >> (generator() % 64)) : 0;
			isOld = old.set(old.mIntMap, name, value);
			isNew = now.set(name, ES_SETTING_INT, value);
		}
		else if (generator() % 2 == 0)
		{
			const float value = randomFloat();
			isOld = old.set(old.mFloatMap, name, value);
			isNew = now.set(name, ES_SETTING_FLOAT, value);
		}
		else
		{
			const std::string value = generator() % 4 ? randomText() : pick({ "", "Full" });
			isOld = old.setString(name, value);
			isNew = now.set(name, ES_SETTING_TEXT, 0, value);
		}
		CHECK(isNew == isOld, name);
	}

	void testFirstValues()
	{
		for (const uint64_t size : { 0, 1, 1023, 1024, 1025, 2048, 2049, 4096, 4097, 16000 })
			for (const uint64_t more : { 0, 1, 1048575 })
				compare(OldSettings(size * 1048576 + more), NewSettings(size * 1048576 + more), std::to_string(size));
	}

	void testSaving(const std::string& path, const std::string& oldPath)
	{
		for (int i = 0; i < 1500; ++i)
		{
			std::filesystem::remove(path);
			std::filesystem::remove(oldPath);
			OldSettings old(0);
			NewSettings now(0);
			for (size_t count = generator() % 8; count > 0; --count)
				change(old, now);
			compare(old, now, "changes");

			const bool isOldSaved = old.saveFile(oldPath);
			CHECK(now.saveFile(path) == (isOldSaved ? ES_SETTINGS_SAVED : ES_SETTINGS_UNCHANGED), path);
			CHECK(readFile(path) == readFile(oldPath), readFile(path) + " / " + readFile(oldPath));
			CHECK(now.saveFile(path) == ES_SETTINGS_UNCHANGED && !old.saveFile(oldPath), path);
			if (!isOldSaved)
				continue;

			OldSettings oldAgain(0);
			NewSettings again(0);
			CHECK(oldAgain.loadFile(oldPath) && again.loadFile(path), readFile(path));
			compare(oldAgain, again, readFile(path));
			struct stat info{};
			CHECK(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, path);
		}

		NewSettings settings(0);
		CHECK(settings.set("a", ES_SETTING_TEXT, 0, "b"), path);
		CHECK(settings.saveFile(path + "/none") == ES_SETTINGS_FAILED && settings.saveFile(path) == ES_SETTINGS_SAVED, path);
	}

	// Files that somebody wrote
	void testReading(const std::string& path)
	{
		for (int i = 0; i < 5000; ++i)
		{
			std::string data = pick({ "", "<?xml version=\"1.0\"?>\n" }) + pick({ "<config>", "<config>", "<config>", "" });
			for (size_t count = 1 + generator() % 5; count > 0; --count)
			{
				data += "<" + pick({ "bool", "int", "float", "string", "other" }) + pick({ "", " name=\"a\"", " name='b'", " name='VSync'", " name='UseCustomCollectionsSystem'" });
				data += " value='" + pick({ "", "true", "True", "yes", "1", "false", "no", "0", "12", "-12", "+7", " 8 ", "0x1F", "-0xff", "99999999999", "-99999999999", "0xFFFFFFFFF", "1.5", "1,5", "-1e3", "1e99", ".5", "x", "a&amp;b", "&#233;", "a\nb" }) + "'/>\n";
			}
			data += generator() % 10 ? (data.find("<config>") != std::string::npos ? "</config>" : "") : pick({ "<", "</a>", "text" });
			std::ofstream(path, std::ios::binary) << data;

			OldSettings old(0);
			NewSettings now(0);
			CHECK(now.loadFile(path) == old.loadFile(path), data);
			compare(old, now, data);
			CHECK(now.saveFile(path) == ES_SETTINGS_UNCHANGED, data);
		}
	}
}

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-settings-parity-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	testFirstValues();
	testSaving(folder + "/new.cfg", folder + "/old.cfg");
	testReading(folder + "/new.cfg");
	std::filesystem::remove_all(folder);

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
