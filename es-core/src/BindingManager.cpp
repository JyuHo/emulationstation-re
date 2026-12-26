#include "BindingManager.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include <time.h>

#include "components/TextComponent.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "components/StackPanelComponent.h"

#include "utils/Platform.h"
#include "SystemConf.h"
#include "utils/MathExpr.h"

BindableProperty BindableProperty::Null;
BindableProperty BindableProperty::EmptyString("", BindablePropertyType::String);

class GlobalBinding : public IBindable
{
	BindableProperty getProperty(const std::string& name) override
	{
		if (name == "help")
			return Settings::getInstance()->getBool("ShowHelpPrompts");

		if (name == "clock")
			return Settings::DrawClock();

		if (name == "architecture")
			return Utils::Platform::getArchString();

		if (name == "cheevos")
			return SystemConf::getInstance()->getBool("global.retroachievements");

		if (name == "cheevosUser")
			return SystemConf::getInstance()->getBool("global.retroachievements") ? SystemConf::getInstance()->get("global.retroachievements.username") : "";

		if (name == "netplay")
			return SystemConf::getInstance()->getBool("global.netplay") ? "true" : "false";

		if (name == "netplay.username")
			return SystemConf::getInstance()->getBool("global.netplay") ? SystemConf::getInstance()->get("global.netplay.nickname") : "";

		if (name == "ip")
			return Utils::Platform::queryIPAddress();

		if (name == "network")
			return !Utils::Platform::queryIPAddress().empty();

		if (name == "battery")
			return Utils::Platform::queryBatteryInformation().hasBattery;

		if (name == "batteryLevel")
			return Utils::Platform::queryBatteryInformation().level;

		if (name == "screenWidth" || name == "width")
			return Renderer::getScreenWidth();

		if (name == "screenHeight" || name == "height")
			return Renderer::getScreenHeight();

		if (name == "screenRatio" || name == "ratio")
			return Renderer::getAspectRatio();

		if (name == "vertical")
			return Renderer::isVerticalScreen();

		return BindableProperty::Null;
	}

	std::string getBindableTypeName() override
	{
		return "global";
	}
};

class SettingsBinding : public IBindable
{
	BindableProperty getProperty(const std::string& name) override
	{
		SettingType type = Settings::getInstance()->getSettingType(name);
		switch (type)
		{
		case SettingType::String:
			return Settings::getInstance()->getString(name);
		case SettingType::Bool:
			return Settings::getInstance()->getBool(name);
		case SettingType::Int:
			return Settings::getInstance()->getInt(name);
		case SettingType::Float:
			return Settings::getInstance()->getFloat(name);
		default:
			break;
		}

		return BindableProperty::Null;
	}

	std::string getBindableTypeName() override
	{
		return "settings";
	}
};

static GlobalBinding globalBinding;
static SettingsBinding settingsBinding;

// The expression helpers live in their own translation unit but need the two
// built-in providers; keep the concrete types private to this file.
IBindable* getGlobalBinding()
{
	return &globalBinding;
}

IBindable* getSettingsBinding()
{
	return &settingsBinding;
}

