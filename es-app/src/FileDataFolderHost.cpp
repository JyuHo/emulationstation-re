// The assembly of the host that gives the objects, the settings and the filter index to the folder
// display rules of Rust. Each group of callbacks lives in its own file.
#include "FileDataFolderRustHost.h"

const EsFolderDisplayHost& fileDataFolderDisplayHost()
{
	static const EsFolderDisplayHost host = {
		nullptr,
		FileDataFolderHost::folderSystem,
		FileDataFolderHost::fileSource,
		FileDataFolderHost::systemToView,
		FileDataFolderHost::fileIsGame,
		FileDataFolderHost::fileIsFolder,
		FileDataFolderHost::folderIsVirtualStorage,
		FileDataFolderHost::fileHidden,
		FileDataFolderHost::fileKidGame,
		FileDataFolderHost::folderChildCount,
		FileDataFolderHost::fileFileName,
		FileDataFolderHost::folderUniqueGame,
		FileDataFolderHost::systemName,
		FileDataFolderHost::systemFolderViewMode,
		FileDataFolderHost::systemIsGameSystem,
		FileDataFolderHost::systemIsCollection,
		FileDataFolderHost::systemIsGroupChild,
		FileDataFolderHost::systemShowHidden,
		FileDataFolderHost::systemHiddenExtensions,
		FileDataFolderHost::systemShowFavoritesFirst,
		FileDataFolderHost::settingShowHiddenFiles,
		FileDataFolderHost::settingForceDisableFilters,
		FileDataFolderHost::settingShowFoldersFirst,
		FileDataFolderHost::uiModeIsKiosk,
		FileDataFolderHost::uiModeIsKid,
		FileDataFolderHost::folderItems,
		FileDataFolderHost::folderHiddenVersions,
		FileDataFolderHost::systemIndex,
		FileDataFolderHost::indexIsFiltered,
		FileDataFolderHost::indexScore,
		FileDataFolderHost::indexHasRelevancy,
		FileDataFolderHost::folderDisplayedChildren,
		FileDataFolderHost::cursorStackPush,
		FileDataFolderHost::cursorStackPop,
		FileDataFolderHost::cursorStackEmpty,
	};
	return host;
}
