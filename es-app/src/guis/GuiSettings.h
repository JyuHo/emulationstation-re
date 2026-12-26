#pragma once
#ifndef ES_APP_GUIS_GUI_SETTINGS_H
#define ES_APP_GUIS_GUI_SETTINGS_H

#include "components/MenuComponent.h"
#include "es_rust_settings_page.h"
#include "guis/GuiFileBrowser.h"

// Generic settings screen: wraps a MenuComponent with a list of rows, tabs and a save phase.
// Rows can be added directly, through helper builders (switches, option lists, text and file
// pickers) or as sub menus; every row registers the callback that persists its value, which is
// executed once when the screen closes.

class SwitchComponent;

// What the rows described in Rust need from their page
struct SettingsPartLinks
{
	std::function<void(EsRowAction)> open;            // what the entries do. Called at once for a row that C++ makes
	std::function<void(const std::string&)> reopen;   // makes the page again: the value of this key has changed
	std::string chosen;                               // the key of the row where the cursor is, if it is not the first one
};

// This is just a really simple template for a GUI that calls some save functions when closed.
class GuiSettings : public GuiComponent
{
public:
	GuiSettings(Window* window, 
		const std::string& title,
		const std::string& customButton = "",
		const std::function<void(GuiSettings*)>& func = nullptr,
		bool animate = false,
		bool tabbedUI = false);
	GuiSettings(Window* window, const std::string& title, bool tabbedUI);

	~GuiSettings() override; // just calls save();

	void save();
	void close();
	// Saves and closes the page, then opens another one, for the rows that change the page. It waits for the end of the
	// current key: the row that asks for it is still at work, and would be deleted with the page
	void replaceWith(const std::function<void()>& open);

	inline void setUpdateType(ComponentListFlags::UpdateType updateType) 
	{ 		
		mMenu.setUpdateType(updateType); 
	}

	inline void clear()
	{
		mMenu.clear();
	}

	inline void addRow(const ComponentListRow& row) 
	{ 
		mMenu.addRow(row); 
	}

        inline void addWithLabel(const std::string& label, const std::shared_ptr<GuiComponent>& comp, bool setCursorHere = false, const std::function<void()>& func = nullptr)
	{ 
		mMenu.addWithLabel(label, comp, func, "", setCursorHere);
	}

	inline void addWithDescription(const std::string& label, const std::string& description, const std::shared_ptr<GuiComponent>& comp, bool setCursorHere = false) 
	{ 
		mMenu.addWithDescription(label, description, comp, nullptr, "", setCursorHere, true); 
	}

	inline void addWithDescription(const std::string& label, const std::string& description, const std::shared_ptr<GuiComponent>& comp, const std::function<void()>& func, const std::string iconName = "", bool setCursorHere = false, /*bool invert_when_selected = true,*/ bool multiLine = false) 
	{ 
		mMenu.addWithDescription(label, description, comp, func, iconName, setCursorHere, multiLine); 
	}

	inline void addSaveFunc(const std::function<void()>& func) 
	{ 
		mSaveFuncs.push_back(func); 
	}

	inline void addEntry(const std::string name, bool add_arrow = false, const std::function<void()>& func = nullptr, const std::string iconName = "", bool onButtonRelease = false, bool setCursorHere = false) 
	{ 
		mMenu.addEntry(name, add_arrow, func, iconName, setCursorHere, onButtonRelease); 
	}

	inline void addGroup(const std::string& label) 
	{ 
		mMenu.addGroup(label); 
	}

	inline void removeLastRowIfGroup() 
	{ 
		mMenu.removeLastRowIfGroup(); 
	}

	inline void updateSize()
	{
		mMenu.updateSize();
	}
	
	void addInputTextConfigRow(const std::string& title, const std::string& settingsID, bool password, bool storeInSettings = false, const std::function<void(Window*, std::string/*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor = nullptr);
  	void addInputTextRow(const std::string& title, const std::string& value, bool password, const std::function<void(Window*, std::string/*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor = nullptr, const std::function<void(std::string)>& onsave = nullptr);
	void addFileBrowser(const std::string& title, const std::string& settingsID, GuiFileBrowser::FileTypes type, bool storeInSettings = false);
	
	std::shared_ptr<SwitchComponent> addSwitch(const std::string& title, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged = nullptr) { return addSwitch(title, "", settingsID, storeInSettings, onChanged); }
	std::shared_ptr<SwitchComponent> addSwitch(const std::string& title, const std::string& description, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged);

	std::shared_ptr<OptionListComponent<std::string>> addOptionList(const std::string& title, const std::vector<std::pair<std::string, std::string>>& values, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged = nullptr) { return addOptionList(title, "", values, settingsID, storeInSettings, onChanged); }
	std::shared_ptr<OptionListComponent<std::string>> addOptionList(const std::string& title, const std::string& description, const std::vector<std::pair<std::string, std::string>>& values, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged);

	void addPart(EsSettingsPart part, const SettingsPartLinks& links = {});   // rows that are described in Rust

	void addSubMenu(const std::string& label, const std::function<void()>& func);

    inline void setSave(bool sav) { mDoSave = sav; };

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;
	HelpStyle getHelpStyle() override;

	MenuComponent& getMenu() { return mMenu; }

	inline void onFinalize(const std::function<void()>& func) { mOnFinalizeFunc = func; };

	bool getVariable(const std::string name) 
	{
		if (mVariableMap.find(name) == mVariableMap.cend())
			return false;

		return mVariableMap[name];
	}

	void setCloseButton(const std::string name) { mCloseButton = name; }
	void setVariable(const std::string name, bool value) { mVariableMap[name] = value; }

	void setTitle(const std::string title) { mMenu.setTitle(title); }
	void setSubTitle(const std::string text) { mMenu.setSubTitle(text); }
	void setTitleImage(std::shared_ptr<ImageComponent> titleImage, bool replaceTitle = false) { mMenu.setTitleImage(titleImage, replaceTitle); }

	bool checkNetwork();

	bool onMouseClick(int button, bool pressed, int x, int y) override;
	
	// Tabs
	void addTab(const std::string label, const std::string value = "", bool setCursorHere = false) { mMenu.addTab(label, value, setCursorHere); }
	void setOnTabIndexChanged(const std::function<void()>& callback);
	int getTabIndex();

	void clearSaveFuncs() { mSaveFuncs.clear(); }

protected:		
	virtual void OnTabChanged(int newIndex) { };

	MenuComponent mMenu;

  private:
	void addPartRow(const EsSettingsRow& row, const SettingsPartLinks& links);
	void addSwitchRow(const EsSettingsRow& row, const SettingsPartLinks& links);
	void addChoiceRow(const EsSettingsRow& row, const SettingsPartLinks& links);
	void addSliderRow(const EsSettingsRow& row, const SettingsPartLinks& links);
	void addTextRow(const EsSettingsRow& row);
	void addValueRow(const EsSettingsRow& row, const SettingsPartLinks& links, const std::shared_ptr<GuiComponent>& component, const std::function<bool()>& save);
	std::function<void()> onMoved(const EsSettingsRow& row, const SettingsPartLinks& links, const std::function<bool()>& save);
	void onValueChanged(EsRowAfter after, uint8_t marks);

	bool mDoSave = true;

	std::vector<std::function<void()>> mSaveFuncs;
	std::function<void()> mOnFinalizeFunc;

	std::map<std::string, bool> mVariableMap;

	std::string mCloseButton;
};

#endif // ES_APP_GUIS_GUI_SETTINGS_H
