#include "Paths.h"

#include "PathsSystem.h"
#include "es_rust_paths.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	// The host of Paths: PathsSystem for the OS folders and Utils::FileSystem for the disk, so the
	// cache and the rights of the files stay those of ES.
	void give(void* out, EsAppend add, std::string_view value)
	{
		add(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void hostHome(void* /*context*/, void* out, EsAppend add)
	{
		give(out, add, PathsSystem::home());
	}

	void hostFilesFolder(void* /*context*/, EsText folder, void* out, EsAppend add)
	{
		give(out, add, PathsSystem::filesFolder(text(folder)));
	}

	void hostUserFolders(void* /*context*/, EsText home, bool isHomeChosen, void* out, EsAppend add)
	{
		const PathsSystem::UserFolders folders = PathsSystem::userFolders(text(home), isHomeChosen);
		give(out, add, folders.config);
		give(out, add, folders.data);
		give(out, add, folders.cache);
		give(out, add, folders.state);
		give(out, add, folders.media);
		give(out, add, folders.emulators);
		give(out, add, folders.cores);
		give(out, add, folders.games);
	}

	void hostRuntimeFolder(void* /*context*/, EsText state, void* out, EsAppend add)
	{
		give(out, add, PathsSystem::runtimeFolder(text(state)));
	}

	void hostConfigFolders(void* /*context*/, void* out, EsAppend add)
	{
		for (const std::string& folder : PathsSystem::configFolders())
			give(out, add, folder);
	}

	void hostDataFolders(void* /*context*/, void* out, EsAppend add)
	{
		for (const std::string& folder : PathsSystem::dataFolders())
			give(out, add, folder);
	}

	void hostVideoFilterFolders(void* /*context*/, void* out, EsAppend add)
	{
		for (const std::string& folder : PathsSystem::videoFilterFolders())
			give(out, add, folder);
	}

	void hostCwd(void* /*context*/, void* out, EsAppend add)
	{
		give(out, add, Utils::FileSystem::getCWDPath());
	}

	bool hostExists(void* /*context*/, EsText path)
	{
		return Utils::FileSystem::exists(text(path));
	}

	bool hostIsDirectory(void* /*context*/, EsText path)
	{
		return Utils::FileSystem::isDirectory(text(path));
	}

	bool hostIsRegularFile(void* /*context*/, EsText path)
	{
		return Utils::FileSystem::isRegularFile(text(path));
	}

	bool hostCreateDirectory(void* /*context*/, EsText path)
	{
		return Utils::FileSystem::createDirectory(text(path));
	}

	void hostListFolder(void* /*context*/, EsText path, void* out, EsAppend add)
	{
		for (const std::string& entry : Utils::FileSystem::getDirContent(text(path), false, false))
			give(out, add, entry);
	}

	bool hostCopyFile(void* /*context*/, EsText from, EsText to)
	{
		return Utils::FileSystem::copyFile(text(from), text(to));
	}

	void hostSetMode(void* /*context*/, EsText path, uint32_t mode)
	{
		chmod(text(path).c_str(), static_cast<int>(mode));
	}

	void hostReadLines(void* /*context*/, EsText path, void* out, EsAppend add)
	{
		std::ifstream file(text(path));
		std::string line;
		while (std::getline(file, line))
			give(out, add, line);
	}

	void hostReadText(void* /*context*/, EsText path, void* out, EsAppend add)
	{
		es_paths_read_text(path, out, add);
	}

	bool hostEntryExists(void* /*context*/, EsText path)
	{
		return es_paths_entry_exists(path);
	}

	bool hostEntryIsDirectory(void* /*context*/, EsText path)
	{
		return es_paths_entry_is_directory(path);
	}

	bool hostRename(void* /*context*/, EsText from, EsText to)
	{
		return es_paths_rename(from, to);
	}

	bool hostCreateFolderAll(void* /*context*/, EsText path)
	{
		return es_paths_create_folder_all(path);
	}

	void hostStderr(void* /*context*/, EsText message)
	{
		if (message.length > 0)
			std::cerr.write(reinterpret_cast<const char*>(message.data), static_cast<std::streamsize>(message.length));
	}

	const EsPathsHost HOST = {
		nullptr,
		hostHome,
		hostFilesFolder,
		hostUserFolders,
		hostRuntimeFolder,
		hostConfigFolders,
		hostDataFolders,
		hostVideoFilterFolders,
		hostCwd,
		hostExists,
		hostIsDirectory,
		hostIsRegularFile,
		hostCreateDirectory,
		hostListFolder,
		hostCopyFile,
		hostSetMode,
		hostReadLines,
		hostReadText,
		hostEntryExists,
		hostEntryIsDirectory,
		hostRename,
		hostCreateFolderAll,
		hostStderr,
#ifdef _WIN32
		true,
#else
		false,
#endif
	};
}   // namespace

EsPaths* Paths::rustState()
{
	static EsPaths* state = es_paths_new();
	return state;
}

const EsPathsHost* Paths::rustHost()
{
	return &HOST;
}
