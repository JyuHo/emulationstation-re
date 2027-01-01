#include "guis/GuiMetaDataEd.h"

#include "LocaleES.h"
#include "MetaDataInternal.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

#include <algorithm>

using Utils::RustText::view;

bool GuiMetaDataEd::isChanged(const Row& row) const
{
	const EsMetadataHost host = MetaDataDetail::host();
	return es_metadata_is_changed(row.id, view(mMetaData->get(row.id, false)), view(row.value()), &host);
}

void GuiMetaDataEd::close(bool closeAllWindows)
{
	const auto leave = [this, closeAllWindows, window = mWindow]
	{
		if (!closeAllWindows)
			delete this;
		else
			while (window->peekGui() && window->peekGui() != ViewController::get())
				delete window->peekGui();
	};

	const bool hasChanges = std::any_of(mRows.cbegin(), mRows.cend(), [this](const Row& row)
	    { return isChanged(row); });
	if (hasChanges)
		mWindow->pushGui(new GuiMsgBox(mWindow, _("SAVE CHANGES?"), _("YES"), [this, leave]
		    { save(leave); }, _("NO"), leave));
	else
		leave();
}
