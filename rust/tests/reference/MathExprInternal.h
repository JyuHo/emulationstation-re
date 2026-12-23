#pragma once

#include "MathExpr.h"

#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#define isvariablechar(c) (isalpha(c) || c == '_')

namespace Reference
{
	typedef std::vector<std::string> Args;
	typedef std::tuple<std::string, int> MethodSignature;   // Name, then argument count

	std::string addStringQuotes(const std::string& value);
	std::string removeStringQuotes(const std::string& value);
	std::string firstFile(const Args& args);

	extern std::map<MethodSignature, std::function<std::string(const Args&)>> _methods;
	extern std::map<std::string, int> opPrecedence;

	class Expression
	{
	  public:
		Expression()
		{
			truePart = nullptr;
			falsePart = nullptr;
		}

		~Expression()
		{
			if (truePart != nullptr)
				delete truePart;

			if (falsePart != nullptr)
				delete falsePart;
		}

		std::string expression;
		Expression* truePart;
		Expression* falsePart;

		std::string fullExpression;

		std::string toString()
		{
			if (truePart != nullptr && falsePart != nullptr)
				return expression + " ? " + truePart->expression + " : " + falsePart->expression;

			return expression;
		}
	};

	class Method
	{
	  public:
		std::string name;
		Args arguments;
		std::string fullExpression;
	};

	int iscolor(char const* string, char** endPtr);

	Expression* parseConditionalExpression(const std::string& input);
	std::string reverseMethodToken(const std::string& input, int start);
	std::vector<Method> extractMethods(const std::string& expression);
}   // namespace Reference
