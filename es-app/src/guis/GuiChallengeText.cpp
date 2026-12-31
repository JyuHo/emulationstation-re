#include "guis/GuiChallengeText.h"

#include "LocaleES.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "challenges/Challenges.h"
#include "components/TextComponent.h"
#include "es_rust_online_versus.h"
#include "es_rust_ui_more.h"
#include "utils/StringUtil.h"

namespace
{
	std::string describePeriod(const Challenge& challenge)
	{
		int64_t days = 0;
		switch (es_challenge_period_text(static_cast<EsChallengeState>(challenge.state(days)), days))
		{
		case EsChallengePeriodText::Coming:
			return Utils::String::format(ngettext("Starts in %i day", "Starts in %i days", static_cast<int>(days)), static_cast<int>(days));
		case EsChallengePeriodText::Over:
			return _("Over");
		case EsChallengePeriodText::NoEnd:
			return _("No end date");
		case EsChallengePeriodText::LastDay:
			return _("Last day");
		case EsChallengePeriodText::DaysLeft:
			return Utils::String::format(ngettext("%i day left", "%i days left", static_cast<int>(days)), static_cast<int>(days));
		}
		return "";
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
	if (runs.empty() || !es_online_challenge_has_score(runs.size(), runs.front().counts()))   // they are sorted
		return std::nullopt;
	return runs.front();
}
