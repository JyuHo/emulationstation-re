#pragma once

#include "utils/MathExpr.h"

#include <functional>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace Utils
{
	typedef std::vector<std::string> Args;
	typedef std::tuple<std::string, int> MethodSignature;   // Name, then argument count

	std::string addStringQuotes(const std::string& value);
	std::string removeStringQuotes(const std::string& value);
	std::string firstFile(const Args& args);

	extern std::map<MethodSignature, std::function<std::string(const Args&)>> _methods;
}   // namespace Utils