// Walks a component's binding expressions and refreshes them from the current
// IBindable. bindValues() substitutes ${...} references, updateBoundExpression()
// resolves the global/settings providers, and MathExpr evaluates the resulting
// formula. The per-component bindings are implemented in
// BindingManagerComponent.cpp; this file only drives the refresh and keeps the
// global providers alive for the duration of the walk.
void BindingManager::updateBindings(GuiComponent* comp, IBindable* bindable, bool recursive)
{
	if (comp == nullptr || comp->getExtraType() == ExtraType::BUILTIN)
		return;

	TextComponent* text = dynamic_cast<TextComponent*>(comp);
	bool showDefaultText = text != nullptr && text->getBindingDefaults();

	const auto& expressions = comp->getBindingExpressions();
	for (const auto& expression : expressions)
	{
		std::string xp = expression.second;
		if (xp.empty())
			continue;

		std::string propertyName = expression.first;

		auto existing = comp->getProperty(propertyName);
		if (existing.type == ThemeData::ThemeElement::Property::PropertyType::Unknown)
			continue;

		bool uniqueVariable = xp[0] == '{' && xp[xp.size() - 1] == '}' && Utils::String::occurs(xp, '{') == 1;
		bool isColorProperty = Utils::String::toLower(propertyName).find("color") != std::string::npos;

		std::string evaluableExpression = updateBoundExpression(xp, bindable, text != nullptr && (text->getBindingDefaults() || showDefaultText));

		switch (existing.type)
		{
		case ThemeData::ThemeElement::Property::PropertyType::String:

			if (bindable != nullptr && !uniqueVariable)
			{
				try
				{
					auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);
					if (ret.type == Utils::MathExpr::STRING)
						xp = ret.string;
					else if (ret.type == Utils::MathExpr::NUMBER)
						xp = std::to_string((long long)ret.number);
				}
				catch (const std::exception& e)
				{
					LOG(LogDebug) << "Evaluation exception " << e.what() << " : " << evaluableExpression;
				}
				catch (...)
				{
					LOG(LogDebug) << "Evaluation exception : " << evaluableExpression;
				}
			}

			comp->setProperty(propertyName, Utils::String::trim(xp));
			break;
		case ThemeData::ThemeElement::Property::PropertyType::Int:
		{
			int value = Utils::String::toInteger(xp);

			if (xp != "0" && xp != "1" && bindable != nullptr && !uniqueVariable)
			{
				try
				{
					auto ret = Utils::MathExpr::evaluate(evaluableExpression.c_str(), 0, isColorProperty);   // NOLINT
					if (ret.type == Utils::MathExpr::NUMBER)
						value = (int)(long long)ret.number;   // a color is larger than an int
				}
				catch (const std::exception& e)
				{
					LOG(LogDebug) << "Evaluation exception " << e.what() << " : " << evaluableExpression;
				}
				catch (...)
				{
					LOG(LogDebug) << "Evaluation exception : " << evaluableExpression;
				}
			}

			comp->setProperty(propertyName, (unsigned int)value);
		}

		break;
		case ThemeData::ThemeElement::Property::PropertyType::Float:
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
					LOG(LogDebug) << "Evaluation exception " << e.what() << " : " << evaluableExpression;
				}
				catch (...)
				{
					LOG(LogDebug) << "Evaluation exception : " << evaluableExpression;
				}
			}

			comp->setProperty(propertyName, value);
		}
		break;
		case ThemeData::ThemeElement::Property::PropertyType::Bool:
		{
			if (evaluableExpression == "1")
				comp->setProperty(propertyName, true);
			else if (evaluableExpression == "0")
				comp->setProperty(propertyName, false);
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
						LOG(LogDebug) << "Evaluation exception " << e.what() << " : " << evaluableExpression;
					}
					catch (...)
					{
						LOG(LogDebug) << "Evaluation exception : " << evaluableExpression;
					}
				}

				comp->setProperty(propertyName, value);   // negate ? !value : value);
			}
		}
		break;
		default:
			break;
		}
	}

	// Storyboards. Manage bindings on 'enabled' property
	for (const auto& storyBoards : comp->mStoryBoards)
	{
		for (auto anim : storyBoards.second->animations)
		{
			if (anim->enabledExpression.empty())
				continue;

			std::string xp = anim->enabledExpression;
			std::string evaluableExpression = updateBoundExpression(xp, bindable, text != nullptr && showDefaultText);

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

			anim->enabled = value;
		}
	}

	if (recursive)
	{
		for (int i = 0; i < (int)comp->getChildCount(); i++)
			updateBindings(comp->getChild(i), bindable, recursive);

		StackPanelComponent* stack = dynamic_cast<StackPanelComponent*>(comp);
		if (stack != nullptr)
			stack->onSizeChanged();
	}
}

/////////////////////////////////////////////////////////////////////////////////////////////
// BindableProperty
/////////////////////////////////////////////////////////////////////////////////////////////

std::string BindableProperty::toString()
{
	switch (type)
	{
	case BindablePropertyType::String:
	case BindablePropertyType::Path:
		return s;
	case BindablePropertyType::Int:
		return std::to_string(i);
	case BindablePropertyType::Bool:
		return b ? "true" : "false";
	case BindablePropertyType::Float:
		return std::to_string(f);
	default:
		break;
	}

	return "";
}

bool BindableProperty::toBoolean()
{
	switch (type)
	{
	case BindablePropertyType::String:
	case BindablePropertyType::Path:
		return Utils::String::toBoolean(s);
	case BindablePropertyType::Int:
		return i != 0;
	case BindablePropertyType::Bool:
		return b;
	case BindablePropertyType::Float:
		return f != 0.0;
	default:
		break;
	}

	return false;
}

int BindableProperty::toInteger()
{
	switch (type)
	{
	case BindablePropertyType::String:
	case BindablePropertyType::Path:
		return Utils::String::toInteger(s);
	case BindablePropertyType::Int:
		return i;
	case BindablePropertyType::Bool:
		return b ? 1 : 0;
	case BindablePropertyType::Float:
		return (int)f;
	default:
		break;
	}

	return 0;
}

int BindableProperty::toFloat()
{
	switch (type)
	{
	case BindablePropertyType::String:
	case BindablePropertyType::Path:
		return Utils::String::toFloat(s);
	case BindablePropertyType::Int:
		return (float)i;
	case BindablePropertyType::Bool:
		return b ? 1.0f : 0.0f;
	case BindablePropertyType::Float:
		return f;
	default:
		break;
	}

	return 0.0f;
}

/////////////////////////////////////////////////////////////////////////////////////////////
