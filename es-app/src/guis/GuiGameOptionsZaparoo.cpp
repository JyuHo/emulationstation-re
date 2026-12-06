#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "ZaparooSupport.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"

// NFC tags can be written either through Zaparoo or through the system NFC
// service, depending on what is available on the device.
void GuiGameOptions::setupZaparooSection(bool hasZaparoo)
{
	FileData* game = mGame;

	if (!hasZaparoo && !(ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::NFC) && ApiSystem::getInstance()->nfc_is_available()))
		return;

	if (hasZaparoo)
		mMenu.addGroup("ZAPAROO");
	else
		mMenu.addGroup(_("NFC"));

	// The write itself runs in a loading screen; the dialogs report the result.
	mMenu.addEntry(_("WRITE AN NFC TAG FOR THIS GAME"), false, [this, game, hasZaparoo]
	    { mWindow->pushGui(new GuiMsgBox(mWindow, Utils::String::format(_("IN ORDER TO WRITE THE LAUNCH COMMAND FOR\n'%s'\nPRESS THE WRITE BUTTON AND THEN PLACE AN NFC TAG ON THE WRITER").c_str(), game->getName().c_str()), _("WRITE"), [this, game, hasZaparoo]
		      {
				mWindow->pushGui(new GuiLoading<bool>(mWindow, _("PLACE A TAG ON THE WRITER..."),
					[game, hasZaparoo](auto gui)
					{
						if (hasZaparoo)
							return Zaparoo::writeZaparooCard(game->getFullPath());
						else
							return ApiSystem::getInstance()->nfc_write(game->getFullPath());
					},
					[this](bool ok)
					{
						if (!ok)
						{
							mWindow->pushGui(new GuiMsgBox(mWindow, _("AN ERROR OCCURRED"),
								_("CLOSE"), nullptr, ICON_ERROR));
						}
						else
						{
							mWindow->pushGui(new GuiMsgBox(mWindow, _("THE TAG WAS WRITTEN SUCCESSFULLY"),
								_("OK"), nullptr, ICON_INFORMATION));
						}
					}));
				return; }, _("CANCEL"), nullptr)); });
}
