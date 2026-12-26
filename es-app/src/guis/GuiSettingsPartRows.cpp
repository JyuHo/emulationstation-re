// The components of the rows that rust/es-utils/src/settings_page.rs describes.
#include "guis/GuiSettings.h"

#include "LocaleES.h"
#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "guis/SettingsRowValue.h"
#include "utils/RustText.h"

namespace
{
	using Choices = OptionListComponent<std::string>;

	// Some texts are the same in all the languages: "100%", the name of a driver...
	std::string textOf(const EsRowLabel& label)
	{
		const std::string text = Utils::RustText::text(label.text);
		return label.isTranslated ? std::string(_(text.c_str())) : text;
	}

	// The list of a row, with the current value chosen
	std::shared_ptr<Choices> makeChoices(Window* window, const EsSettingsRow& row, const std::string& value)
	{
		auto choices = std::make_shared<Choices>(window, textOf(row.title), false);
		for (size_t i = 0; i < row.count; ++i)
		{
			const EsRowChoice& choice = row.choices[i];
			const std::string text = Utils::RustText::text(choice.value);
			const std::string description = textOf(choice.description);
			if (description.empty())
				choices->add(textOf(choice.label), text, text == value);
			else
				choices->addEx(textOf(choice.label), description, text, text == value);
		}

		// The value can come from an older version, or from a file changed by hand
		if (choices->hasSelection() || row.unknown == EsRowUnknown::Nothing)
			return choices;
		if (row.unknown == EsRowUnknown::Added && Utils::String::toInteger(value) > 0)
			choices->add(value, value, true);
		else
			choices->selectFirstItem();
		return choices;
	}
}   // namespace

// The rows with a value keep a function for the time the page closes: "save" writes the value and returns whether it has changed
void GuiSettings::addValueRow(const EsSettingsRow& row, const std::shared_ptr<GuiComponent>& component, const std::function<bool()>& save)
{
	const std::string description = textOf(row.description);
	if (description.empty())
		addWithLabel(textOf(row.label), component);
	else
		addWithDescription(textOf(row.label), description, component);

	addSaveFunc([this, save, after = row.after, marks = row.marks]
	    {
		if (save())
			onValueChanged(after, marks); });
}

// Each component reads the value once, now, and writes it when the page closes
void GuiSettings::addPartRow(const EsSettingsRow& row, const std::function<void(EsRowAction)>& open)
{
	const SettingsRowValue value = { row.store, Utils::RustText::text(row.key) };
	switch (row.kind)
	{
	case EsRowKind::Group:
		addGroup(textOf(row.label));
		break;
	case EsRowKind::Entry:
		addEntry(textOf(row.label), true, [open, action = row.action]
		    { open(action); });
		break;
	case EsRowKind::Switch:
	{
		auto component = std::make_shared<SwitchComponent>(mWindow, value.isOn());
		addValueRow(row, component, [component, value]
		    { return value.turn(component->getState()); });
		break;
	}
	case EsRowKind::TextSwitch:
	{
		const std::string on = Utils::RustText::text(row.on);
		const std::string off = Utils::RustText::text(row.off);
		auto component = std::make_shared<SwitchComponent>(mWindow, value.text() == on);
		addValueRow(row, component, [component, value, on, off]
		    { return value.write(component->getState() ? on : off); });
		break;
	}
	case EsRowKind::List:
	{
		auto component = makeChoices(mWindow, row, value.text());
		addValueRow(row, component, [component, value]
		    { return value.write(component->getSelected()); });
		break;
	}
	case EsRowKind::Slider:
	{
		auto component = std::make_shared<SliderComponent>(mWindow, row.range[0], row.range[1], row.range[2], Utils::RustText::text(row.unit));
		component->setValue(value.number());
		addValueRow(row, component, [component, value]
		    { return value.setNumber(component->getValue()); });
		break;
	}
	}
}
