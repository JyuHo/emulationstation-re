// Source: http://www.daniweb.com/software-development/cpp/code/427500/calculator-using-shunting-yard-algorithm#
// Source2: https://github.com/bamos/cpp-expression-parser
// Author: Jesse Brown
// Modifications: Brandon Amos
// Modifications: www.K3A.me (changed token class, float numbers, added support for boolean operators, added support for strings)
// Licence: MIT

#include <cstdlib>      // shunting-yard step
#include <iostream>     // shunting-yard step
#include <sstream>      // shunting-yard step
#include <stdexcept>    // shunting-yard step
#include <math.h>       // shunting-yard step
#include <stdio.h>      // shunting-yard step
#include <set>          // shunting-yard step
#include <functional>   // shunting-yard step
#include <algorithm>    // shunting-yard step

#include "MathExpr.h"          // shunting-yard step
#include "utils/StringUtil.h"        // RPN token
#include "utils/FileSystemUtil.h"    // shunting-yard step
#include "utils/TimeUtil.h"          // shunting-yard step
#include "math/Misc.h"         // shunting-yard step
#include "LocaleES.h"          // shunting-yard step
#include "HtmlColor.h"   // shunting-yard step
#include "Settings.h"          // shunting-yard step

#include "MathExprInternal.h"

namespace Reference
{
	// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed operator table
	std::map<std::string, int> opPrecedence = {   // RPN token
		{ "(", -10 }, { "&&", -2 }, { "||", -3 }, { ">", -1 }, { ">=", -1 }, { "<", -1 }, { "<=", -1 }, { "==", -1 },
		{ "!=", -1 }, { "<<", 1 }, { ">>", 1 }, { "+", 2 }, { "-", 2 }, { "*", 3 }, { "/", 3 }, { "^", 4 }, { "!", 5 }, { "&", -2 }, { "|", -3 }
	};

