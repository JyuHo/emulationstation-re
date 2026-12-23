// Compares the expressions and the colors of the themes computed in Rust, through Utils::MathExpr and
// Utils::HtmlColor, with the C++ code they replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/HtmlColor.h"
#include "reference/MathExpr.h"
#include "utils/FileSystemUtil.h"
#include "utils/HtmlColor.h"
#include "utils/MathExpr.h"
#include "Log.h"
#include "Settings.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

// What the functions of the expressions need from the rest of ES. Both sides call the same functions.
bool Settings::_ClockMode12 = false;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel level) : mLevel(level) {}
Log::~Log() {}

std::ostringstream& Log::stream()
{
	static std::ostringstream none;
	return none;
}

bool Utils::FileSystem::exists(const std::string& _path, bool)
{
	return _path.size() % 2 == 1;
}

bool Utils::FileSystem::isDirectory(const std::string& _path)
{
	return _path.empty();
}

unsigned long long Utils::FileSystem::getFileSize(const std::string& _path)
{
	return _path.size() * 1000000ULL;
}

std::string Utils::FileSystem::kiloBytesToString(unsigned long size)
{
	return std::to_string(size) + " KB";
}

std::string Utils::FileSystem::megaBytesToString(unsigned long size)
{
	return std::to_string(size) + " MB";
}

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	const std::string& pick(const std::vector<std::string>& list)
	{
		return list[generator() % list.size()];
	}

	// The value of an expression, or the error, in one text
	template <typename Expr>
	std::string describe(const std::string& text, typename Expr::ValueMap* vars, bool asColor)
	{
		try
		{
			typename Expr::Value value = Expr::evaluate(text.c_str(), vars, asColor);
			char number[64];
			std::snprintf(number, sizeof(number), "%a", value.number);
			const std::string result = std::to_string(value.type) + "|" + number + "|" + value.string;
			// the values change when they are read
			std::snprintf(number, sizeof(number), "%a", value.toNumber());
			return result + "|" + number + "|" + value.toString();
		}
		catch (const std::domain_error& e)
		{
			return std::string("error: ") + e.what();
		}
	}

	template <typename Expr>
	typename Expr::ValueMap variables()
	{
		typename Expr::ValueMap vars;
		vars["game:gametime"] = 10;
		vars["game.duration"] = 5.25;
		vars["game:name"] = "Zelda (Europe)";
		vars["quoted"] = "\"it\"";
		vars["number"] = "12.5 px";
		vars["empty"] = "";
		vars["date"] = "19941121T183005";
		vars["path"] = "/ROMs/gb/Some Game.v1.zip";
		vars["accent"] = "\xC3\x89t\xC3\xA9 ?";
		vars["nothing"] = typename Expr::Value();
		typename Expr::Value both(7.5);
		both.toString();
		vars["both"] = both;
		return vars;
	}

	Reference::MathExpr::ValueMap oldVars = variables<Reference::MathExpr>();
	Utils::MathExpr::ValueMap newVars = variables<Utils::MathExpr>();
	int values = 0;
	int errors = 0;

	void testExpression(const std::string& text, bool withVars, bool asColor)
	{
		const std::string expected = describe<Reference::MathExpr>(text, withVars ? &oldVars : nullptr, asColor);
		const std::string result = describe<Utils::MathExpr>(text, withVars ? &newVars : nullptr, asColor);
		++(expected.compare(0, 6, "error:") == 0 ? errors : values);
		CHECK(result == expected, text + "\" -> \"" + result + "\" instead of \"" + expected);
	}

	void testExpression(const std::string& text)
	{
		testExpression(text, true, false);
		testExpression(text, false, false);
		testExpression(text, true, true);
	}

	const std::vector<std::string> OPERANDS = {
		"0", "1", "2", "3.5", "0.25", "10", "007", "0x1F", "1e3", "\"\"", "\"a\"", "'b'", "\"12\"", "\"a b\"", "\"x?y:z\"", "\"(,)\"", "'\"'", "\" 1.5e1z\"",
		"{game:gametime}", "${game:gametime}", "game.duration", "{game:name}", "quoted", "number", "empty", "date", "path", "{accent}", "both", "true", "false", "nothing", "unknown", "{no such}"
	};
	const std::vector<std::string> OPERATORS = { " + ", "+", " - ", "-", "*", " / ", "^", " == ", "==", " != ", " > ", ">=", " < ", "<=", " && ", "||", " & ", "|", " << ", ">>", " and ", " or ", " ! ", "=", "%" };
	const std::vector<std::string> UNARY = { "", "", "", "", "!", "-", "+", " " };
	const std::vector<std::string> CALLS = {
		"upper", "lower", "Trim", "proper", "tostring", "tointeger", "toboolean", "empty", "exists", "isdirectory", "getextension", "filename", "stem", "directory", "filesize", "filesizekb", "filesizemb",
		"translate", "translatelist", "default", "year", "month", "day", "elapsed", "date", "time", "expandseconds", "formatseconds", "unknown"
	};
	const std::vector<std::string> CALLS_OF_TWO = { "contains", "startswith", "endswith", "inlist", "min", "max", "firstfile", "clamp" };

	std::string randomExpression(int depth)
	{
		if (depth <= 0)
			return pick(UNARY) + pick(OPERANDS);

		const auto part = [depth]
		{ return randomExpression(depth - 1 - static_cast<int>(generator() % 2)); };
		switch (generator() % 9)
		{
		case 0:
		case 1:
			return part() + pick(OPERATORS) + part();
		case 2:
			return "(" + part() + ")";
		case 3:
			return "(" + part() + pick(OPERATORS) + part() + ")";
		case 4:
			return part() + " ? " + part() + " : " + part();
		case 5:
			return "(" + part() + "?" + part() + ":" + part() + ")";
		case 6:
			return pick(CALLS) + "(" + part() + ")";
		case 7:
			return (generator() % 2 ? pick(OPERANDS) : "(" + part() + ")") + "." + pick(CALLS) + "()";
		default:
			return generator() % 2 ? pick(CALLS_OF_TWO) + "(" + part() + ", " + part() + ")" : pick(OPERANDS) + "." + pick(CALLS_OF_TWO) + "(" + part() + ")";
		}
	}

	// Too large for an int, which has no defined result with these operators
	bool isUndefined(const std::string& text)
	{
		const bool bits = text.find("<<") != std::string::npos || text.find(">>") != std::string::npos || text.find('&') != std::string::npos || text.find('|') != std::string::npos;
		return bits && (text.find_first_of("^*") != std::string::npos || text.find("<<") != std::string::npos);
	}

	void testExpressions()
	{
		for (const char* text : { "", " ", "0", "!1", "1", "!0", "\"\"", "\"", "'", "(", ")", "()", "?", ":", "1 ?", "1 ? 2", "1 ? 2 :", "? 1 : 2", "1 ? 2 : 3 : 4", "a(", "a(b", ".upper()", "\"a\".upper", "upper(,)", "upper()", "(1)(2)", "1 2", "1.5.5",
		         "3000000000 + 1", "\"a\" + 1234567890123", "1/0", "0/0", "(0-1)^0.5", "2^1024", "\"nan\" * 1", "\"-inf\" + 0 - 1 * \"inf\"", "0.0000005 + \"\"", "\"\" + 0.0078125", "\"\" + 0.0234375", "max(min(1,2),3)", "{game:name", "$", "}", "${", "#", "1 #", "red", "#FF0000", "FF0000", "1 ? #FF0000 : blue", "0 ? #FF0000 : blue", "12345678", "#12345678 ", "transparent" })
			testExpression(text);

		const std::string soup = "0159.\"'(){}$?:,!+-*/^<>=&| \tabupper_#\xC3\xA9";
		for (int i = 0; i < 150000; ++i)
		{
			std::string text = randomExpression(1 + i % 4);
			if (i % 5 == 4)   // a mistake
				for (size_t count = 1 + generator() % 3; count > 0; --count)
				{
					const size_t at = generator() % text.size();
					if (generator() % 2)
						text[at] = soup[generator() % soup.size()];
					else
						text.insert(at, 1, soup[generator() % soup.size()]);
				}
			else if (i % 25 == 3)
			{
				text.clear();
				for (size_t count = 1 + generator() % 12; count > 0; --count)
					text += soup[generator() % soup.size()];
			}

			if (!isUndefined(text))
				testExpression(text, i % 7 != 0, i % 3 == 0);
		}
		CHECK(values > 20000 && errors > 20000, std::to_string(values) + ", " + std::to_string(errors));
	}

	void testColor(const std::string& text)
	{
		CHECK(Utils::HtmlColor::parse(text) == Reference::HtmlColor::parse(text), text);
		CHECK(Utils::HtmlColor::isHtmlColor(text) == Reference::HtmlColor::isHtmlColor(text), text);
		testExpression(text, false, true);
	}

	void testColors()
	{
		for (const char* text : { "", "transparent", "red", "yellowgreen", "aliceblue", "rebeccapurple", "nocolor", "abcdef", "ABCDEF", "#", "#abcdef", "#abcdef12", "#abcde", "zzzzzz", "ZZZZZZ", "12 456" })
			testColor(text);

		const std::string digits = "0123456789abcdefABCDEF#g ";
		for (int i = 0; i < 50000; ++i)
		{
			std::string text = i % 2 ? "#" : "";
			for (size_t count = 5 + generator() % 5; count > 0; --count)
				text += digits[generator() % (i % 5 ? 22 : digits.size())];
			testColor(text);
		}
	}
}   // namespace

int main()
{
	Utils::MathExpr::performUnitTests();
	Reference::MathExpr::performUnitTests();
	testExpressions();
	testColors();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
