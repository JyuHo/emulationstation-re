#pragma once
#ifndef ES_APP_GUIS_GUI_MENU_H
#define ES_APP_GUIS_GUI_MENU_H

#include "components/MenuComponent.h"
#include "GuiComponent.h"
#include "guis/GuiMenuPages.h"
#include "components/OptionListComponent.h"
#include <SystemData.h>
#include "KeyboardMapping.h"

enum class EsMenuAction : uint8_t;

// Main menu entry point. The settings pages themselves live in GuiMenuPages and are split by
// area across the GuiMenu*.cpp files; this class keeps the menu rows and the version footer.
class GuiMenu : public GuiComponent, private GuiMenuPages
{
  public:
	GuiMenu(Window* window, bool animate = true);

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;
	static void openQuitMenu_static(Window* window, bool quickAccessMenu = false, bool animate = true);

	static void popSystemConfigurationGui(Window* mWindow, SystemData* systemData);
	static void popGameConfigurationGui(Window* mWindow, FileData* fileData);

	static void openThemeConfiguration(Window* mWindow, GuiComponent* s, const std::shared_ptr<OptionListComponent<std::string>>& theme_set, const std::string& systemTheme = "");

	static void updateGameLists(Window* window, bool confirm = true);
	static void editKeyboardMappings(Window* window, IKeyboardMapContainer* mapping, bool editable);

  private:
	using GuiMenuPages::mWindow;

	void addEntry(const std::string& name, bool add_arrow, const std::function<void()>& func, const std::string& iconName = "");
	static uint32_t facts();
	void addEntries();
	void follow(EsMenuAction action);
	void addVersionInfo();
	static void addSongEntries(Window* window, GuiSettings* page);

	MenuComponent mMenu;
	std::shared_ptr<TextComponent> mVersion;

  public:
	static std::vector<DecorationSetInfo> getDecorationsSets(SystemData* system = nullptr);

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;
};

#endif   // ES_APP_GUIS_GUI_MENU_H
