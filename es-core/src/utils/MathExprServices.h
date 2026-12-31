#pragma once
#ifndef ES_CORE_UTILS_MATH_EXPR_SERVICES_H
#define ES_CORE_UTILS_MATH_EXPR_SERVICES_H

// What the functions of the expressions ask of C++ (es-utils/src/expression/methods.rs).

#include "es_rust_theme.h"

namespace Utils
{
	// The disk, the time zone, the clock, the translations and floats
	EsExpressionMethodHost expressionMethodHost() noexcept;
}   // namespace Utils

#endif   // ES_CORE_UTILS_MATH_EXPR_SERVICES_H
