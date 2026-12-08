#include "guis/GuiMetaDataEd.h"

#include "FileData.h"
#include "components/OptionListComponent.h"

#include <string>

void GuiMetaDataEd::buildRows(FileData* file)
{
	mEmulChoice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("Emulator"), false);
	mCoreChoice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("Core"), false);

	// One row per declaration, in the order given by the system's metadata file.
	// Emulator, core, tags and genres have dedicated editors; the other types
	// share the generic value row.
	for (const auto& decl : mMetaDataDecl)
	{
		if (decl.isStatistic)
			continue;

		if (file->getType() != GAME && !decl.visibleForFolder)
			continue;

		if (decl.key == "emulator")
		{
			addEmulatorRow(decl, file);
			continue;
		}

		if (decl.key == "core")
		{
			addCoreRow(decl);
			continue;
		}

		if (decl.key == "genre")
			continue;

		if (decl.key == "tags")
		{
			addTagsRow(decl);
			continue;
		}

		if (decl.key == "genres")
		{
			addGenresRow(decl);
			continue;
		}

		addStandardRow(decl);
	}
}
