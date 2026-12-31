// The components of the rows that rust/es-utils/src/settings_page.rs describes.
#include "guis/GuiSettings.h"

#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// The rows with a value keep a function for the time the page closes: "save" writes the value and returns whether it has changed
void GuiSettings::addValueRow(const EsSettingsRow& row, const SettingsPartLinks& links, const std::shared_ptr<GuiComponent>& component, const std::function<bool()>& save)
{
	const std::string key = Utils::RustText::text(row.key);
	const auto about = links.about.find(key);
	const std::string description = about == links.about.cend() ? settingsRowText(row.description) : about->second;
	const bool isChosen = !links.chosen.empty() && links.chosen == key;
	addWithDescription(settingsRowText(row.label), description, component, isChosen);

	addSaveFunc([this, component, save, after = row.after, marks = row.marks]
	    {
		if (save())
			onValueChanged(after, marks); });
}

void GuiSettings::addSwitchRow(const EsSettingsRow& row, const SettingsPartLinks& links)
{
	const SettingsRowValue value = settingsRowValue(row);
	const bool isText = row.kind == EsRowKind::TextSwitch;
	const std::string on = Utils::RustText::text(row.on);
	const std::string off = Utils::RustText::text(row.off);

	const bool wasOn = isText ? value.text() == on : value.isOn();

	// A text that is neither of the two is kept if the switch does not move.
	// A value that did not move is not written: writing the default of a setting that is not in the
	// file yet reports a change and would run the reload marks of the page.
	auto component = std::make_shared<SwitchComponent>(mWindow, wasOn);
	auto lastOn = std::make_shared<bool>(wasOn);
	const auto save = [component = component.get(), value, isText, on, off, lastOn]
	{
		const bool isOn = component->getState();
		if (isOn == *lastOn)
			return false;

		bool changed = false;
		if (!isText)
			changed = value.turn(isOn);
		else
		{
			EsText written;
			if (es_text_switch_write(*lastOn, isOn, Utils::RustText::view(on), Utils::RustText::view(off), &written))
				changed = value.write(Utils::RustText::text(written));
		}
		if (changed)
			*lastOn = isOn;
		return changed;
	};
	addValueRow(row, links, component, save);
	if (row.reopens || row.isLive)
		component->setOnChangedCallback(onMoved(row, links, save));
}

void GuiSettings::addSliderRow(const EsSettingsRow& row, const SettingsPartLinks& links)
{
	const SettingsRowValue value = settingsRowValue(row);
	auto component = std::make_shared<SliderComponent>(mWindow, row.range[0], row.range[1], row.range[2], Utils::RustText::text(row.unit));
	component->setValue(value.number());
	auto lastNumber = std::make_shared<float>(component->getValue());
	const auto save = [component = component.get(), value, lastNumber]
	{
		const float number = component->getValue();
		if (number == *lastNumber)
			return false;
		if (!value.setNumber(number))
			return false;
		*lastNumber = number;
		return true;
	};
	addValueRow(row, links, component, save);
	if (row.isLive)
		component->setOnValueChanged([moved = onMoved(row, links, save)](const float&)
		    { moved(); });
}

// Each component reads the value once, now, and writes it when the page closes
void GuiSettings::addPartRow(const EsSettingsRow& row, const SettingsPartLinks& links)
{
	switch (row.kind)
	{
	case EsRowKind::Group:
		addGroup(settingsRowText(row.label));
		break;
	case EsRowKind::Entry:
		addEntry(settingsRowText(row.label), true, [open = links.open, action = row.action]
		    { open(action); });
		break;
	case EsRowKind::Own:
		links.open(row.action);
		break;
	case EsRowKind::Switch:
	case EsRowKind::TextSwitch:
		addSwitchRow(row, links);
		break;
	case EsRowKind::List:
		addChoiceRow(row, links);
		break;
	case EsRowKind::Slider:
		addSliderRow(row, links);
		break;
	case EsRowKind::Typed:
	case EsRowKind::Folder:
		addTextRow(row);
		break;
	}
}
