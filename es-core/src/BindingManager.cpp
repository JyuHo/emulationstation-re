#include "BindingManager.h"
#include "BindingObjects.h"
#include "es_rust_theme.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include <time.h>

#include "components/TextComponent.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "components/StackPanelComponent.h"

#include "utils/Platform.h"
#include "SystemConf.h"
#include "utils/RustText.h"
#include <stdexcept>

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

IBindable* getGlobalBinding()
{
	return &globalBinding;
}

IBindable* getSettingsBinding()
{
	return &settingsBinding;
}

namespace
{
	using PropertyType = ThemeData::ThemeElement::Property::PropertyType;

	// Computes the expression of one property and gives the result to the component.
	// The component tells the type that the property has. A property of another type,
	// such as a position, cannot depend on what is shown. When an expression is wrong,
	// the property still gets a value, made from the text, and the log tells why.
	void updateProperty(GuiComponent* comp, const EsBinder& binder, const std::string& name, const std::string& expression)
	{
		using namespace Utils::RustText;

		const PropertyType type = comp->getProperty(name).type;
		EsBoundKind kind = ES_BOUND_TEXT;
		if (type == PropertyType::Int)
			kind = ES_BOUND_INTEGER;
		else if (type == PropertyType::Float)
			kind = ES_BOUND_NUMBER;
		else if (type == PropertyType::Bool)
			kind = ES_BOUND_BOOL;
		else if (type != PropertyType::String)
			return;

		std::string value;
		std::string error;
		const EsBound bound = es_binding_value(&binder, view(name), kind, view(expression), &value, &error, append);
		if (!error.empty())
			LOG(LogDebug) << error;

		if (kind == ES_BOUND_TEXT)
			comp->setProperty(name, value);
		else if (kind == ES_BOUND_INTEGER)
			comp->setProperty(name, static_cast<unsigned int>(bound.integer));
		else if (kind == ES_BOUND_NUMBER)
			comp->setProperty(name, bound.number);
		else
			comp->setProperty(name, bound.isTrue);
	}
}   // namespace

// Gives their values to the properties of a component that depend on what is
// shown: a game, a system... The expressions are computed in Rust, see
// BindingObjects.h.
void BindingManager::updateBindings(GuiComponent* comp, IBindable* bindable, bool recursive)
{
	if (comp == nullptr || comp->getExtraType() == ExtraType::BUILTIN)
		return;

	TextComponent* text = dynamic_cast<TextComponent*>(comp);
	const EsBinder binder = makeBinder(bindable, text != nullptr && text->getBindingDefaults());

	for (const auto& [name, expression] : comp->getBindingExpressions())
		if (!expression.empty())
			updateProperty(comp, binder, name, expression);

	for (const auto& storyBoard : comp->mStoryBoards)
		for (auto anim : storyBoard.second->animations)
			if (!anim->enabledExpression.empty())
				anim->enabled = es_binding_is_enabled(&binder, Utils::RustText::view(anim->enabledExpression));

	if (recursive)
	{
		for (int i = 0; i < (int)comp->getChildCount(); i++)
			updateBindings(comp->getChild(i), bindable, recursive);

		StackPanelComponent* stack = dynamic_cast<StackPanelComponent*>(comp);
		if (stack != nullptr)
			stack->onSizeChanged();
	}
}

std::string BindingManager::evaluateBindableExpression(const std::string& xp, IBindable* bindable)
{
	const EsBinder binder = makeBinder(bindable, false);
	std::string result;
	if (!es_binding_text(&binder, Utils::RustText::view(xp), &result, Utils::RustText::append))
		throw std::domain_error(result);

	return result;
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
