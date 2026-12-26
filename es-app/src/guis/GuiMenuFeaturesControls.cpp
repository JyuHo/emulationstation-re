#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

// Custom feature rows for text, files, switches and sliders. The preset says which control is built; its rules are in
// Rust: rust/es-utils/src/feature_rows.rs.
//
// Descriptions are translated with the game_options context so feature authors can provide their own strings.

static void addFeatureRow(GuiSettings* settings, const CustomFeature& feat, const std::shared_ptr<GuiComponent>& component)
{
	if (!feat.description.empty())
		settings->addWithDescription(pgettext("game_options", feat.name.c_str()), pgettext("game_options", feat.description.c_str()), component);
	else
		settings->addWithLabel(pgettext("game_options", feat.name.c_str()), component);
}

void GuiMenuPages::addFeatureTextField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName)
{
	const std::string name = pgettext("game_options", feat.name.c_str());
	const auto browse = [&](GuiFileBrowser::FileTypes types)
	{ context.settings->addFileBrowser(name, storageName, types); };

	switch (es_feature_control(Utils::RustText::view(feat.preset)))
	{
	case EsFeatureControl::Text:
		context.settings->addInputTextConfigRow(name, storageName, false);
		break;
	case EsFeatureControl::Password:
		context.settings->addInputTextConfigRow(name, storageName, true);
		break;
	case EsFeatureControl::Image:
		browse(GuiFileBrowser::IMAGES);
		break;
	case EsFeatureControl::Video:
		browse(GuiFileBrowser::VIDEO);
		break;
	case EsFeatureControl::Folder:
		browse(GuiFileBrowser::DIRECTORY);
		break;
	case EsFeatureControl::Document:
		browse(GuiFileBrowser::MANUALS);
		break;
	case EsFeatureControl::File:
		browse(GuiFileBrowser::FILES);
		break;
	default:
		break;
	}
}

void GuiMenuPages::addFeatureSwitchField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue)
{
	const EsFeatureControl control = es_feature_control(Utils::RustText::view(feat.preset));
	auto switchComponent = std::make_shared<SwitchComponent>(context.window);
	if (control == EsFeatureControl::SwitchAuto)
	{
		switchComponent->setHasAuto(true);
		switchComponent->setAutoState(storedValue.empty());
	}
	switchComponent->setState(es_feature_is_on(control, Utils::RustText::view(storedValue)));

	addFeatureRow(context.settings, feat, switchComponent);
	context.settings->addSaveFunc([storageName, switchComponent, control]
	    {
		const EsText value = es_feature_switch_value(control, switchComponent->getState(), switchComponent->getAutoState());
		SystemConf::getInstance()->set(storageName, Utils::RustText::text(value)); });
}

void GuiMenuPages::addFeatureSliderField(const FeatureContext& context, const CustomFeature& feat, const std::string& storageName, const std::string& storedValue)
{
	const bool hasAuto = es_feature_control(Utils::RustText::view(feat.preset)) == EsFeatureControl::SliderAuto;
	const EsFeatureSlider slider = es_feature_slider(Utils::RustText::view(feat.preset_parameters), hasAuto);
	auto sliderComponent = std::make_shared<SliderComponent>(context.window, slider.from, slider.to, slider.step, Utils::RustText::text(slider.suffix), hasAuto);
	if (!storedValue.empty())
		sliderComponent->setValue(Utils::String::toFloat(storedValue));
	else if (hasAuto)
		sliderComponent->setAuto(true);
	else
		sliderComponent->setValue(slider.usual);

	addFeatureRow(context.settings, feat, sliderComponent);
	context.settings->addSaveFunc([storageName, sliderComponent, hasAuto]
	    {
		const bool isAuto = hasAuto && sliderComponent->getAuto();
		SystemConf::getInstance()->set(storageName, isAuto ? "" : std::to_string(sliderComponent->getValue())); });
}
