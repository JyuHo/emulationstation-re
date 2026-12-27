// Source: http://www.daniweb.com/software-development/cpp/code/427500/calculator-using-shunting-yard-algorithm#
// Source2: https://github.com/bamos/cpp-expression-parser
// Author: Jesse Brown
// Modifications: Brandon Amos
// Modifications: www.K3A.me (changed token class, float numbers, added support for boolean operators, added support for strings)
// Licence: MIT

#include <cstdlib>      // evaluate operator
#include <iostream>     // RPN evaluation
#include <sstream>      // RPN evaluation
#include <stdexcept>    // evaluate operator
#include <math.h>       // evaluate operator
#include <stdio.h>      // evaluate operator
#include <set>          // evaluate operator
#include <functional>   // evaluate operator
#include <algorithm>    // evaluate operator

#include "MathExpr.h"          // evaluate operator
#include "utils/StringUtil.h"        // RPN evaluation
#include "utils/FileSystemUtil.h"    // evaluate operator
#include "utils/TimeUtil.h"          // evaluate operator
#include "math/Misc.h"         // evaluate operator
#include "LocaleES.h"          // evaluate operator
#include "HtmlColor.h"   // evaluate operator
#include "Settings.h"          // evaluate operator

#include "MathExprInternal.h"   // evaluate operator

namespace Reference                                                                          // evaluate operator
{                                                                                        // evaluate operator
	MathExpr::Value MathExpr::evaluate(const char* expr, ValueMap* vars, bool asColor)   // evaluate operator
	{
		std::string evalxp = evaluateMethods(expr, vars);   // RPN evaluation

		if (evalxp.empty())                         // RPN evaluation
			return MathExpr::Value();               // RPN evaluation
		else if (evalxp == "0" || evalxp == "!1")   // RPN evaluation
			return MathExpr::Value(0);              // RPN evaluation
		else if (evalxp == "1" || evalxp == "!0")   // RPN evaluation
			return MathExpr::Value(1);              // RPN evaluation
		else if (evalxp == "\"\"")                  // RPN evaluation
			return MathExpr::Value("");             // RPN evaluation

		// Convert to RPN with Dijkstra's Shunting-yard algorithm.
		ValuePtrQueue rpn = toRPN(evalxp.c_str(), vars, asColor);   // RPN evaluation

		// Evaluate the expression in RPN form.
		ValueStack evaluation;   // RPN evaluation

		while (!rpn.empty())   // RPN evaluation
		{
			Value* tok = rpn.front();   // RPN evaluation
			rpn.pop();                  // RPN evaluation

			if (tok->isToken())   // RPN evaluation
			{
				std::string str = tok->string;   // RPN evaluation

				if (evaluation.size() < 2)   // RPN evaluation
					throw std::domain_error("Invalid equation.");

				Value right = evaluation.top();
				evaluation.pop();
				Value left = evaluation.top();
				evaluation.pop();

				if (!str.compare("+") && left.isNumber())
					evaluation.push(left.number + right.toNumber());
				else if (!str.compare("+") && left.isString())
					evaluation.push(left.string + right.toString());
				else if (!str.compare("*"))
					evaluation.push(left.toNumber() * right.toNumber());
				else if (!str.compare("-"))
					evaluation.push(left.toNumber() - right.toNumber());
				else if (!str.compare("/"))
				{
					double r = right.toNumber();
					if (r == 0)
						evaluation.push(0);
					else
						evaluation.push(left.toNumber() / r);
				}
				else if (!str.compare("<<"))
					evaluation.push((int)left.toNumber() << (int)right.toNumber());   // NOLINT(bugprone-signed-bitwise): expression operator
				else if (!str.compare("^"))
					evaluation.push(pow(left.toNumber(), right.toNumber()));
				else if (!str.compare(">>"))
					evaluation.push((int)left.toNumber() >> (int)right.toNumber());   // NOLINT(bugprone-signed-bitwise): expression operator
				else if (!str.compare(">"))
					evaluation.push(left.toNumber() > right.toNumber());
				else if (!str.compare(">="))
					evaluation.push(left.toNumber() >= right.toNumber());
				else if (!str.compare("<"))
					evaluation.push(left.toNumber() < right.toNumber());
				else if (!str.compare("<="))
					evaluation.push(left.toNumber() <= right.toNumber());
				else if (!str.compare("&&"))
					evaluation.push(left.toNumber() && right.toNumber());
				else if (!str.compare("&"))
					evaluation.push((double)((int)left.toNumber() & (int)right.toNumber()));   // NOLINT(bugprone-signed-bitwise): expression operator
				else if (!str.compare("||"))
					evaluation.push(left.toNumber() || right.toNumber());
				else if (!str.compare("|"))
					evaluation.push((double)((int)left.toNumber() | (int)right.toNumber()));   // NOLINT(bugprone-signed-bitwise): expression operator
				else if (!str.compare("=="))
				{
					if (left.isNumber() && right.isNumber())
						evaluation.push(left.number == right.number);
					else if (left.isString() && right.isString())
						evaluation.push(left.string == right.string);
					else if (left.isString())
						evaluation.push(left.string == right.toString());
					else
						evaluation.push(left.toNumber() == right.toNumber());
				}
				else if (!str.compare("!="))
				{
					if (left.isNumber() && right.isNumber())
						evaluation.push(left.number != right.number);
					else if (left.isString() && right.isString())
						evaluation.push(left.string != right.string);
					else if (left.isString())
						evaluation.push(left.string != right.toString());
					else
						evaluation.push(left.toNumber() != right.toNumber());
				}
				else if (!str.compare("!"))
					evaluation.push(!right.toNumber());
				else
					throw std::domain_error("Unknown operator: " + left.toString() + " " + str + " " + right.toString() + ".");
			}
			else if (tok->isNumber() || tok->isString())
			{
				evaluation.push(*tok);
			}
			else
			{
				throw std::domain_error("Invalid token '" + tok->toString() + "'.");
			}

			delete tok;
		}

		if (evaluation.size() != 1)
			throw std::domain_error("Invalid evaluation.");

		return evaluation.top();
	}
}   // namespace Reference
