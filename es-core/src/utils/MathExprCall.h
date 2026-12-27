#pragma once
#ifndef ES_CORE_UTILS_MATH_EXPR_CALL_H
#define ES_CORE_UTILS_MATH_EXPR_CALL_H

#include "es_rust_theme.h"

namespace Utils
{
	// Calls a function of the expressions for Rust (EsExpressionHost, EsThemeHost)
	bool callMethod(void* unused, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append) noexcept;
}   // namespace Utils

#endif   // ES_CORE_UTILS_MATH_EXPR_CALL_H
