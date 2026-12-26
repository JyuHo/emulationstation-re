// What a page of the settings does when the value of a row that Rust describes has changed.
#include "guis/GuiSettings.h"

#include "guis/SettingsRow.h"
#include "utils/RustText.h"

// "marks": EsRowMarks, that the page reads when it closes
void GuiSettings::onValueChanged(EsRowAfter after, uint8_t marks)
{
	followSettingsChange(after);

	static constexpr std::pair<uint8_t, const char*> VARIABLES[] = {
		{ ES_ROW_RELOAD_ALL, "reloadAll" },
		{ ES_ROW_RELOAD_COLLECTIONS, "reloadCollections" },
		{ ES_ROW_RELOAD_GAMES, "reloadGames" },
		{ ES_ROW_REBOOT, "reboot" },
		{ ES_ROW_RELOAD_SYSTEMS, "reloadSystems" },
	};
	for (const auto& [mark, variable] : VARIABLES)
		if (marks & mark)
			setVariable(variable, true);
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
