#include "Window.h"

#include "es_rust_window.h"
#include "components/HelpComponent.h"
#include "utils/RustText.h"

// Builds the help bar prompt list, merging duplicate symbols and combining
// the dpad directions into the compact representation used by the theme.
void Window::setHelpPrompts(const std::vector<HelpPrompt>& prompts, const HelpStyle& style)
{
	mHelp->clearPrompts();
	mHelp->setStyle(style);

	mRest.clock = -1;

	std::vector<EsHelpPrompt> list;
	for (const auto& prompt : prompts)
		list.push_back({ Utils::RustText::view(prompt.first), Utils::RustText::view(prompt.second) });

	// The prompts to show, in their order: [dpad_all] [dpad_u/d] [dpad_l/r] [a/b/x/y/l/r] [start/select] from the end
	struct Shown
	{
		const std::vector<HelpPrompt>& from;
		std::vector<HelpPrompt> prompts;
	};
	Shown shown = { prompts, {} };
	es_window_help({ list.data(), list.size() }, Utils::RustText::view(BUTTON_OK), Utils::RustText::view(BUTTON_BACK), &shown, [](void* out, size_t place, EsText button)
	    {
		auto& current = *static_cast<Shown*>(out);
		const HelpPrompt& prompt = current.from[place];
		current.prompts.emplace_back(Utils::RustText::text(button), prompt.second, prompt.action); });

	mHelp->setPrompts(shown.prompts);
}
