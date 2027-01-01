#include "versus/VersusCartridges.h"

#include "FileData.h"
#include "versus/VersusGamesHost.h"

FileData* VersusCartridges::find(const Versus& versus)
{
	VersusGamesHostContext context;
	const EsVersusGamesHost host = versusGamesHost(context);
	return static_cast<FileData*>(es_versus_find_cartridge(versus.get(), &host));
}