	MathExpr::ValuePtrQueue MathExpr::toRPN(const char* expr, ValueMap* vars, bool asColor)
	{
		ValuePtrQueue rpnQueue;
		std::stack<std::string> operatorStack;   // RPN token
		bool lastTokenWasOp = true;              // RPN token

		// In one pass, ignore whitespace and parse the expression into RPN
		// using Dijkstra's Shunting-yard algorithm.
		while (*expr && isspace(*expr))
			++expr;

		while (*expr)
		{
			char* colorEnd;
			if (asColor && iscolor(expr, &colorEnd))   // RPN token
			{
				const char* colorEndPos = strstr(expr, colorEnd);
				int color = (int)Reference::HtmlColor::parse(colorEndPos);
				rpnQueue.push(new Value(color));
				expr = colorEnd;
				lastTokenWasOp = false;   // RPN token
			}
			else if (isdigit(*expr))   // RPN token
			{
				// If the token is a number, add it to the output queue.
				char* nextChar = nullptr;
				double digit = strtod(expr, &nextChar);

				rpnQueue.push(new Value(digit));
				expr = nextChar;
				lastTokenWasOp = false;   // RPN token
			}
			else if (isvariablechar(*expr) || *expr == '{' || *expr == '$')   // RPN token
			{
				// If the function is a variable, resolve it and
				// add the parsed number to the output queue.
				if (!vars)                                                                         // RPN token
					throw std::domain_error("Detected variable, but the variable map is null.");   // RPN token

				std::stringstream ss;   // RPN token

				if (*expr == '$' && *(expr + 1) == '{')   // RPN token
					expr++;

				if (*expr == '{')   // RPN token
				{
					++expr;
					while (*expr != '}' && *expr != 0)
					{
						ss << *expr;
						++expr;
					}

					if (*expr == '}')   // RPN token
						expr++;
				}
				else
				{
					ss << *expr;
					++expr;
					while (isvariablechar(*expr) || (*expr) == '.')   // RPN token
					{
						ss << *expr;
						++expr;
					}
				}

				std::string key = ss.str();   // RPN token
				if (key == "true")            // RPN token
					rpnQueue.push(new Value(1));
				else if (key == "false")   // RPN token
					rpnQueue.push(new Value(0));
				else
				{
					ValueMap::iterator it = vars->find(key);
					if (it == vars->end())   // RPN token
					{
						if (key == "and")   // RPN token
						{
							if (lastTokenWasOp)   // RPN token
								rpnQueue.push(new Value(0));

							while (!operatorStack.empty() && opPrecedence["&&"] <= opPrecedence[operatorStack.top()])   // RPN token
							{
								rpnQueue.push(new Value(operatorStack.top(), TOKEN));   // RPN token
								operatorStack.pop();                                    // RPN token
							}
							operatorStack.push("&&");   // RPN token
							lastTokenWasOp = true;      // RPN token

							continue;
						}
						else if (key == "or")   // RPN token
						{
							if (lastTokenWasOp)
								rpnQueue.push(new Value(0));

							while (!operatorStack.empty() && opPrecedence["||"] <= opPrecedence[operatorStack.top()])
							{
								rpnQueue.push(new Value(operatorStack.top(), TOKEN));
								operatorStack.pop();
							}
							operatorStack.push("||");
							lastTokenWasOp = true;

							continue;
						}

						throw std::domain_error("Unable to find the variable '" + key + "'.");
					}

					rpnQueue.push(new Value(it->second));
				}

				lastTokenWasOp = false;
			}
			else if (*expr == '\'' || *expr == '"')
			{
				// It's a string value

				char startChr = *expr;

				std::stringstream ss;
				++expr;
				while (*expr && *expr != startChr)
				{
					ss << *expr;
					++expr;
				}
				if (*expr)
					expr++;

				rpnQueue.push(new Value(ss.str()));
				lastTokenWasOp = false;
			}
			else
			{
				// Otherwise, the variable is an operator or paranthesis.
				switch (*expr)
				{
				case '(':
					operatorStack.push("(");
					++expr;
					break;
				case ')':
					while (operatorStack.size() && operatorStack.top().compare("("))
					{
						rpnQueue.push(new Value(operatorStack.top(), TOKEN));
						operatorStack.pop();
					}
					if (operatorStack.size())
						operatorStack.pop();

					++expr;
					break;
				default:
				{
					// The token is an operator.
					//
					// Let p(o) denote the precedence of an operator o.
					//
					// If the token is an operator, o1, then
					//   While there is an operator token, o2, at the top
					//       and p(o1) <= p(o2), then
					//     pop o2 off the stack onto the output queue.
					//   Push o1 on the stack.
					std::stringstream ss;
					ss << *expr;
					++expr;
					while (*expr && !isspace(*expr) && !isdigit(*expr) && !isvariablechar(*expr) && *expr != '(' && *expr != ')' && *expr != '\"' && *expr != '\'' && *expr != '$' && *expr != '{' && *expr != '}')
					{
						ss << *expr;
						++expr;
					}

					ss.clear();
					std::string str;
					ss >> str;

					if (str.empty())
						continue;

					if (lastTokenWasOp)
					{
						// Convert unary operators to binary in the RPN.
						if (!str.compare("-") || !str.compare("+") || !str.compare("!"))
							rpnQueue.push(new Value(0));
						else
							throw std::domain_error("Unrecognized unary operator: '" + str + "'");
					}

					while (!operatorStack.empty() && opPrecedence[str] <= opPrecedence[operatorStack.top()])
					{
						rpnQueue.push(new Value(operatorStack.top(), TOKEN));
						operatorStack.pop();
					}
					operatorStack.push(str);
					lastTokenWasOp = true;
				}
				}
			}
			while (*expr && isspace(*expr))
				++expr;
		}
		while (!operatorStack.empty())
		{
			rpnQueue.push(new Value(operatorStack.top(), TOKEN));
			operatorStack.pop();
		}
		return rpnQueue;
	}
}   // namespace Reference
