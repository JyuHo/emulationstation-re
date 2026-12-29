// The rows of the emulator catalog: one for each emulator or core of the tab. What they say is in Rust:
// rust/es-utils/src/installer_rows.rs
#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "catalog/CatalogInstaller.h"
#include "utils/FileSystemUtil.h"
#include "guis/InstallerTexts.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using namespace catalog;
using Utils::RustText::text;
using Utils::RustText::view;

enum CatalogTab
{
	TAB_STANDALONE,
	TAB_CORES,
};

namespace GuiEmulatorCatalogDetail
{
	EsInstallState shown(State state)
	{
		switch (state)
		{
		case State::Installed:
			return EsInstallState::Installed;
		case State::UpdateAvailable:
			return EsInstallState::UpdateAvailable;
		case State::System:
			return EsInstallState::System;
		default:
			return EsInstallState::Available;
		}
	}

	static EsInstallBuildKind kindOf(BuildType type)
	{
		switch (type)
		{
		case BuildType::AppImage:
			return EsInstallBuildKind::AppImage;
		case BuildType::Flatpak:
			return EsInstallBuildKind::Flatpak;
		default:
			return EsInstallBuildKind::Archive;
		}
	}

	ShownBuild::ShownBuild(const Build* build)
	    : mBuild({ EsInstallBuildKind::None, view(""), view("") })
	{
		if (build == nullptr)
			return;

		if (build->size > 0)
			mSize = Utils::FileSystem::megaBytesToString(build->size / (1024 * 1024));
		mBuild = { kindOf(build->type), view(build->type == BuildType::Flatpak ? build->ref : build->version), view(mSize) };
	}

	std::string ShownBuild::text() const
	{
		std::string text;
		es_build_text(&mBuild, &text, sayInstallerText);
		return text;
	}
}   // namespace GuiEmulatorCatalogDetail

static InstallerItem makeItem(const std::string& id, const std::string& name, const EsInstallProgram& program)
{
	InstallerItem item;
	item.id = id;
	item.title = name;
	item.isPending = program.isPending;
	item.sign = text(es_installer_sign(program.state, program.isPending, false));
	es_program_details(&program, &item.details, sayInstallerText);
	return item;
}

InstallerItem GuiEmulatorCatalog::itemOf(const Emulator& emulator) const
{
	const bool isPending = ContentInstaller::IsInQueue(ContentInstaller::CONTENT_EMULATOR_INSTALL, emulator.id) || ContentInstaller::IsInQueue(ContentInstaller::CONTENT_EMULATOR_UNINSTALL, emulator.id) ||
	    ContentInstaller::IsInQueue(ContentInstaller::CONTENT_EMULATOR_ERASE, emulator.id);
	const GuiEmulatorCatalogDetail::ShownBuild build(preferredBuild(emulator, CatalogInstaller::isFlatpakAvailable()));
	const std::string systems = Utils::String::join(emulator.systems, ", ");
	const auto state = GuiEmulatorCatalogDetail::shown(CatalogInstaller::state(emulator, mInstalled));

	InstallerItem item = makeItem(emulator.id, emulator.name, { state, isPending, view(emulator.description), build.get(), view(""), view(systems) });
	item.picture = emulator.logo;
	return item;
}

InstallerItem GuiEmulatorCatalog::itemOf(const Core& core) const
{
	const bool isPending = ContentInstaller::IsInQueue(ContentInstaller::CONTENT_CORE_INSTALL, core.id) || ContentInstaller::IsInQueue(ContentInstaller::CONTENT_CORE_UNINSTALL, core.id);
	const std::string systems = Utils::String::join(core.systems, ", ");
	const auto state = GuiEmulatorCatalogDetail::shown(CatalogInstaller::state(core, mInstalled));
	InstallerItem item = makeItem(core.id, core.name, { state, isPending, view(""), nullptr, view(core.version), view(systems) });
	// Every core runs in RetroArch: they all show its logo
	if (const Emulator* retroarch = mCatalog ? mCatalog->findEmulator("retroarch") : nullptr)
		item.picture = retroarch->logo;
	return item;
}

std::vector<InstallerItem> GuiEmulatorCatalog::getItems(int tab)
{
	std::vector<InstallerItem> items;
	if (!mCatalog)
		return items;

	if (tab == TAB_STANDALONE)
		for (const auto& emulator : mCatalog->emulators)
			items.push_back(itemOf(emulator));
	else
		for (const auto& core : mCatalog->cores)
			items.push_back(itemOf(core));
	return items;
}

void GuiEmulatorCatalog::open(int tab, const InstallerItem& item)
{
	if (!mCatalog)
		return;

	if (tab == TAB_STANDALONE)
	{
		if (const auto* emulator = mCatalog->findEmulator(item.id))
			openEmulator(*emulator);
	}
	else if (const auto* core = mCatalog->findCore(item.id))
		openCore(*core);
}
