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

#include "MathExprInternal.h"

namespace Reference
{
	Expression* parseConditionalExpression(const std::string& input)
	{
		Expression* expression = new Expression;

		// Find the position of the first '?'

		bool inQuote = false;
		bool inChar = false;
		int parenth = 0;

		size_t conditionEnd = 0;
		while (true)
		{
			char c = input[conditionEnd];
			if (c == 0)
			{
				expression->expression = input;
				return expression;
			}

			if (c == '\"' && !inChar)
				inQuote = !inQuote;
			else if (c == '\'' && !inQuote)
				inChar = !inChar;
			else if (c == '?' && !inQuote && !inChar)
				break;

			conditionEnd++;
		}

		// size_t conditionEnd = input.find('?');
		if (conditionEnd != std::string::npos)
		{
			size_t start = conditionEnd > 0 ? conditionEnd - 1 : conditionEnd;

			inQuote = false;
			inChar = false;
			parenth = 0;

			bool foundVar = false;
			bool exitOnCloseP = false;

			while (start > 0 && isspace(input[start]))
				start--;

			while (start > 0)
			{
				char c = input[start];

				if (c == '\"' && !inChar)
					inQuote = !inQuote;
				else if (c == '\'' && !inQuote)
					inChar = !inChar;
				else if (c == '(' && !inQuote && !inChar)
				{
					parenth--;
					if (parenth < 0)
						break;
					else if (parenth == 0 && exitOnCloseP)
						break;
				}
				else if (c == ')' && !inQuote && !inChar)
				{
					if (parenth == 0 && !foundVar)
						exitOnCloseP = true;

					parenth++;
				}

				start--;
				if (input[start] == '(' && parenth == 0)   // start > 0 before the decrement
				{
					start++;
					break;
				}
			}

			// Extract the condition part
			expression->expression = Utils::String::trim(input.substr(start, conditionEnd - start));

			size_t truePartEnd = std::string::npos;

			inQuote = false;
			inChar = false;
			parenth = 0;

			int condCount = 0;

			const char* chars = input.c_str();
			size_t idx = conditionEnd + 1;
			while (true)
			{
				char c = *(chars + idx);
				if (c == 0)
					break;

				if (c == '\"' && !inChar)
					inQuote = !inQuote;
				else if (c == '\'' && !inQuote)
					inChar = !inChar;
				else if (c == '(' && !inQuote && !inChar)
					parenth++;
				else if (c == ')' && !inQuote && !inChar)
					parenth--;
				else if (c == '?' && !inQuote && !inChar && parenth == 0)
					condCount++;
				else if (c == ':' && !inQuote && !inChar && parenth == 0)
				{
					if (condCount <= 0)
					{
						truePartEnd = idx;
						break;
					}

					condCount--;
				}

				idx++;
			}

			if (truePartEnd == std::string::npos)
				return expression;

			std::string truePart = Utils::String::trim(input.substr(conditionEnd + 1, truePartEnd - conditionEnd - 1));
			expression->truePart = parseConditionalExpression(truePart);

			size_t falsePartStart = truePartEnd + 1;
			size_t falsePartEnd = falsePartStart;

			while (falsePartEnd < input.size() && isspace(input[falsePartEnd]))
				falsePartEnd++;

			inQuote = false;
			inChar = false;
			parenth = 0;
			condCount = 0;

			while (falsePartEnd < input.size())
			{
				char c = input[falsePartEnd];
				if (c == 0)
					break;

				if (c == '\"' && !inChar)
					inQuote = !inQuote;
				else if (c == '\'' && !inQuote)
					inChar = !inChar;
				else if (c == '(' && !inQuote && !inChar)
					parenth++;
				else if (c == ')' && !inQuote && !inChar)
				{
					parenth--;
					if (parenth < 0)
						break;
				}
				else if (c == '?' && !inQuote && !inChar && parenth == 0)
					condCount++;
				else if (c == ':' && !inQuote && !inChar && parenth == 0)
				{
					if (condCount <= 0)
					{
						falsePartEnd = idx;
						break;
					}
					condCount--;
				}

				falsePartEnd++;
			}

			std::string falsePart = Utils::String::trim(input.substr(falsePartStart, falsePartEnd - falsePartStart));
			expression->falsePart = parseConditionalExpression(falsePart);

			// Store the full original expression
			expression->fullExpression = Utils::String::trim(input.substr(start, falsePartEnd - start));
		}
		else
			expression->expression = input;

		return expression;
	}
}   // namespace Reference
