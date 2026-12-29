// Keeps the keys of the switches of a RomM page after it closes.
#include "guis/GuiRommSettingsSwitches.h"

#include "es_rust_romm_pages.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

std::set<std::string> RommSwitches::withState(std::set<std::string> keys, const States& states, bool state)
{
	std::vector<std::string> keyList(keys.cbegin(), keys.cend());
	const auto keyViews = Utils::RustText::views(keyList);
	std::vector<EsRommState> stateViews;
	stateViews.reserve(states.size());
	for (const auto& [key, isOn] : states)
		stateViews.push_back({ view(key), isOn });

	std::set<std::string> result;
	es_romm_switches_with_state({ keyViews.data(), keyViews.size() }, stateViews.data(), stateViews.size(), state, &result, [](void* out, EsText key)
	    { static_cast<std::set<std::string>*>(out)->insert(text(key)); });
	return result;
}
