// The C++ code that es-utils/src/bindings.rs replaced.
#pragma once

#include "BindingManager.h"
#include "es_rust.h"

#include <string>

namespace OldBindings
{
	struct Result
	{
		std::string text;
		std::string error;
		unsigned int integer = 0;
		double number = 0;
		bool isTrue = false;
	};

	// What updateBindings gave to a property of a component
	Result value(const std::string& propertyName, EsBoundKind type, std::string xp, IBindable* bindable, bool showDefaultText);
	bool isEnabled(std::string xp, IBindable* bindable, bool showDefaultText);
	std::string evaluateBindableExpression(const std::string& xp, IBindable* bindable);
}   // namespace OldBindings
