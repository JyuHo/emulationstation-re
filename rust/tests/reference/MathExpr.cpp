// Source: http://www.daniweb.com/software-development/cpp/code/427500/calculator-using-shunting-yard-algorithm#
// Source2: https://github.com/bamos/cpp-expression-parser
// Author: Jesse Brown
// Modifications: Brandon Amos
// Modifications: www.K3A.me (changed token class, float numbers, added support for boolean operators, added support for strings)
// Licence: MIT

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <math.h>
#include <stdio.h>
#include <set>
#include <functional>
#include <algorithm>

#include "MathExpr.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "utils/TimeUtil.h"
#include "math/Misc.h"
#include "LocaleES.h"
#include "HtmlColor.h"
#include "Settings.h"

namespace Reference
{
	std::string addStringQuotes(const std::string& value)
	{
		return value.size() > 1 && value[0] == '"' && value[value.size() - 1] == '"' ? value : "\"" + value + "\"";
	}
	std::string removeStringQuotes(const std::string& value)
	{
		return value.size() > 1 && value[0] == '"' && value[value.size() - 1] == '"' ? value.substr(1, value.size() - 2) : value;
	}

	typedef std::vector<std::string> Args;
	typedef std::tuple<std::string, int> MethodSignature;   // Name, then argument count

	std::string firstFile(const Args& args)
	{
		for (auto arg : args)
			if (Utils::FileSystem::exists(removeStringQuotes(arg)))
				return arg;

		return addStringQuotes("");
	}

	double MathExpr::Value::toNumber()
	{
		if (isToken())
			return 0;
		if (isNumber())
			return number;

		number = atof(string.c_str());
		type |= NUMBER;

		return number;
	}

	std::string MathExpr::Value::toString()
	{
		if (isToken())
			return string;
		if (isString())
			return string;

		if (number == (double)(long long)number)   // was an int, that is too small for a color
			string = std::to_string((long long)number);
		else
		{
			char str[400];   // it was 16: too short from 100 million on
			sprintf(str, "%f", number);
			string = str;
		}

		type |= STRING;

		return string;
	}

	int iscolor(char const* _String, char** _EndPtr)
	{
		static std::set<char> xplimiter = { '\0', ' ', (char)160, '&', '|', '>', '<', '=', '!', '+', '-', '*', '^', '!', '/', '?', ':', '{', '}', '(', ')', '$', '.', '\'', '\"' };

		int endDelimiter = 0;
		while (true)
		{
			if (xplimiter.find(_String[endDelimiter]) != xplimiter.cend())
				break;

			endDelimiter++;
		}

		if (endDelimiter == 0)
			return false;

		*_EndPtr = (char*)(_String + endDelimiter);
		const char* colorEndPos = strstr(_String, *_EndPtr);
		if (colorEndPos == nullptr)
			return false;

		return Reference::HtmlColor::isHtmlColor(colorEndPos);
	}

	static void assert_throw(bool test)
	{
		if (!test)
			throw std::domain_error("assert");
	}

	void MathExpr::performUnitTests()
	{
		Reference::MathExpr::ValueMap map;
		map["game:gametime"] = 10;
		map["game.duration"] = 5;

		// Variables without { } blocks
		auto test = Reference::MathExpr::evaluate("{game:gametime} == 0 ? \"never\".upper() : ({game:gametime}.tostring() + 5.tostring() + \" sec\").upper()", &map);
		;

		auto val = Reference::MathExpr::evaluate("game.duration.tostring()", &map);
		assert_throw(val.type == 4 && val.string == "5");

		val = Reference::MathExpr::evaluate("\"toto\".startswith(\"to\")", &map);
		assert_throw(val.type == 2 && val.number == 1);

		val = Reference::MathExpr::evaluate("\"c:/testpath/toto.zip\".filename()", &map);
		assert_throw(val.type == 4 && val.string == "toto.zip");

		val = Reference::MathExpr::evaluate("\"c:/testpath/toto.zip\".directory().filename()", &map);
		assert_throw(val.type == 4 && val.string == "testpath");

		val = Reference::MathExpr::evaluate("tostring(game.duration).upper().lower().tointeger().tostring()", &map);
		assert_throw(val.type == 4 && val.string == "5");

		val = Reference::MathExpr::evaluate("upper(lower(tostring(game.duration + 5))).tointeger().tostring()", &map);
		assert_throw(val.type == 4 && val.string == "10");

		val = Reference::MathExpr::evaluate("tostring(0.5)", &map);
		assert_throw(val.type == 4 && val.string == "0.500000");

		val = Reference::MathExpr::evaluate("{game:gametime} == 0 ? \"never\".upper() : ({game:gametime}.tostring() + \" sec\").upper()", &map);
		assert_throw(val.type == 4 && val.string == "10 SEC");

		// Variables with $
		val = Reference::MathExpr::evaluate("${game:gametime} == 0 ? \"never\" : (${game:gametime}.tostring() + \" sec\")", &map);
		assert_throw(val.type == 4 && val.string == "10 sec");

		// Cascaded methods
		val = Reference::MathExpr::evaluate("upper({game:gametime} == 0 ? \"never\" : ({game:gametime}.tostring() + \" sec\"))", &map);
		assert_throw(val.type == 4 && val.string == "10 SEC");

		// Cascaded condition
		val = Reference::MathExpr::evaluate("(5 + (6 < 10 ? 3 + 2 == 5 ? 1 : 0 : 10)).tostring()", &map);
		assert_throw(val.type == 4 && val.string == "6");

		val = Reference::MathExpr::evaluate("lower(tostring({game:gametime}))", &map);
		assert_throw(val.type == 4 && val.string == "10");

		val = Reference::MathExpr::evaluate("!empty(\"Alien Syndrome\") ? upper(\"test\") : \"\"");
		assert_throw(val.type == 4 && val.string == "TEST");

		// Several conditions in the same expression
		val = Reference::MathExpr::evaluate("({game:gametime} > 5 ? 1 : 2) + ({game:gametime} > 50 ? 10 : 20)", &map);
		assert_throw(val.type == 2 && val.number == 21);
	}
}   // namespace Reference
