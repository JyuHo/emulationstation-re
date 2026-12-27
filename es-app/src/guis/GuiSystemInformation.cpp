#include "guis/GuiSystemInformation.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Paths.h"
#include "ThemeData.h"
#include "components/ComponentList.h"
#include "components/TextComponent.h"
#include "es_rust_views.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

#include <memory>
#include <utility>
#include <vector>

namespace
{
	void addValue(Window* window, GuiSettings& page, const std::string& name, const std::string& value, bool isWarning = false)
	{
		const auto theme = ThemeData::getMenuTheme();
		const auto& font = theme->Text.font;

		// A long value has its own lines, or it would cover the name
		const float width = font->sizeText(name + "  " + value).x();
		if (width > page.getMenu().getSize().x() - COMPONENT_LIST_ROW_PADDING)
			page.addWithDescription(name, value, nullptr);
		else
			page.addWithLabel(name, std::make_shared<TextComponent>(window, value, font, isWarning ? 0xFF0000FF : theme->Text.color));
	}

	void addDisk(Window* window, GuiSettings& page, const std::string& name, const std::string& mountpoint)
	{
		auto* system = ApiSystem::getInstance();
		addValue(window, page, name, system->getFreeSpaceInfo(mountpoint), system->isAlmostFull(mountpoint));
	}

	void addSystem(Window* window, GuiSettings& page)
	{
		const auto lines = ApiSystem::getInstance()->getSystemInformations();
		const auto views = Utils::RustText::views(lines);
		std::vector<std::pair<std::string, std::string>> rows;
		es_system_information({ views.data(), views.size() }, &rows, [](void* out, EsText name, EsText value)
		    { static_cast<decltype(rows)*>(out)->emplace_back(Utils::RustText::text(name), Utils::RustText::text(value)); });
		if (rows.empty())
			return;

		page.addGroup(_("SYSTEM"));
		for (const auto& [name, value] : rows)
			addValue(window, page, _(name.c_str()), value);
	}
}   // namespace

GuiSystemInformation::GuiSystemInformation(Window* window)
    : GuiSettings(window, _("INFORMATION"))
{
	addGroup(_("INFORMATION"));
	addValue(window, *this, _("VERSION"), ApiSystem::getInstance()->getVersion());
	addDisk(window, *this, _("USER DISK USAGE"), Paths::getRootPath());
	addDisk(window, *this, _("SYSTEM DISK USAGE"), "/");
	for (const auto& disk : Utils::FileSystem::getDirContent("/media"))
		addDisk(window, *this, _("DISK USAGE") + " " + disk, disk);

	addSystem(window, *this);

	addGroup(_("VIDEO DRIVER"));
	for (const auto& [name, value] : Renderer::getDriverInformation())
		addValue(window, *this, _(name.c_str()), value);
}
