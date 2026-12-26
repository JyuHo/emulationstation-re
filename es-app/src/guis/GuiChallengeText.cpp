#include "guis/GuiChallengeText.h"

#include "LocaleES.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "challenges/Challenges.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"

namespace
{
	std::string describePeriod(const Challenge& challenge)
	{
		int64_t days = 0;
		switch (challenge.state(days))
		{
		case Challenge::State::Coming:
			return Utils::String::format(ngettext("Starts in %i day", "Starts in %i days", static_cast<int>(days)), static_cast<int>(days));
		case Challenge::State::Over:
			return _("Over");
		case Challenge::State::Running:
			break;
		}

		if (days < 0)
			return _("No end date");
		if (days == 0)
			return _("Last day");
		return Utils::String::format(ngettext("%i day left", "%i days left", static_cast<int>(days)), static_cast<int>(days));
	}
}   // namespace

std::shared_ptr<TextComponent> GuiChallengeText::makeText(Window* window, const std::string& text)
{
	const auto& theme = ThemeData::getMenuTheme();
	return std::make_shared<TextComponent>(window, text, theme->Text.font, theme->Text.color);
}

std::string GuiChallengeText::systemName(const Challenge& challenge)
{
	SystemData* system = SystemData::getSystem(challenge.system);
	return system != nullptr ? system->getFullName() : challenge.system;
}

std::string GuiChallengeText::rules(const Challenge& challenge)
{
	return challenge.description.empty() ? "" : _(challenge.description.c_str());
}

std::string GuiChallengeText::describe(const Challenge& challenge)
{
	return systemName(challenge) + " - " + describePeriod(challenge);
}

std::optional<ChallengeRun> GuiChallengeText::bestRun(const Challenge& challenge)
{
	const auto runs = Challenges::history().runs(challenge.id, challenge.isTimed);
	if (runs.empty() || !runs.front().counts())   // they are sorted
		return std::nullopt;
	return runs.front();
}
