#include "LocaleES.h"
#include "online/OnlineFilter.h"
#include "online/OnlinePage.h"

// The genres, at the top of the pages that have a filter
namespace
{
	constexpr float WIDTH = 190;

	std::string nameOf(const std::string& genre)
	{
		if (genre == "fight")
			return _("FIGHTING");
		if (genre == "race")
			return _("RACING");
		return genre == "action" ? _("ACTION") : _("ALL KINDS");
	}
}   // namespace

void OnlinePage::drawFilter(OnlineCanvas& canvas, const OnlineFilter& filter)
{
	if (!filter.isUseful())
		return;
	const auto& genres = filter.genres();
	for (size_t i = 0; i < genres.size(); i++)
	{
		const OnlineArea area = { 520 + static_cast<float>(i) * WIDTH, 48, WIDTH, 64 };
		const bool isChosen = i == filter.chosen();
		canvas.text(nameOf(genres[i]), { area.x + 12, area.y, area.w - 24, area.h - 6 }, { 32, isChosen ? OnlineColor::AMBER : OnlineColor::GREY, ALIGN_CENTER, true });
		if (isChosen)
			canvas.fill({ area.x + 12, area.y + area.h - 5, area.w - 24, 5 }, OnlineColor::AMBER);
		onClick(area, [this, i]
		    { showGenre(i); });
	}
}

bool OnlinePage::pressFilter(InputConfig* config, Input input, const OnlineFilter& filter)
{
	const bool isNext = config->isMappedTo("pagedown", input);
	if (!filter.isUseful() || (!isNext && !config->isMappedTo("pageup", input)))
		return false;
	showGenre(filter.next(isNext ? 1 : -1));
	return true;
}

void OnlinePage::addFilterPrompt(std::vector<HelpPrompt>& prompts, const OnlineFilter& filter)
{
	if (filter.isUseful())
		prompts.emplace_back("r", _("KIND OF GAME"), [this, &filter]
		    { showGenre(filter.next(1)); });
}
