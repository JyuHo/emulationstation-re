#pragma once

// The host that gives FolderData, FileData, the filter index and the settings to the folder display
// rules of Rust (rust/es-utils/src/folder_display.rs).

#include "es_rust_folder_display.h"

#include <string>

const EsFolderDisplayHost& fileDataFolderDisplayHost();

namespace FileDataFolderHost
{
	inline void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void* folderSystem(void*, void*);
	void* fileSource(void*, void*);
	void* systemToView(void*, void*);
	bool fileIsGame(void*, void*);
	bool fileIsFolder(void*, void*);
	bool folderIsVirtualStorage(void*, void*);
	bool fileHidden(void*, void*);
	bool fileKidGame(void*, void*);
	size_t folderChildCount(void*, void*);
	void fileFileName(void*, void*, void*, EsAppend);
	void* folderUniqueGame(void*, void*);
	void systemName(void*, void*, void*, EsAppend);
	void systemFolderViewMode(void*, void*, void*, EsAppend);
	bool systemIsGameSystem(void*, void*);
	bool systemIsCollection(void*, void*);
	bool systemIsGroupChild(void*, void*);

	void systemShowHidden(void*, void*, void*, EsAppend);
	void systemHiddenExtensions(void*, void*, void*, EsAppend);
	bool systemShowFavoritesFirst(void*, void*);
	bool settingShowHiddenFiles(void*);
	bool settingForceDisableFilters(void*);
	bool settingShowFoldersFirst(void*);
	bool uiModeIsKiosk(void*);
	bool uiModeIsKid(void*);

	void folderItems(void*, void*, bool, void*, void*, EsFolderAddFile);
	void folderHiddenVersions(void*, const void* const*, size_t, bool, uint8_t*);
	void* systemIndex(void*, void*);
	bool indexIsFiltered(void*, void*);
	int32_t indexScore(void*, void*, void*);
	bool indexHasRelevancy(void*, void*);
	void folderDisplayedChildren(void*, void*, void*, EsFolderAddFile);
	void cursorStackPush(void*, void*);
	void cursorStackPop(void*);
	bool cursorStackEmpty(void*);
}   // namespace FileDataFolderHost
