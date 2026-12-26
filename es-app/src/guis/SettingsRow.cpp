// The key and the texts of a row that Rust describes.
#include "guis/SettingsRow.h"

#include "LocaleES.h"
#include "utils/RustText.h"

SettingsRowValue settingsRowValue(const EsSettingsRow& row)
{
	return { row.store, Utils::RustText::text(row.key), row.scale };
}

std::string settingsRowText(const EsRowLabel& label)
{
	const std::string text = Utils::RustText::text(label.text);
	return label.isTranslated ? std::string(_(text.c_str())) : text;
}
