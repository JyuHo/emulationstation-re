// Source: http://www.daniweb.com/software-development/cpp/code/427500/calculator-using-shunting-yard-algorithm#
// Source2: https://github.com/bamos/cpp-expression-parser
// Author: Jesse Brown
// Modifications: Brandon Amos
// Modifications: www.K3A.me (changed token class, float numbers, added support for boolean operators, added support for strings)
// Licence: MIT

#include <cstring>
#include <stdexcept>
#include <string>

#include "es_rust_theme.h"
#include "utils/MathExpr.h"
#include "utils/MathExprCall.h"
#include "utils/MathExprServices.h"
#include "utils/RustText.h"

namespace Utils
{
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
		const EsExpressionMethodHost host = expressionMethodHost();
		return es_expression_call_method(name, arguments, count, &host, out, append);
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
