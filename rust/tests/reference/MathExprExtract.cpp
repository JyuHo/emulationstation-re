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
	std::string reverseMethodToken(const std::string& input, int start)
	{
		static std::set<char> _operators = { ' ', '&', '|', '>', '<', '=', '!', '+', '-', '*', '^', '!', '/', '?', ':' };

		int src = start + 1;

		bool inQuote = false;
		bool inChar = false;
		int parenth = 0;
		int varcode = 0;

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
				parenth--;
			else if (c == ')' && !inQuote && !inChar)
				parenth++;
			else if (c == '{' && !inQuote && !inChar)
				varcode--;
			else if (c == '}' && !inQuote && !inChar)
				varcode++;
			else if (parenth == 0 && varcode == 0 && !inQuote && !inChar && _operators.find(c) != _operators.cend())
			{
				start++;
				return input.substr(start, src - start);
			}

			start--;
			if (start >= 0 && input[start] == '(' && parenth == 0)
			{
				start++;
				return input.substr(start, src - start);
			}
		}

		return input.substr(0, src);
	}

	std::vector<Method> extractMethods(const std::string& expression)
	{
		std::vector<Method> methods;

		bool insideString = false;
		bool insideChar = false;

		int nameStart = 0;

		for (int i = 0; i < (int)expression.size(); i++)
		{
			char currentChar = expression[i];

			if (currentChar == '"' && !insideChar)
				insideString = !insideString;
			else if (currentChar == '\'' && !insideString)
				insideChar = !insideChar;
			else if (currentChar == '(' && !insideString && !insideChar && i != nameStart)
			{
				Method currentMethod;
				currentMethod.name = Utils::String::toLower(expression.substr(nameStart, i - nameStart));

				// Method is an 'extension' method
				if (nameStart > 0 && expression[nameStart - 1] == '.')
				{
					auto token = reverseMethodToken(expression, nameStart - 2);
					if (!token.empty())
					{
						auto it = std::find_if(methods.begin(), methods.end(), [token](const Method& method)
						    { return method.fullExpression == token; });
						if (it != methods.end())
						{
							currentMethod.arguments.push_back(token);
							methods.erase(it);
							nameStart -= token.size() + 1;
						}
						else
						{
							currentMethod.arguments.push_back(token);
							nameStart -= token.size() + 1;
						}
					}
				}

				bool foundComma = false;

				int parenth = 0;
				int argStart = i + 1;
				for (int a = i + 1; a < (int)expression.size(); a++)
				{
					currentChar = expression[a];

					if (currentChar == '"' && !insideChar)
						insideString = !insideString;
					else if (currentChar == '\'' && !insideString)
						insideChar = !insideChar;
					else if (currentChar == ',' && !insideString && !insideChar)
					{
						foundComma = true;
						auto arg = Utils::String::trim(expression.substr(argStart, a - argStart));
						currentMethod.arguments.push_back(arg);
						argStart = a + 1;
					}
					else if (currentChar == '(' && !insideString && !insideChar)
						parenth++;
					else if (currentChar == ')' && !insideString && !insideChar)
					{
						if (parenth > 0)
							parenth--;
						else
						{
							if (a != argStart || foundComma)
							{
								auto arg = Utils::String::trim(expression.substr(argStart, a - argStart));
								currentMethod.arguments.push_back(arg);
							}

							currentMethod.fullExpression = expression.substr(nameStart, a - nameStart + 1);

							// Remove child methods
							auto it = methods.begin();
							while (it != methods.end())
							{
								if (currentMethod.fullExpression.find(it->fullExpression) != std::string::npos)
									it = methods.erase(it);
								else
									it++;
							}

							i = a;
							break;
						}
					}
				}

				if (currentMethod.fullExpression.empty())
					break;

				methods.push_back(currentMethod);
			}
			else if (!isvariablechar(currentChar) || currentChar == '.')
				nameStart = i + 1;
		}

		std::reverse(methods.begin(), methods.end());
		return methods;
	}
}   // namespace Reference
