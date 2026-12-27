#include "guis/GuiNetPlay.h"

#include "LocaleES.h"
#include "Settings.h"
#include "guis/GuiNetPlayEntry.h"
#include "utils/RustText.h"

#include <algorithm>
#include <limits>

static constexpr size_t GROUP = std::numeric_limits<size_t>::max();

void GuiNetPlay::showGame(const NetPlayGame& game)
{
	ComponentListRow row;
	row.addElement(std::make_shared<NetPlayLobbyListEntry>(mWindow, game), true);
	if (game.file != nullptr)
		row.makeAcceptInputHandler([this, game]
		    { launchGame(game); });
	mList->addRow(row);
}

// Also when a computer of the local network answers after the others: the cursor stays on its game
void GuiNetPlay::showGames()
{
	const size_t cursor = mList->getCursorIndex();
	const size_t selected = cursor < mShown.size() ? mShown[cursor] : GROUP;
	mShown.clear();
	mList->clear();

	std::vector<EsLobbyFound> found;
	for (const auto& game : mGames)
		found.push_back(game.found);

	es_lobby_rows({ found.data(), found.size() }, Settings::NetPlayShowMissingGames(), this, [](void* context, EsRowLabel group, size_t place)
	    {
		auto* page = static_cast<GuiNetPlay*>(context);
		const bool isGroup = group.text.length > 0;
		page->mShown.push_back(isGroup ? GROUP : place);
		if (isGroup)
			page->mList->addGroup(_(Utils::RustText::text(group.text).c_str()), true);
		else
			page->showGame(page->mGames[place]); });

	if (mList->size() == 0)
	{
		ComponentListRow row;
		auto empty = std::make_shared<TextComponent>(mWindow);
		empty->setText(_("NO GAMES FOUND"));
		row.addElement(empty, true);
		mList->addRow(row);

		mGrid.moveCursor(Vector2i(0, 1));
	}

	const auto row = std::find(mShown.cbegin(), mShown.cend(), selected);
	mList->setCursorIndex(selected == GROUP || row == mShown.cend() ? 0 : static_cast<int>(row - mShown.cbegin()), true);
}
