#include "SaveStateLayouts.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

using Utils::RustText::text;
using Utils::RustText::view;

using Layouts = std::vector<std::shared_ptr<SaveStateConfig>>;

static void addLayout(void* out, const EsStateLayout* layout) noexcept
{
	auto config = std::make_shared<SaveStateConfig>();
	config->emulator = text(layout->emulator);
	config->core = text(layout->core);
	config->gameKey = text(layout->gameKey);
	config->directory = text(layout->directory);
	config->file = text(layout->file);
	config->image = text(layout->image);
	config->autosave_file = text(layout->autosaveFile);
	config->autosave_image = text(layout->autosaveImage);
	config->romGroup = layout->romGroup;
	config->slotGroup = layout->slotGroup;
	config->extraGroup = layout->extraGroup;
	config->firstslot = layout->firstSlot;
	config->nofileextension = layout->withoutExtension;
	config->autosave = layout->autosave;
	config->incremental = layout->incremental;
	config->racommands = layout->isRetroArch;
	static_cast<Layouts*>(out)->push_back(config);
}

Layouts SaveStateLayouts::read(const System& system, const Utils::Xml::Node& savestates)
{
	std::vector<std::vector<EsText>> cores;
	std::vector<EsStateEmulator> emulators;
	for (const Emulator& emulator : system.emulators)
	{
		const std::vector<EsText>& names = cores.emplace_back(Utils::RustText::views(emulator.cores));
		emulators.push_back({ view(emulator.name), { names.data(), names.size() } });
	}

	const EsStateSystem data = { view(system.name), view(system.defaultEmulator), view(system.defaultCore), emulators.data(), emulators.size() };
	const EsXml* file = savestates.index() == 0 ? nullptr : savestates.document();
	Layouts layouts;
	es_state_layouts(&data, file, savestates.index(), &layouts, addLayout);
	return layouts;
}

Layouts SaveStateLayouts::builtIn(const std::string& emulator)
{
	Layouts layouts = read({ "", "", "", { { emulator, {} } } }, {});
	layouts.erase(layouts.begin());   // the one of RetroArch
	return layouts;
}

bool SaveStateConfig::readFile(const std::string& filename, void* out, void (*set)(void* out, const EsState* state)) const
{
	const std::string none;
	const EsStatePatterns patterns = { view(file), view(image), view(autosave ? autosave_file : none), view(autosave ? autosave_image : none), romGroup, slotGroup, extraGroup };
	return es_state_read(&patterns, view(filename), out, set);
}
