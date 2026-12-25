// The C++ code that es-utils/src/bindings.rs replaced.
#include "OldBindings.h"

#include "LocaleES.h"
#include "es_rust_theme.h"
#include "utils/MathExpr.h"
#include "utils/StringUtil.h"

extern IBindable* getGlobalBinding();
extern IBindable* getSettingsBinding();

namespace OldBindings
{
	void bindValues(IBindable* current, std::string& xp, bool showDefaultText, std::string& evaluableExpression)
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

	std::string updateBoundExpression(std::string& xp, IBindable* bindable, bool showDefaultText)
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

	Result value(const std::string& propertyName, EsBoundKind type, std::string xp, IBindable* bindable, bool showDefaultText)
	{
		Result result;

		bool uniqueVariable = xp[0] == '{' && xp[xp.size() - 1] == '}' && Utils::String::occurs(xp, '{') == 1;
		bool isColorProperty = Utils::String::toLower(propertyName).find("color") != std::string::npos;

		std::string evaluableExpression = updateBoundExpression(xp, bindable, showDefaultText);

		switch (type)
		{
		case ES_BOUND_TEXT:

			if (bindable != nullptr && !uniqueVariable)
			{
				try
				{
					auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);
					if (ret.type == Utils::MathExpr::STRING)
						xp = ret.string;
					else if (ret.type == Utils::MathExpr::NUMBER)
						xp = std::to_string((long long)ret.number);   // was (int)
				}
				catch (const std::exception& e)
				{
					result.error = "Evaluation exception " + std::string(e.what()) + " : " + evaluableExpression;
				}
				catch (...)
				{
					result.error = "Evaluation exception : " + evaluableExpression;
				}
			}

			result.text = Utils::String::trim(xp);
			break;
		case ES_BOUND_INTEGER:
		{
			int value = Utils::String::toInteger(xp);

			if (xp != "0" && xp != "1" && bindable != nullptr && !uniqueVariable)
			{
				try
				{
					auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);   // NOLINT
					if (ret.type == Utils::MathExpr::NUMBER)
						value = (int)(long long)ret.number;   // was (int)ret.number, that is not defined for most of the colors
				}
				catch (const std::exception& e)
				{
					result.error = "Evaluation exception " + std::string(e.what()) + " : " + evaluableExpression;
				}
				catch (...)
				{
					result.error = "Evaluation exception : " + evaluableExpression;
				}
			}

			result.integer = (unsigned int)value;
		}

		break;
		case ES_BOUND_NUMBER:
		{
			double value = Utils::String::toDouble(xp);

			if (bindable != nullptr && !uniqueVariable)
			{
				try
				{
					auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);   // NOLINT
					if (ret.type == Utils::MathExpr::NUMBER)
						value = ret.number;
				}
				catch (const std::exception& e)
				{
					result.error = "Evaluation exception " + std::string(e.what()) + " : " + evaluableExpression;
				}
				catch (...)
				{
					result.error = "Evaluation exception : " + evaluableExpression;
				}
			}

			result.number = value;
		}
		break;
		case ES_BOUND_BOOL:
		{
			if (evaluableExpression == "1")
				result.isTrue = true;
			else if (evaluableExpression == "0")
				result.isTrue = false;
			else
			{
				bool value = false;

				if (bindable != nullptr && !uniqueVariable)
				{
					try
					{
						auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);
						if (ret.type == Utils::MathExpr::NUMBER)
							value = (ret.number != 0);
					}
					catch (const std::exception& e)
					{
						result.error = "Evaluation exception " + std::string(e.what()) + " : " + evaluableExpression;
					}
					catch (...)
					{
						result.error = "Evaluation exception : " + evaluableExpression;
					}
				}

				result.isTrue = value;   // negate ? !value : value);
			}
		}
		break;
		default:
			break;
		}

		return result;
	}

	bool isEnabled(std::string xp, IBindable* bindable, bool showDefaultText)
	{
		std::string evaluableExpression = updateBoundExpression(xp, bindable, showDefaultText);

		bool value = false;

		if (bindable != nullptr)
		{
			try
			{
				auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str());
				if (ret.type == Utils::MathExpr::NUMBER)
					value = (ret.number != 0);
			}
			catch (...)
			{
			}
		}

		return value;
	}

	std::string evaluateBindableExpression(const std::string& xp, IBindable* bindable)
	{
		std::string val = xp;
		std::string evaluableExpression = updateBoundExpression(val, bindable, false);
		auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str());

		if (ret.type == Utils::MathExpr::STRING)
			return ret.string;

		if (ret.type == Utils::MathExpr::NUMBER)
			return std::to_string(ret.number);

		return "";
	}
}   // namespace OldBindings
