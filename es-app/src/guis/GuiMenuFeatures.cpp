#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"

// Custom feature rows: dispatch and inheritance of their values.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::addFeatureItem(Window* window, GuiSettings* settings, const CustomFeature& feat, const std::string& configName, const std::string& system, const std::string& emulator, const std::string& core)
{
	const EsFeatureControl control = es_feature_control(Utils::RustText::view(feat.preset));
	if (control == EsFeatureControl::Hidden)
		return;

	// The decoration preset is RetroArch's, or the experimental external overlay for PCSX2, Dolphin and DuckStation.
	if (control == EsFeatureControl::Decorations && !es_feature_decorations_shown(Utils::RustText::view(emulator), configName == "global", +[]
	                                                    { return GameBezel::isEnabled(); }))
		return;

	FeatureContext context;
	context.window = window;
	context.settings = settings;
	context.configName = configName;
	context.system = system;
	context.emulator = emulator;
	context.core = core;

	std::string storageName = getFeatureStorageName(configName, feat.value);

	if (control >= EsFeatureControl::Text && control <= EsFeatureControl::File)
	{
		addFeatureTextField(context, feat, storageName);
		return;
	}

	std::string storedValue = SystemConf::getInstance()->get(storageName);
	std::string inheritedValue = getInheritedFeatureValue(storageName, storedValue);

	if (control >= EsFeatureControl::Switch && control <= EsFeatureControl::SwitchReversed)
	{
		addFeatureSwitchField(context, feat, storageName, storedValue);
		return;
	}

	if (control == EsFeatureControl::Slider || control == EsFeatureControl::SliderAuto)
	{
		addFeatureSliderField(context, feat, storageName, storedValue);
		return;
	}

	addFeatureChoiceField(context, feat, storageName, storedValue, inheritedValue);
}

std::string GuiMenuPages::getFeatureStorageName(const std::string& configName, const std::string& value)
{
	std::string storageName;
	es_feature_setting(Utils::RustText::view(configName), Utils::RustText::view(value), &storageName, Utils::RustText::append);
	return storageName;
}

std::string GuiMenuPages::getInheritedFeatureValue(const std::string& storageName, const std::string& storedValue)
{
	const auto get = [](EsText name, void* out, EsAppend append)
	{
		const std::string value = SystemConf::getInstance()->get(Utils::RustText::text(name));
		append(out, Utils::RustText::view(value).data, value.size());
	};
	std::string inheritedValue;
	es_feature_inherited(Utils::RustText::view(storageName), Utils::RustText::view(storedValue), get, &inheritedValue, Utils::RustText::append);
	return inheritedValue;
}
