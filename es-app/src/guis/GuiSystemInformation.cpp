#include "guis/GuiSystemInformation.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Paths.h"
#include "ThemeData.h"
#include "components/ComponentList.h"
#include "components/TextComponent.h"
#include "es_rust_ui_more.h"
#include "guis/SystemInformationRows.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"

#include <memory>
#include <string>

namespace
{
	void addValue(Window* window, GuiSettings& page, const std::string& name, const std::string& value, bool isWarning = false)
	{
		const auto theme = ThemeData::getMenuTheme();
		const auto& font = theme->Text.font;

		// A long value has its own lines, or it would cover the name
		const float width = font->sizeText(name + "  " + value).x();
		if (es_system_information_own_lines(width, page.getMenu().getSize().x()))
			page.addWithDescription(name, value, nullptr);
		else
			page.addWithLabel(name, std::make_shared<TextComponent>(window, value, font, isWarning ? 0xFF0000FF : theme->Text.color));
	}

	void addDisk(Window* window, GuiSettings& page, const std::string& name, const std::string& mountpoint)
	{
		auto* system = ApiSystem::getInstance();
		addValue(window, page, name, system->getFreeSpaceInfo(mountpoint), system->isAlmostFull(mountpoint));
	}
}   // namespace

GuiSystemInformation::GuiSystemInformation(Window* window)
    : GuiSettings(window, _("INFORMATION"))
{
	addGroup(_("INFORMATION"));
	addValue(window, *this, _("VERSION"), ApiSystem::getInstance()->getVersion());
	addDisk(window, *this, _("USER DISK USAGE"), Paths::getRootPath());
#if !defined(_WIN32)
	addDisk(window, *this, _("SYSTEM DISK USAGE"), "/");
#endif
	for (const auto& disk : Utils::FileSystem::getDirContent("/media"))
		addDisk(window, *this, _("DISK USAGE") + " " + disk, disk);

	const auto system = SystemInformationRows::read();
	if (!system.empty())
		addGroup(_("SYSTEM"));
	for (const auto& [name, value] : system)
		addValue(window, *this, _(name.c_str()), value);

	addGroup(_("VIDEO DRIVER"));
	for (const auto& [name, value] : Renderer::getDriverInformation())
		addValue(window, *this, _(name.c_str()), value);
}
