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
	// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed built-in method table
	std::map<MethodSignature, std::function<std::string(const Args&)>> _methods = {
	// method call
#include "utils/MathExprMethods.inc"   // method call
	};

	std::string MathExpr::evaluateMethods(const std::string& expr, ValueMap* vars)   // method call
	{
		std::string evalxp = expr;

		// Evaluate functions
		for (auto method : extractMethods(evalxp))   // method call
		{
			// Evaluate arguments
			for (int arg = 0; arg < (int)method.arguments.size(); arg++)   // method call
			{
				const MathExpr::Value& val = evaluate(method.arguments[arg].c_str(), vars);                                                 // method call
				if (val.type == STRING)                                                                                                     // method call
					method.arguments[arg] = addStringQuotes(val.string);                                                                    // method call
				else if (val.type == NUMBER)                                                                                                // method call
					method.arguments[arg] = val.number == (double)(long long)val.number ? std::to_string((long long)val.number) : std::to_string(val.number);   // method call
			}

			MethodSignature key(method.name, method.arguments.size());   // method call
			auto it = _methods.find(key);                                // method call
			if (it == _methods.cend())                                   // method call
			{
				key = MethodSignature(method.name, -1);   // method call
				it = _methods.find(key);                  // method call
			}

			if (it != _methods.cend())   // method call
			{
				auto result = it->second(method.arguments);                               // method call
				evalxp = Utils::String::replace(evalxp, method.fullExpression, result);   // method call
			}
			else
				throw std::domain_error("Unknown method name" + method.name + "()");
		}

		// Conditional expressions: resolve them one by one
		while (evalxp.find('?') != std::string::npos)
		{
			auto xp = parseConditionalExpression(evalxp);
			if (xp == nullptr)
				break;

			Expression* selected = xp;
			while (selected->truePart != nullptr && selected->falsePart != nullptr)
			{
				bool isTruePart = false;
				if (selected->expression == "1")
					isTruePart = true;
				else if (selected->expression != "0")
				{
					try
					{
						auto ret = evaluate(selected->expression.c_str(), vars);
						isTruePart = ret.type == Reference::MathExpr::NUMBER && ret.number != 0;
					}
					catch (...)
					{
					}
				}

				selected = isTruePart ? selected->truePart : selected->falsePart;
			}

			const std::string previous = evalxp;
			evalxp = Utils::String::replace(evalxp, xp->fullExpression, selected->toString());
			delete xp;

			if (evalxp == previous)   // nothing replaced: avoid an endless loop
				break;
		}

		return evalxp;
	}
}   // namespace Reference
