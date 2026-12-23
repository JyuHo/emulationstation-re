// Compares the INI files of es-launcher in Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/IniFile.h"
#include "util/IniFile.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>

namespace
{
	using New = es::launcher::util::IniFile;
	using Old = es::launcher::reference::IniFile;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string randomSection()
	{
		return pick({ "", "Main", "main", "GPU", "Pad 1", "a]b", "\xC3\xA9" });
	}

	std::string randomKey()
	{
		return pick({ "", "A", "a", "Key", "Key 2", "[x", "\"q\"", "\xFF" });
	}

	std::string randomValue()
	{
		return pick({ "", "1", "two words", "a = b", "# c", "[v]", "\"C:\\\\x\"", "\xC3\xA9" });
	}

	std::string randomLine()
	{
		const std::string blank = pick({ "", "", " ", "\t", "\r" });
		switch (generator() % 6)
		{
		case 0:
			return blank + "[" + blank + randomSection() + "]" + blank;
		case 1:
			return blank + pick({ "", "; c", "#d = 1", "text", "[", "[]", "]", "=", "= 1", "[a", "\r x" }) + blank;
		default:
			return blank + randomKey() + blank + "=" + blank + randomValue() + blank;
		}
	}

	std::string randomFile()
	{
		std::string text = pick({ "", "", "", "\xEF\xBB\xBF", "\xEF\xBB" });
		for (size_t count = generator() % 14; count > 0; --count)
			text += randomLine() + pick({ "\n", "\n", "\r\n", "\n\n" });
		return generator() % 4 == 0 ? text + randomLine() : text;
	}

	void change(New& ini, Old& old)
	{
		const std::string section = randomSection();
		const std::string key = randomKey();
		switch (generator() % 8)
		{
		case 0:
			ini.remove(section, key);
			old.remove(section, key);
			break;
		case 1:
			ini.removeSection(section);
			old.removeSection(section);
			break;
		case 2:
			ini.addSection(section);
			old.addSection(section);
			break;
		case 3:
			ini.setSeparator("=");
			old.setSeparator("=");
			break;
		default:
			const std::string value = randomValue();
			ini.set(section, key, value);
			old.set(section, key, value);
		}
	}

	void compare(const New& ini, const Old& old, const std::string& text)
	{
		CHECK(ini.toString() == old.toString(), text);
		const std::string section = randomSection();
		const std::string key = randomKey();
		CHECK(ini.get(section, key) == old.get(section, key), text);
		CHECK(ini.hasSection(section) == old.hasSection(section), text);
		CHECK(ini.entries(section) == old.entries(section), text);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
	{
		const std::string text = randomFile();
		New ini = New::parse(text);
		Old old = Old::parse(text);
		compare(ini, old, text);
		for (size_t count = generator() % 6; count > 0; --count)
		{
			change(ini, old);
			compare(ini, old, text);
		}
	}

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
