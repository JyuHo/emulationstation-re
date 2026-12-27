#include "ThemeHost.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/MathExprCall.h"
#include "utils/Platform.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void give(const std::string& result, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(result.data()), result.size());
	}

	void getSetting(EsText name, void* out, EsAppend append) noexcept
	{
		give(Settings::getInstance()->getString(text(name)), out, append);
	}

	bool exists(EsText path) noexcept
	{
		return Utils::FileSystem::exists(text(path));
	}

	bool hasFile(EsText path) noexcept
	{
		return ResourceManager::getInstance()->fileExists(text(path));
	}

	void resolve(EsText path, EsText folder, void* out, EsAppend append) noexcept
	{
		give(Utils::FileSystem::resolveRelativePath(text(path), text(folder), true), out, append);
	}

	void log(uint8_t level, EsText message) noexcept
	{
		if (level == 0)
			LOG(LogError) << text(message);
		else if (level == 1)
			LOG(LogWarning) << text(message);
		else
			LOG(LogDebug) << text(message);
	}
}   // namespace

ThemeHost::ThemeHost()
    : mArchitecture(Utils::Platform::getArchString()), mThemes(Paths::getUserThemesPath())
{
	mHost.isSmallScreen = Renderer::isSmallScreen();
	mHost.isVerticalScreen = Renderer::getScreenHeight() > Renderer::getScreenWidth();
	mHost.showsHelp = Settings::getInstance()->getBool("ShowHelpPrompts");
	mHost.architecture = view(mArchitecture);
	mHost.themes = view(mThemes);
	mHost.setting = getSetting;
	mHost.exists = exists;
	mHost.hasFile = hasFile;
	mHost.resolve = resolve;
	mHost.call = Utils::callMethod;
	mHost.log = log;
}
