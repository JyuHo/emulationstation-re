// Source: http://www.daniweb.com/software-development/cpp/code/427500/calculator-using-shunting-yard-algorithm#
// Source2: https://github.com/bamos/cpp-expression-parser
// Author: Jesse Brown
// Modifications: Brandon Amos
// Modifications: www.K3A.me (changed token class, float numbers, added support for boolean operators, added support for strings)
// Licence: MIT

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "LocaleES.h"
#include "Settings.h"
#include "es_rust_theme.h"
#include "math/Misc.h"
#include "utils/FileSystemUtil.h"
#include "utils/MathExprCall.h"
#include "utils/MathExprInternal.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

namespace Utils
{
	// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed built-in method table
	std::map<MethodSignature, std::function<std::string(const Args&)>> _methods = {
#include "utils/MathExprMethods.inc"
	};

	namespace
	{
		// What the Rust engine asks for, while it evaluates an expression
		bool findVariable(void* context, EsText name, EsValue* value) noexcept
		{
			const auto* vars = static_cast<const MathExpr::ValueMap*>(context);
			const auto it = vars->find(RustText::text(name));
			if (it == vars->cend())
				return false;

			*value = { it->second.type, it->second.number, RustText::view(it->second.string) };
			return true;
		}
	}   // namespace

	bool callMethod(void*, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append) noexcept
	{
		Args args;
		for (size_t i = 0; i < count; ++i)
			args.push_back(RustText::text(arguments[i]));

		auto it = _methods.find(MethodSignature(RustText::text(name), static_cast<int>(count)));
		if (it == _methods.cend())
			it = _methods.find(MethodSignature(RustText::text(name), -1));   // any number of arguments
		if (it == _methods.cend())
			return false;

		try
		{
			const std::string result = it->second(args);
			append(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
			return true;
		}
		catch (const std::exception&)
		{
			return false;   // an exception must not go through Rust
		}
	}

	MathExpr::Value MathExpr::evaluate(const char* expr, ValueMap* vars, bool asColor)
	{
		const EsExpressionHost host{ vars, vars != nullptr ? findVariable : nullptr, callMethod };
		EsValue result{};
		std::string text;
		if (!es_expression_evaluate({ reinterpret_cast<const uint8_t*>(expr), std::strlen(expr) }, asColor, &host, &result, &text, RustText::append))
			throw std::domain_error(text);

		Value value;
		value.type = result.kind;
		value.number = result.number;
		value.string = std::move(text);
		return value;
	}
}   // namespace Utils
