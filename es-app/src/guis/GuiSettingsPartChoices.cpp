// The rows of a page of the settings that are described in Rust, and whose value is one of a list.
#include "guis/GuiSettings.h"

#include "components/OptionListComponent.h"
#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

namespace
{
	using Choices = OptionListComponent<std::string>;

	// The list of a row, with the current value chosen
	std::shared_ptr<Choices> makeChoices(Window* window, const EsSettingsRow& row, const std::string& value)
	{
		auto choices = std::make_shared<Choices>(window, settingsRowText(row.title), false);
		for (size_t i = 0; i < row.count; ++i)
		{
			const EsRowChoice& choice = row.choices[i];
			const std::string text = Utils::RustText::text(choice.value);
			const std::string description = settingsRowText(choice.description);
			if (description.empty())
				choices->add(settingsRowText(choice.label), text, text == value);
			else
				choices->addEx(settingsRowText(choice.label), description, text, text == value);
		}

		// The value can come from an older version, or from a file changed by hand
		switch (es_settings_unknown_action(choices->hasSelection(), static_cast<uint8_t>(row.unknown), Utils::RustText::view(value)))
		{
		case EsUnknownChoiceAction::Keep:
			break;
		case EsUnknownChoiceAction::AddValue:
			choices->add(value, value, true);
			break;
		case EsUnknownChoiceAction::SelectFirst:
			choices->selectFirstItem();
			break;
		}
		return choices;
	}
}   // namespace

// "after" and "marks" are followed only if the value is not the one that was there when the page opened.
// The list only waits for the end of the page when no other row depends on it
void GuiSettings::addChoiceRow(const EsSettingsRow& row, const SettingsPartLinks& links)
{
	const SettingsRowValue value = settingsRowValue(row);
	const std::string current = value.text();
	auto component = makeChoices(mWindow, row, current.empty() && row.unknown == EsRowUnknown::Auto ? "auto" : current);
	auto lastSelected = std::make_shared<std::string>(component->getSelected());
	const auto save = [component = component.get(), value, lastSelected]
	{
		const std::string selected = component->getSelected();
		if (selected == *lastSelected)
			return false;
		if (!value.write(selected))
			return false;
		*lastSelected = selected;
		return true;
	};
	addValueRow(row, links, component, save);
	if (row.reopens)
		component->setSelectedChangedCallback([moved = onMoved(row, links, save)](const std::string&)
		    { moved(); });
}
