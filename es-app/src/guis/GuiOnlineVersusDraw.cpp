#include "guis/GuiOnlineVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "es_rust_online_versus.h"
#include "es_rust_ui_more.h"
#include "es_rust_ui_texts.h"
#include "guis/SettingsRow.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

// How the page of the games looks
namespace
{
	constexpr float TOP = 170;
	constexpr size_t COLUMNS = 3;
	constexpr size_t ROWS = 2;

	OnlineArea toArea(const EsOnlineArea& area)
	{
		return { area.x, area.y, area.w, area.h };
	}

	// What the player who does not have the game must look for
	std::string fileName(const Versus& versus)
	{
		const std::string first = versus.games().front();
		std::string name;
		es_online_versus_file_name(Utils::RustText::view(versus.cartridge), Utils::RustText::view(first), &name, Utils::RustText::append);
		return name;
	}
}   // namespace

std::string GuiOnlineVersus::stateText(const Game& game) const
{
	const EsOnlineVersusState state = es_online_versus_state(game.files.isRight(), mPlayers.waiting(*game.versus));
	if (state.kind == EsOnlineVersusStateKind::Files)
		return game.files.summary();
	if (state.kind == EsOnlineVersusStateKind::Waiting)
	{
		std::string text;
		es_online_waiting_message(state.count, &UiTexts::host(), &text, Utils::RustText::append);
		return text;
	}
	return settingsRowText(es_online_versus_nobody());
}

void GuiOnlineVersus::draw(OnlineCanvas& canvas)
{
	drawHeader(canvas, mIsCoop ? _("CO-OP") : _("VERSUS"));
	drawFilter(canvas, mFilter);
	const size_t first = es_online_versus_first(mGame);
	for (size_t i = first; i < std::min(mGames.size(), first + ROWS * COLUMNS); i++)
		drawGame(canvas, i, toArea(es_online_versus_card_area(i - first)));
	drawDetails(canvas);
}

void GuiOnlineVersus::drawGame(OnlineCanvas& canvas, size_t index, const OnlineArea& area)
{
	const Game& game = mGames[index];
	const bool isChosen = index == mGame;
	const bool isHere = isChosen && !mIsInActions;
	const bool isMissing = game.file == nullptr;
	canvas.card(area, isHere ? OnlineColor::LIGHT : OnlineColor::CARD);

	const OnlineArea art = { area.x + 8, area.y + 24, area.w - 16, 206 };
	canvas.fill(art, isChosen ? (mIsCoop ? OnlineColor::TEAL : OnlineColor::RED) : OnlineColor::BUTTON);
	const unsigned int tint = isMissing ? 0xFFFFFF50 : 0xFFFFFFFF;
	if (isMissing || !canvas.picture(game.file->getImagePath(), art, isChosen ? 0xFFFFFFFF : 0xFFFFFFB0))
	{
		canvas.sprite(mIsCoop ? ":/online/knight.png" : ":/online/boxer.png", { art.x, art.y + 30, art.w * 0.54F, art.h - 30 }, false, tint);
		canvas.sprite(mIsCoop ? ":/online/cat.png" : ":/online/ninja.png", { art.x + art.w * 0.46F, art.y + 30, art.w * 0.54F, art.h - 30 }, !mIsCoop, tint);
	}

	const unsigned int color = isHere ? OnlineColor::GROUND : (isMissing ? OnlineColor::GREY : OnlineColor::LIGHT);
	const float width = area.w - 44;
	canvas.paragraph(game.versus->name, { area.x + 22, area.y + 238, width, 76 }, { 28, color, ALIGN_LEFT, true });
	canvas.text(stateText(game), { area.x + 22, area.y + 314, width, 38 }, { 25, isHere ? OnlineColor::GROUND : OnlineColor::GREY });
	onClick(area, [this, index]
	    {
		    mGame = index;
		    mIsInActions = false; });
}

void GuiOnlineVersus::drawDetails(OnlineCanvas& canvas)
{
	const OnlineArea area = { 1210, TOP, 630, 744 };
	const float left = area.x + 40;
	const float width = area.w - 80;
	canvas.card(area, OnlineColor::CARD);

	float top = area.y + 34;
	if (!mGames.empty())
	{
		const Game& game = mGames[mGame];
		top += canvas.paragraph(game.versus->name, { left, top, width, 120 }, { 46, OnlineColor::LIGHT, ALIGN_LEFT, true }) + 6;
		canvas.text(game.file != nullptr ? game.file->getSystem()->getFullName() : fileName(*game.versus), { left, top, width, 40 }, { 29, OnlineColor::GREY });
		const bool isWaiting = mPlayers.waiting(*game.versus) > 0;
		const unsigned int light = !game.files.isRight() ? OnlineColor::RED : (isWaiting ? OnlineColor::GREEN : OnlineColor::GREY);
		canvas.fill({ left, top + 62, 18, 18 }, light);
		canvas.text(stateText(game), { left + 34, top + 48, width - 34, 46 }, { 31, OnlineColor::LIGHT });
	}

	const auto list = actions();
	const EsOnlineArea esDetails = { area.x, area.y, area.w, area.h };
	for (size_t i = 0; i < list.size(); i++)
	{
		const OnlineArea place = toArea(es_online_versus_action_area(esDetails, i, list.size()));
		drawAction(canvas, place, list[i].name, list[i].details, mIsInActions && i == mAction);
		onClick(place, [this, i]
		    {
			    mIsInActions = true;
			    mAction = i;
			    choose(); });
	}
}
