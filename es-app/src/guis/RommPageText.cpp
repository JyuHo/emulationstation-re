#include "guis/RommPageText.h"

#include "guis/SettingsRow.h"

#include <string>

void appendRommText(void* out, EsRowLabel piece)
{
	static_cast<std::string*>(out)->append(settingsRowText(piece));
}
