// Compares the YAML files of es-launcher in Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/YamlFile.h"
#include "util/YamlFile.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>
#include <vector>

namespace
{
	using New = es::launcher::util::YamlFile;
	using Old = es::launcher::reference::YamlFile;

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

	std::string randomKey()
	{
		return pick({ "Core", "Video", "A", "a", "b c", "Null", "a: b", "", "x\"y", "it's", "\xC3\xA9" });
	}

	std::string randomValue()
	{
		return pick({ "", "1", "two words", "Null", "TRUE", "a: b", "# c", "x #y", "\"q\\n\\\"\"", "'it''s'", "'a''", "\"a\\\"", "{}", "[]", "[1, 2]", "|", ">-", "- 1", "c:\\x", "a:", "\ta", "\xC3\xA9 " });
	}

	std::string randomLine(size_t& indent)
	{
		if (generator() % 3 == 0)
			indent = generator() % 5 * 2;
		else if (generator() % 3 == 0)
			indent += 2;
		else if (generator() % 9 == 0)
			++indent;
		const std::string line(indent, ' ');
		switch (generator() % 9)
		{
		case 0:
			return line + pick({ "", "# c", "---", "...", "text", "-", "- 1", "- a: b", "\t", ":", ": 1", "\"a", "'a': ", "\"a\"b: 1", "\r" });
		case 1:
			return line + pick({ "\"a: b\"", "'it''s'", "\"x\\\"y\"", "'a' " }) + ":" + pick({ "", " ", " 1" });
		case 2:
		case 3:
			return line + randomKey() + ":";
		default:
			return line + randomKey() + ":" + pick({ " ", " ", "  ", "" }) + randomValue() + pick({ "", "", " ", "\t" });
		}
	}

	std::string randomFile()
	{
		std::string text = pick({ "", "", "", "\xEF\xBB\xBF" });
		size_t indent = 0;
		for (size_t count = generator() % 16; count > 0; --count)
			text += randomLine(indent) + pick({ "\n", "\n", "\n", "\r\n", "\n\n" });
		return generator() % 4 == 0 ? text + randomLine(indent) : text;
	}

	void compare(const New& yaml, const Old& old, const std::string& text)
	{
		const std::string a = randomKey();
		const std::string b = randomKey();
		CHECK(yaml.toString() == old.toString(), text);
		CHECK(yaml.get({ a }) == old.get({ a }) && yaml.get({ a, b }) == old.get({ a, b }), text);
		CHECK(yaml.keys({}) == old.keys({}) && yaml.keys({ a }) == old.keys({ a }), text);
		CHECK(yaml.keys({ a, b }) == old.keys({ a, b }), text);
		for (const std::string& key : old.keys({}))
			for (const std::string& child : old.keys({ key }))
				CHECK(yaml.get({ key, child }) == old.get({ key, child }), text);
	}

	template <typename File>
	void change(File& yaml, size_t kind, const std::vector<std::string>& keys, const std::string& value)
	{
		const typename File::Path paths[] = { { keys[0] }, { keys[0], keys[1] }, { keys[0], keys[1], keys[2] } };
		const typename File::Path path = paths[kind % 3];
		switch (kind / 3 % 5)
		{
		case 0:
			yaml.remove(path);
			break;
		case 1:
			yaml.addMap(path);
			break;
		case 2:
			yaml.setRaw(path, value);
			break;
		default:
			yaml.set(path, value);
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
	{
		const std::string text = randomFile();
		New yaml = New::parse(text);
		Old old = Old::parse(text);
		compare(yaml, old, text);
		for (size_t count = generator() % 6; count > 0; --count)
		{
			const std::vector<std::string> keys{ randomKey(), randomKey(), randomKey() };
			const std::string value = randomValue();
			const size_t kind = generator() % 15;
			change(yaml, kind, keys, value);
			change(old, kind, keys, value);
			CHECK(New::quote(value) == Old::quote(value), value);
			compare(yaml, old, text);
		}
	}

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
