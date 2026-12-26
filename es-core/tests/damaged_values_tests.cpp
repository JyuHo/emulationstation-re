// Values and files that are not as usual: colors computed by the themes, wrong expressions, damaged gzip data,
// files of one or two bytes. Built with -DES_TESTS=ON, run with ctest.

#include "Paths.h"
#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/MathExpr.h"
#include "utils/StringUtil.h"
#include "utils/ZipFile.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;
bool Settings::_ClockMode12 = false;

Settings* Settings::getInstance()
{
	return nullptr;
}

bool Settings::getBool(const std::string&)
{
	return false;
}

std::string Settings::getString(const std::string&)
{
	return "";
}

void Paths::loadCustomConfiguration(bool)
{
}

namespace
{
	int failures = 0;

	void check(int line, bool result, const char* text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, text);
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	std::string evaluate(const char* expression)
	{
		return Utils::MathExpr::evaluate(expression).toString();
	}

	void testExpressions()
	{
		CHECK(evaluate("1 ? 5 : 6") == "5");
		CHECK(evaluate("0 ? 5 : (1 ? 7 : 8)") == "7");
		// white, and other numbers too large for an int
		CHECK(evaluate("4294967295 + 0") == "4294967295");
		CHECK(evaluate("4294967295 - 4294967296") == "-1");
		CHECK(evaluate("1000000000000 * 10") == "10000000000000");
		CHECK(evaluate("5 / 2") == "2.500000");

		// a ':' too many: only the end matters
		for (const char* wrong : { "1 ? 2 : 3 : 4", "1 ? 2 : 3 : 4 ? 5 : 6", "a ? b ? c : d : e : f", "? :", "1 ? : :" })
		{
			try
			{
				evaluate(wrong);
			}
			catch (const std::exception&)
			{
			}
		}
	}

	void testFiles(const fs::path& file)
	{
		for (const std::string text : { "", "7", "42", "abc", "a long text" })
		{
			std::ofstream(file, std::ios::binary) << text;
			CHECK(Utils::FileSystem::readAllText(file.string()) == text);
			CHECK(Utils::FileSystem::readAllLines(file.string()).size() == (text.empty() ? 0 : 1));
		}

		std::ofstream(file, std::ios::binary) << "\xEF\xBB\xBF"
		                                         "7";
		CHECK(Utils::FileSystem::readAllText(file.string()) == "7");
	}

	void testGzip()
	{
		const std::string header("\x1F\x8B\x08\0\0\0\0\0\0\x03", 10);
		const std::string end(8, '\0');
		std::string out;

		// "hello", then an empty text
		CHECK(Utils::Zip::ZipFile::gunzip(header + std::string("\xCB\x48\xCD\xC9\xC9\x07\0", 7) + end, out) && out == "hello");
		CHECK(Utils::Zip::ZipFile::gunzip(header + std::string("\x03\0", 2) + end, out) && out.empty());

		// 100,000 times the same letter, that takes less than 200 bytes
		std::string packed = "\xED\xC1\x01\x01";
		CHECK(!Utils::Zip::ZipFile::gunzip(header + packed + end, out));

		// data cut anywhere, or made of anything: refused or read, but always over
		unsigned int next = 20261226;
		for (int i = 0; i < 20000; ++i)
		{
			std::string data;
			for (int length = i % 40; length > 0; --length)
			{
				next = next * 1103515245 + 12345;
				data += static_cast<char>(next >> 16);
			}
			out.clear();
			Utils::Zip::ZipFile::gunzip(header + data + end, out);
			CHECK(out.size() <= (data.size() + 1) * 1032 + 32768);
		}
	}

	void testTexts()
	{
		CHECK(Utils::String::startsWithIgnoreCase("Zelda", "zel"));
		CHECK(Utils::String::startsWithIgnoreCase("Zelda", "ZELDA"));   // it was read after its end
		CHECK(Utils::String::startsWithIgnoreCase("Zelda", ""));
		CHECK(!Utils::String::startsWithIgnoreCase("Zel", "Zelda"));
		CHECK(!Utils::String::startsWithIgnoreCase("Mario", "zel"));
	}
}   // namespace

int main(int, char** argv)
{
	const fs::path file = fs::absolute(argv[0]).parent_path() / ("es-values-tests-" + std::to_string(getpid()));
	testExpressions();
	testFiles(file);
	fs::remove(file);
	testGzip();
	testTexts();

	if (failures == 0)
		std::puts("all tests passed");

	return failures == 0 ? 0 : 1;
}
