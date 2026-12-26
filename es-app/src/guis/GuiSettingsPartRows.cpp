// The components of the rows that rust/es-utils/src/settings_page.rs describes.
#include "guis/GuiSettings.h"

#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// For a row that does not wait for the end of the page: what to do each time it moves
std::function<void()> GuiSettings::onMoved(const EsSettingsRow& row, const SettingsPartLinks& links, const std::function<bool()>& save)
{
	return [this, save, after = row.after, marks = row.marks, key = Utils::RustText::text(row.key), reopen = row.reopens ? links.reopen : nullptr]
	{
		if (!save())
			return;
		onValueChanged(after, marks);
		if (reopen != nullptr)
			reopen(key);
	};
}

// The rows with a value keep a function for the time the page closes: "save" writes the value and returns whether it has changed
void GuiSettings::addValueRow(const EsSettingsRow& row, const SettingsPartLinks& links, const std::shared_ptr<GuiComponent>& component, const std::function<bool()>& save)
{
	const std::string description = settingsRowText(row.description);
	const bool isChosen = !links.chosen.empty() && links.chosen == Utils::RustText::text(row.key);
	if (description.empty())
		addWithLabel(settingsRowText(row.label), component, isChosen);
	else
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

	auto component = std::make_shared<SwitchComponent>(mWindow, isText ? value.text() == on : value.isOn());
	const auto save = [component = component.get(), value, isText, on, off]
	{ return isText ? value.write(component->getState() ? on : off) : value.turn(component->getState()); };
	addValueRow(row, links, component, save);
	if (row.reopens)
		component->setOnChangedCallback(onMoved(row, links, save));
}

void GuiSettings::addSliderRow(const EsSettingsRow& row, const SettingsPartLinks& links)
{
	const SettingsRowValue value = settingsRowValue(row);
	auto component = std::make_shared<SliderComponent>(mWindow, row.range[0], row.range[1], row.range[2], Utils::RustText::text(row.unit));
	component->setValue(value.number());
	const auto save = [component = component.get(), value]
	{ return value.setNumber(component->getValue()); };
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
