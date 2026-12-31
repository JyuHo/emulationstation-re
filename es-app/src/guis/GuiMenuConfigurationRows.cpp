#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "utils/RustText.h"

// The configuration of a system or a game: what its emulator can do, and the rows that need more than a list.

// The questions that Rust asks about the rows of the page
bool GuiMenuPages::hasConfigurationNeed(const ConfigurationContext& context, const EsSettingsNeed& need)
{
	const std::string key = Utils::RustText::text(need.key);
	switch (need.kind)
	{
	case EsSettingsNeedKind::Feature:
		return context.systemData->isFeatureSupported(context.currentEmulator, context.currentCore, static_cast<EmulatorFeatures::Features>(need.feature));
	case EsSettingsNeedKind::NotOption:
		return !context.customFeatures.hasFeature(key);
	case EsSettingsNeedKind::Systems:
	{
		const auto names = Utils::String::split(key, ' ');
		return CustomFeatures::FeaturesLoaded || std::find(names.cbegin(), names.cend(), context.systemData->getName()) != names.cend();
	}
	default:
		return false;
	}
}

// The overlays: the ones of RetroArch, or ours for the emulators that have none
void GuiMenuPages::addConfigurationDecorations(const ConfigurationContext& context)
{
	const bool isAvailable = es_decorations_available(context.isRetroArch, ApiSystem::getInstance()->isScriptingSupported(ApiSystem::DECORATIONS),
	    GuiMenuInternal::isStandaloneBezelEmulator(context.launchedEmulator), GameBezel::isEnabled());
	if (!isAvailable)
		return;

	const auto sets = GuiMenu::getDecorationsSets(context.systemData);
	if (!sets.empty())
		addDecorationSetOptionListComponent(context.window, context.gui, sets, context.configName);
}

// The options of the files of the features: of the game, of the emulator and of the system
void GuiMenuPages::addConfigurationFeatures(const ConfigurationContext& context)
{
	SystemData* system = context.systemData;
	const std::string emulator = context.currentEmulator.empty() ? system->getEmulator(true) : context.currentEmulator;
	const std::string core = context.currentCore.empty() ? system->getCore(true) : context.currentCore;
	addFeatures(context.customFeatures, context.window, context.gui, context.configName, system->getName(), emulator, core, _("SETTINGS"), true);
}

void GuiMenuPages::addConfigurationPadToKeyboard(const ConfigurationContext& context)
{
	if (context.fileData != nullptr || !context.systemData->isCurrentFeatureSupported(EmulatorFeatures::Features::padTokeyboard))
		return;

	const std::string label = context.systemData->hasKeyboardMapping() ? _("EDIT PADTOKEY PROFILE") : _("CREATE PADTOKEY PROFILE");
	context.gui->addEntry(label, true, [window = context.window, system = context.systemData]
	    { GuiMenu::editKeyboardMappings(window, system, true); });
}

// The game that ES starts by itself
void GuiMenuPages::addConfigurationBootGame(const ConfigurationContext& context)
{
	FileData* game = context.fileData;
	if (game == nullptr)
		return;

	const std::string path = game->getFullPath();
	auto isBootGame = std::make_shared<SwitchComponent>(context.window, SystemConf::getInstance()->get("global.bootgame.path") == path);
	context.gui->addWithLabel(_("LAUNCH THIS GAME AT STARTUP"), isBootGame);
	context.gui->addSaveFunc([isBootGame, game, path]
	    {
		if (!isBootGame->changed())
			return;
		SystemConf::getInstance()->set("global.bootgame.path", isBootGame->getState() ? path : "");
		SystemConf::getInstance()->set("global.bootgame.cmd", isBootGame->getState() ? game->getlaunchCommand(false) : ""); });
}

// The rows that C++ makes, in the order that Rust gives, then the entry of the latency
void GuiMenuPages::addConfigurationRow(const ConfigurationContext& context, EsRowAction action)
{
	switch (action)
	{
	case EsRowAction::Emulator:
		addConfigurationEmulatorChoice(context);
		break;
	case EsRowAction::VideoMode:
		addVideoModeOption(context.window, context.gui, context.configName);
		break;
	case EsRowAction::Shaders:
		if (context.isRetroArch)
			addShaderOption(context.window, context.gui, context.configName, context.systemData->getName(), context.currentEmulator, context.currentCore);
		break;
	case EsRowAction::VideoFilters:
		if (context.isRetroArch)
			addVideoFilterOption(context.window, context.gui, context.configName, context.systemData->getName(), context.currentEmulator, context.currentCore);
		break;
	case EsRowAction::Decorations:
		addConfigurationDecorations(context);
		break;
	case EsRowAction::Latency:
		openLatencyReductionConfiguration(context.window, context.configName);
		break;
	case EsRowAction::Features:
		addConfigurationFeatures(context);
		break;
	case EsRowAction::PadToKeyboard:
		addConfigurationPadToKeyboard(context);
		break;
	case EsRowAction::BootGame:
		addConfigurationBootGame(context);
		break;
	default:
		break;
	}
}
