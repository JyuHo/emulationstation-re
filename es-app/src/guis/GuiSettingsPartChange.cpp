// What a page of the settings does when the value of a row that Rust describes has changed.
#include "guis/GuiSettings.h"

#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// "marks": EsRowMarks, that the page reads when it closes
void GuiSettings::onValueChanged(EsRowAfter after, uint8_t marks)
{
	followSettingsChange(after);
	es_settings_row_variables(marks, this, [](void* out, EsText name)
	    { static_cast<GuiSettings*>(out)->setVariable(Utils::RustText::text(name), true); });
}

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
