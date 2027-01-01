#include "guis/GuiSettings.h"

#include "views/ViewController.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "utils/FileSystemUtil.h"
#include "es_rust_ui_layout.h"
#include "guis/GuiMsgBox.h"
#include "components/SwitchComponent.h"
#include "components/OptionListComponent.h"
#include "utils/RustText.h"

// Plain rows of a settings page: sub menus, file browsers, switches and option lists read their
// initial value from the settings or from SystemConf and register the save callback themselves.
// A row that opens another page: the label follows the reading direction and the arrow is flipped
// for right-to-left locales.
void GuiSettings::addSubMenu(const std::string& label, const std::function<void()>& func)
{
	ComponentListRow row;
	row.makeAcceptInputHandler(func);

	const auto& theme = ThemeData::getMenuTheme();

	auto entryMenu = std::make_shared<TextComponent>(mWindow, label, theme->Text.font, theme->Text.color);
	if (EsLocale::isRTL())
		entryMenu->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	row.addElement(entryMenu, true);

	auto arrow = makeArrow(mWindow);

	if (EsLocale::isRTL())
		arrow->setFlipX(true);

	row.addElement(arrow, false);

	mMenu.addRow(row);
};

// A row that opens the file browser on the current value, starting from its parent directory, and
// stores the selection in the settings or in SystemConf as the row was built.
void GuiSettings::addFileBrowser(const std::string& title, const std::string& settingsID, GuiFileBrowser::FileTypes type, bool storeInSettings)
{
	Window* window = mWindow;

	std::string value = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

	const auto& theme = ThemeData::getMenuTheme();

	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(window, Utils::String::toUpper(title), theme->Text.font, theme->Text.color);
	lbl->setSize(theme->Text.font->sizeText(Utils::String::toUpper(title) + "  ").x(), 0);
	row.addElement(lbl, false);   // label

	std::shared_ptr<TextComponent> ed = std::make_shared<TextComponent>(window, "", theme->Text.font, theme->Text.color, ALIGN_RIGHT);
	row.addElement(ed, true);

	auto spacer = std::make_shared<GuiComponent>(window);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(window);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	auto updateVal = [this, ed, settingsID, storeInSettings](const std::string& newVal)
	{
		ed->setValue(newVal);
		mMenu.updateSize();

		if (storeInSettings)
			Settings::getInstance()->setString(settingsID, newVal);
		else
			SystemConf::getInstance()->set(settingsID, newVal);
	};

	row.makeAcceptInputHandler([window, title, type, ed, updateVal]
	    {
		auto parent = Utils::FileSystem::getParent(ed->getValue());
		window->pushGui(new GuiFileBrowser(window, parent, ed->getValue(), type, updateVal, title)); });

	ed->setValue(value);

	addRow(row);
}

// Switch and option list rows share the same contract: the save callback writes the widget value
// back to the settings or to SystemConf and only then runs the optional onChanged action.
std::shared_ptr<SwitchComponent> GuiSettings::addSwitch(const std::string& title, const std::string& description, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged)
{

	bool value = storeInSettings ? Settings::getInstance()->getBool(settingsID) : SystemConf::getInstance()->getBool(settingsID);

	auto comp = std::make_shared<SwitchComponent>(mWindow);
	comp->setState(value);

	if (!description.empty())
		addWithDescription(title, description, comp);
	else
		addWithLabel(title, comp);

	addSaveFunc([comp, storeInSettings, settingsID, onChanged]
	    {
		bool changed = storeInSettings ? Settings::getInstance()->setBool(settingsID, comp->getState()) : SystemConf::getInstance()->setBool(settingsID, comp->getState());
		if (changed && onChanged != nullptr)
			onChanged(); });

	return comp;
}

std::shared_ptr<OptionListComponent<std::string>> GuiSettings::addOptionList(const std::string& title, const std::string& description, const std::vector<std::pair<std::string, std::string>>& values, const std::string& settingsID, bool storeInSettings, const std::function<void()>& onChanged)
{

	std::string value = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

	auto comp = std::make_shared<OptionListComponent<std::string>>(mWindow, title, false);
	comp->addRange(values, value);

	if (!description.empty())
		addWithDescription(title, description, comp);
	else
		addWithLabel(title, comp);

	addSaveFunc([comp, storeInSettings, settingsID, onChanged]
	    {
		bool changed = storeInSettings ? Settings::getInstance()->setString(settingsID, comp->getSelected()) : SystemConf::getInstance()->set(settingsID, comp->getSelected());
		if (changed && onChanged != nullptr)
			onChanged(); });

	return comp;
}

bool GuiSettings::checkNetwork()
{
	if (!es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
		return false;
	}

	return true;
}
