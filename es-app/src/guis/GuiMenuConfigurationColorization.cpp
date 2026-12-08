#include "guis/GuiMenuInternal.h"

// Game Boy and Game Boy Color palette selection.
//
// The palette list is the set of names understood by the Gambatte core; the stored value is
// written to <config>.gb_colorization. The rows only appear for the Game Boy family, or when
// the custom feature files already loaded and the selected system advertises the feature. The
// table is kept next to the code that uses it so the list and its bounds stay together, and
// palette names are passed through untranslated because the core expects them verbatim.

void GuiMenuPages::addConfigurationColorizationOption(ConfigurationContext& context)
{
	Window* mWindow = context.window;
	GuiSettings* systemConfiguration = context.gui;
	const std::string& configName = context.configName;
	SystemData* systemData = context.systemData;
	const std::string& currentEmulator = context.currentEmulator;
	const std::string& currentCore = context.currentCore;

	if (systemData->isFeatureSupported(currentEmulator, currentCore, EmulatorFeatures::colorization))
	{
		// gameboy colorize
		auto colorizations_choices = std::make_shared<OptionListComponent<std::string>>(mWindow, _("COLORIZATION"), false);
		std::string currentColorization = SystemConf::getInstance()->get(configName + ".gb_colorization");
		if (currentColorization.empty())
			currentColorization = std::string("auto");

		colorizations_choices->add(_("AUTO"), "auto", currentColorization == "auto");
		colorizations_choices->add(_("NONE"), "none", currentColorization == "none");

		const char* all_gambate_gc_colors_modes[] = { "GB - DMG",
			"GB - Light",
			"GB - Pocket",
			"GBC - Blue",
			"GBC - Brown",
			"GBC - Dark Blue",
			"GBC - Dark Brown",
			"GBC - Dark Green",
			"GBC - Grayscale",
			"GBC - Green",
			"GBC - Inverted",
			"GBC - Orange",
			"GBC - Pastel Mix",
			"GBC - Red",
			"GBC - Yellow",
			"SGB - 1A",
			"SGB - 1B",
			"SGB - 1C",
			"SGB - 1D",
			"SGB - 1E",
			"SGB - 1F",
			"SGB - 1G",
			"SGB - 1H",
			"SGB - 2A",
			"SGB - 2B",
			"SGB - 2C",
			"SGB - 2D",
			"SGB - 2E",
			"SGB - 2F",
			"SGB - 2G",
			"SGB - 2H",
			"SGB - 3A",
			"SGB - 3B",
			"SGB - 3C",
			"SGB - 3D",
			"SGB - 3E",
			"SGB - 3F",
			"SGB - 3G",
			"SGB - 3H",
			"SGB - 4A",
			"SGB - 4B",
			"SGB - 4C",
			"SGB - 4D",
			"SGB - 4E",
			"SGB - 4F",
			"SGB - 4G",
			"SGB - 4H",
			"Special 1",
			"Special 2",
			"Special 3",
			"TWB01 - 756 Production",
			"TWB02 - AKB48 Pink",
			"TWB03 - Angry Volcano",
			"TWB04 - Anime Expo",
			"TWB05 - Aqours Blue",
			"TWB06 - Aquatic Iro",
			"TWB07 - Bandai Namco",
			"TWB08 - Blossom Pink",
			"TWB09 - Bubbles Blue",
			"TWB10 - Builder Yellow",
			"TWB11 - Buttercup Green",
			"TWB12 - Camouflage",
			"TWB13 - Cardcaptor Pink",
			"TWB14 - Christmas",
			"TWB15 - Crunchyroll Orange",
			"TWB16 - Digivice",
			"TWB17 - Do The Dew",
			"TWB18 - Eevee Brown",
			"TWB19 - Fruity Orange",
			"TWB20 - Game.com",
			"TWB21 - Game Grump Orange",
			"TWB22 - GameKing",
			"TWB23 - Game Master",
			"TWB24 - Ghostly Aoi",
			"TWB25 - Golden Wild",
			"TWB26 - Green Banana",
			"TWB27 - Greenscale",
			"TWB28 - Halloween",
			"TWB29 - Hero Yellow",
			"TWB30 - Hokage Orange",
			"TWB31 - Labo Fawn",
			"TWB32 - Legendary Super Saiyan",
			"TWB33 - Lemon Lime Green",
			"TWB34 - Lime Midori",
			"TWB35 - Mania Plus Green",
			"TWB36 - Microvision",
			"TWB37 - Million Live Gold",
			"TWB38 - Miraitowa Blue",
			"TWB39 - NASCAR",
			"TWB40 - Neo Geo Pocket",
			"TWB41 - Neon Blue",
			"TWB42 - Neon Green",
			"TWB43 - Neon Pink",
			"TWB44 - Neon Red",
			"TWB45 - Neon Yellow",
			"TWB46 - Nick Orange",
			"TWB47 - Nijigasaki Orange",
			"TWB48 - Odyssey Gold",
			"TWB49 - Patrick Star Pink",
			"TWB50 - Pikachu Yellow",
			"TWB51 - Pocket Tales",
			"TWB52 - Pokemon mini",
			"TWB53 - Pretty Guardian Gold",
			"TWB54 - S.E.E.S. Blue",
			"TWB55 - Saint Snow Red",
			"TWB56 - Scooby-Doo Mystery",
			"TWB57 - Shiny Sky Blue",
			"TWB58 - Sidem Green",
			"TWB59 - Slime Blue",
			"TWB60 - Spongebob Yellow",
			"TWB61 - Stone Orange",
			"TWB62 - Straw Hat Red",
			"TWB63 - Superball Ivory",
			"TWB64 - Super Saiyan Blue",
			"TWB65 - Super Saiyan Rose",
			"TWB66 - Supervision",
			"TWB67 - Survey Corps Brown",
			"TWB68 - Tea Midori",
			"TWB69 - TI-83",
			"TWB70 - Tokyo Midtown",
			"TWB71 - Travel Wood",
			"TWB72 - Virtual Boy",
			"TWB73 - VMU",
			"TWB74 - Wisteria Murasaki",
			"TWB75 - WonderSwan",
			"TWB76 - Yellow Banana" };

		int n_all_gambate_gc_colors_modes = 126;
		for (int i = 0; i < n_all_gambate_gc_colors_modes; i++)
			colorizations_choices->add(all_gambate_gc_colors_modes[i], all_gambate_gc_colors_modes[i], currentColorization == std::string(all_gambate_gc_colors_modes[i]));

		if (CustomFeatures::FeaturesLoaded || (!CustomFeatures::FeaturesLoaded && (systemData->getName() == "gb" || systemData->getName() == "gbc" || systemData->getName() == "gb2players" || systemData->getName() == "gbc2players")))   // only for gb, gbc and gb2players
		{
			systemConfiguration->addWithLabel(_("COLORIZATION"), colorizations_choices);
			systemConfiguration->addSaveFunc([colorizations_choices, configName]
			    { SystemConf::getInstance()->set(configName + ".gb_colorization", colorizations_choices->getSelected()); });
		}
	}
}
