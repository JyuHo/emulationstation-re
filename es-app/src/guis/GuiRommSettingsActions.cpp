// What each row of the RomM page does, or how C++ makes it.
#include "guis/GuiRommSettings.h"

void GuiRommSettings::openRow(EsRowAction action)
{
	using Page = GuiRommSettings;
	static const std::map<EsRowAction, void (Page::*)()> ROWS = {
		{ EsRowAction::RommAddress, &Page::addAddress },
		{ EsRowAction::RommAccount, &Page::addAccount },
		{ EsRowAction::RommTest, &Page::testConnection },
		{ EsRowAction::RommPair, &Page::pairDevice },
		{ EsRowAction::RommCode, &Page::enterPairingCode },
		{ EsRowAction::RommUnpair, &Page::unpair },
		{ EsRowAction::RommLibraryState, &Page::addLibraryState },
		{ EsRowAction::RommSync, &Page::synchronize },
		{ EsRowAction::RommApply, &Page::applyLibrary },
		{ EsRowAction::RommSystems, &Page::openSystems },
		{ EsRowAction::RommCollections, &Page::openCollections },
		{ EsRowAction::RommBios, &Page::openBios },
		{ EsRowAction::RommMedias, &Page::openMedia },
		{ EsRowAction::RommSavesState, &Page::addSavesState },
		{ EsRowAction::RommSyncSaves, &Page::synchronizeSaves },
	};
	if (const auto row = ROWS.find(action); row != ROWS.cend())
		(this->*row->second)();
}
