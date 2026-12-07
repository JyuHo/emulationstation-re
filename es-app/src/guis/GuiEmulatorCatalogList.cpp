// List of the emulator catalog: one row per emulator or core of the selected tab, with its state,
// version, systems and queue marker. The helpers below format the details shared by those rows.
#include "guis/GuiEmulatorCatalog.h"
#include "guis/GuiEmulatorCatalogInternal.h"

#include "LocaleES.h"
#include "catalog/CatalogInstaller.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <string>
#include <vector>

using namespace catalog;

namespace GuiEmulatorCatalogDetail
{
	std::string buildText(const Build* build)
	{
		if (build == nullptr)
			return _("Requires Flatpak");

		if (build->type == BuildType::Flatpak)
			return "Flatpak  " + build->ref;

		std::string text = (build->type == BuildType::AppImage ? "AppImage" : _("Archive")) + std::string("  ") + build->version;
		if (build->size > 0)
			text += _U("    ") + Utils::FileSystem::megaBytesToString(build->size / (1024 * 1024));
		return text;
	}

}   // namespace GuiEmulatorCatalogDetail

using GuiEmulatorCatalogDetail::buildText;

namespace
{
	std::string stateText(State state)
	{
		switch (state)
		{
		case State::Installed:
			return _("INSTALLED");
		case State::UpdateAvailable:
			return _("UPDATE AVAILABLE");
		case State::System:
			return _("INSTALLED BY THE SYSTEM");
		default:
			return _("NOT INSTALLED");
		}
	}

	std::string systemsText(const std::vector<std::string>& systems)
	{
		if (systems.empty())
			return "";

		return _U("  ") + Utils::String::join(systems, ", ");
	}

	bool isPending(int install, int uninstall, const std::string& id)
	{
		return ContentInstaller::IsInQueue((ContentInstaller::ContentType)install, id) ||
		    ContentInstaller::IsInQueue((ContentInstaller::ContentType)uninstall, id);
	}
}   // namespace

// The details of a row combine the state, the description, the preferred build and the systems; a
// queued item only says so, since its version may change before the download starts.
void GuiEmulatorCatalog::loadList()
{
	int idx = mList->getCursorIndex();
	mList->clear();

	const auto& theme = ThemeData::getMenuTheme();
	int count = 0;

	auto addRow = [&](const std::shared_ptr<GuiEmulatorCatalogEntry>& entry, bool pending, const std::function<void()>& onAccept)
	{
		ComponentListRow row;
		row.addElement(entry, true);
		if (!pending)
			row.makeAcceptInputHandler(onAccept);

		mList->addRow(row, count == idx);
		count++;
	};

	if (mCatalog && mTab == TAB_STANDALONE)
	{
		bool flatpak = CatalogInstaller::isFlatpakAvailable();

		for (auto& emu : mCatalog->emulators)
		{
			auto state = CatalogInstaller::state(emu, mInstalled);
			bool pending = isPending(ContentInstaller::CONTENT_EMULATOR_INSTALL, ContentInstaller::CONTENT_EMULATOR_UNINSTALL, emu.id);

			std::string details;
			if (pending)
				details = _("CURRENTLY IN DOWNLOAD QUEUE");
			else
			{
				details = stateText(state);
				if (!emu.description.empty())
					details += "  " + emu.description;
				details += "\r\n" + buildText(preferredBuild(emu, flatpak));
				auto systems = systemsText(emu.systems);
				if (!systems.empty())
					details += "\r\n" + systems;
			}

			auto entry = std::make_shared<GuiEmulatorCatalogEntry>(mWindow, emu.name, details, emu.logo, state, pending);
			std::string id = emu.id;
			addRow(entry, pending, [this, id]
			    {
				if (mCatalog)
					if (auto e = mCatalog->findEmulator(id))
						showEmulator(*e); });
		}
	}
	else if (mCatalog && mTab == TAB_CORES)
	{
		for (auto& core : mCatalog->cores)
		{
			auto state = CatalogInstaller::state(core, mInstalled);
			bool pending = isPending(ContentInstaller::CONTENT_CORE_INSTALL, ContentInstaller::CONTENT_CORE_UNINSTALL, core.id);

			std::string details;
			if (pending)
				details = _("CURRENTLY IN DOWNLOAD QUEUE");
			else
			{
				details = stateText(state) + _U("    ") + core.version;
				auto systems = systemsText(core.systems);
				if (!systems.empty())
					details += "\r\n" + systems;
			}

			auto entry = std::make_shared<GuiEmulatorCatalogEntry>(mWindow, core.name, details, "", state, pending);
			std::string id = core.id;
			addRow(entry, pending, [this, id]
			    {
				if (mCatalog)
					if (auto c = mCatalog->findCore(id))
						showCore(*c); });
		}
	}

	if (count == 0)
	{
		ComponentListRow row;
		row.selectable = false;
		auto text = std::make_shared<TextComponent>(mWindow, mCatalog ? _("No items") : _("Cannot load the catalog") + std::string(": ") + mError,
		    theme->TextSmall.font, theme->Text.color, ALIGN_CENTER);
		row.addElement(text, true);
		mList->addRow(row, false, false);
	}

	centerWindow();
}
