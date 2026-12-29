#include "ScreenSaverHostInternal.h"

#include "Paths.h"
#include "ThemeData.h"
#include "es_rust_screensaver.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <cstdint>
#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{

	bool exists(void*, EsText path) noexcept
	{
		return Utils::FileSystem::exists(text(path));
	}

	bool isDirectory(void*, EsText path) noexcept
	{
		return Utils::FileSystem::isDirectory(text(path));
	}

	bool isRegularFile(void*, EsText path) noexcept
	{
		return Utils::FileSystem::isRegularFile(text(path));
	}

	void dirContent(void*, EsText dir, bool recursive, void* out, EsSaverAddPath add) noexcept
	{
		const Utils::FileSystem::stringList content = Utils::FileSystem::getDirContent(text(dir), recursive);
		for (const std::string& path : content)
			add(out, view(path));
	}

	void readText(void*, EsText path, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(Utils::FileSystem::readAllText(text(path)), out, append);
	}

	void screenshotPath(void*, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(Paths::getScreenShotPath(), out, append);
	}

	void menuFontPath(void*, void* out, EsAppend append) noexcept
	{
		screenSaverHostGive(ThemeData::getMenuTheme()->Text.font->getPath(), out, append);
	}

	float letterHeight(void*, int32_t size, EsText fontPath) noexcept
	{
		return Font::get(size, text(fontPath))->getLetterHeight();
	}
}   // namespace

void screenSaverHostFillFiles(EsSaverHost& host)
{
	host.exists = exists;
	host.isDirectory = isDirectory;
	host.isRegularFile = isRegularFile;
	host.dirContent = dirContent;
	host.readText = readText;
	host.screenshotPath = screenshotPath;
	host.menuFontPath = menuFontPath;
	host.letterHeight = letterHeight;
}
