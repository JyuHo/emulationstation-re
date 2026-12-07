#include "BindingManager.h"

#include "components/ImageComponent.h"
#include "components/StackPanelComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "utils/MathExpr.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"

#include <time.h>

extern IBindable* getGlobalBinding();
extern IBindable* getSettingsBinding();

void BindingManager::bindValues(IBindable* current, std::string& xp, bool showDefaultText, std::string& evaluableExpression)
{
	std::string typeName = current->getBindableTypeName();

	for (auto name : Utils::String::extractStrings(xp, "{" + typeName + ":", "}"))   // NOLINT
	{
		std::string dataAsString;
		std::string dataAsEvaluable;

		IBindable* root = current;
		std::string propertyName = name;

		for (auto propName : Utils::String::split(name, ':', true))   // NOLINT
		{
			propertyName = propName;

			auto value = root->getProperty(propName);
			if (value.type != BindablePropertyType::Bindable || value.bindable == nullptr)
				break;

			propertyName = "name";   // use default "name" property for IBinding if not property specified later
			root = value.bindable;
		}

		auto value = root->getProperty(propertyName);
		switch (value.type)
		{
		case BindablePropertyType::String:
		case BindablePropertyType::Path:
			dataAsString = value.s;
			dataAsEvaluable = "\"" + Utils::String::replace(value.s, "\"", "") + "\"";   // Should be managed differenty
			break;
		case BindablePropertyType::Bool:
			dataAsString = value.b ? _("YES") : _("NO");
			dataAsEvaluable = value.b ? "1" : "0";
			break;
		case BindablePropertyType::Int:
			dataAsString = std::to_string(value.i);
			dataAsEvaluable = dataAsString;
			break;
		case BindablePropertyType::Float:
			dataAsString = std::to_string(value.f);
			dataAsEvaluable = dataAsString;
			break;
		default:
			break;
		}

		if (showDefaultText && value.type != BindablePropertyType::Path)
			dataAsString = dataAsString.empty() ? _("Unknown") : dataAsString == "0" ? _("None")
			                                                                         : dataAsString;

		xp = Utils::String::replace(xp, "{" + typeName + ":" + name + "}", dataAsString);                                        // NOLINT
		evaluableExpression = Utils::String::replace(evaluableExpression, "{" + typeName + ":" + name + "}", dataAsEvaluable);   // NOLINT
	}
}

std::string BindingManager::updateBoundExpression(std::string& xp, IBindable* bindable, bool showDefaultText)
{
	std::string evaluableExpression = xp;

	if (bindable == nullptr)
	{
		for (auto name : Utils::String::extractStrings(xp, "{", "}"))    // NOLINT
			if (name.find(":") != std::string::npos)                     // NOLINT
				xp = Utils::String::replace(xp, "{" + name + "}", "");   // NOLINT
	}
	else
	{
		xp = Utils::String::replace(xp, "{binding:", "{system:");               // Retrocompatibility for old {binding: which is {system
		xp = Utils::String::replace(xp, "{collection:", "{game:collection:");   // Retrocompatibility for old {binding: which is {system
		evaluableExpression = xp;

		IBindable* current = bindable;

		while (current != nullptr)
		{
			bindValues(current, xp, showDefaultText, evaluableExpression);
			current = current->getBindableParent();
		}
	}

	bindValues(getGlobalBinding(), xp, showDefaultText, evaluableExpression);
	bindValues(getSettingsBinding(), xp, showDefaultText, evaluableExpression);

	return evaluableExpression;
}

std::string BindingManager::evaluateBindableExpression(const std::string& xp, IBindable* bindable)
{
	std::string val = xp;
	std::string evaluableExpression = BindingManager::updateBoundExpression(val, bindable, false);
	auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str());

	if (ret.type == Utils::MathExpr::STRING)
		return ret.string;

	if (ret.type == Utils::MathExpr::NUMBER)
		return std::to_string(ret.number);

	return "";
}
