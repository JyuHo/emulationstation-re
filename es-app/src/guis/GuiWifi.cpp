#include "guis/GuiWifi.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Settings.h"
#include "WifiSlots.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "es_rust_network_pages.h"
#include "es_rust_ui_finish.h"
#include "es_rust_ui_layout.h"
#include "utils/RustText.h"

namespace
{
	std::string networkLabel(EsRowLabel label)
	{
		const std::string words = Utils::RustText::text(label.text);
		return label.isTranslated ? _(words.c_str()) : words;
	}
}   // namespace

GuiWifi::GuiWifi(Window* window, const std::string& title, const std::string& ssid, const std::function<void(std::string)>& onSave)
    : MenuComponent(window, title), mTitle(title), mSsid(ssid), mOnSave(onSave)
{
	// the ones that the system knows already. Searching takes some seconds
	const auto ssids = ApiSystem::getInstance()->getWifiNetworks();
	if (ssids.empty())
		mWindow->postToUiThread([this]
		    { search(); },
		    this);
	else
		load(ssids);

	addButton(_("REFRESH"), "refresh", [this]
	    { search(); });
	addButton(_("INPUT MANUALLY"), "manual input", [this]
	    { type(); });
	addButton(_("BACK"), "back", [this]
	    { delete this; });

	const EsUiPlacement place = es_ui_menu_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), getSize().x(), getSize().y(),
	    Renderer::ScreenSettings::fullScreenMenus());
	setPosition(place.x, place.y);
}

GuiWifi::~GuiWifi()
{
	mWindow->unregisterPostedFunctions(this);
}

void GuiWifi::center()
{
	const EsUiPlacement place = es_ui_menu_placement(Renderer::getScreenWidth(), Renderer::getScreenHeight(), getSize().x(), getSize().y(), true);
	setPosition(place.x, place.y);
}

void GuiWifi::load(const std::vector<std::string>& ssids)
{
	const bool stayOnButtons = isCursorToButtons();

	clear();
	if (ssids.empty())
		addEntry(networkLabel(es_wifi_empty_label()), false, [this]
		    { search(); });

	const std::string connected = ssids.empty() ? "" : ApiSystem::getInstance()->getConnectedWifiSsid();
	for (const auto& ssid : ssids)
		addEntry(
		    WifiSlots::labelOf(ssid, connected), false, [this, ssid]
		    { save(ssid); },
		    "", stayOnButtons && &ssid == &ssids.back());

	updateSize();

	if (stayOnButtons)
		setCursorToButtons();
	else
		setCursorToList();

	if (Renderer::ScreenSettings::fullScreenMenus())
		center();
}

void GuiWifi::type()
{
	const auto onTyped = [this](const std::string& ssid)
	{ save(ssid); };

	const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
	if (editor == EsTextEditorKind::OnScreenKeyboard)
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, mTitle, mSsid, onTyped, false));
	else
		mWindow->pushGui(new GuiTextEditPopup(mWindow, mTitle, mSsid, onTyped, false));
}

void GuiWifi::save(const std::string& ssid)
{
	const std::string connected = ssid.empty() ? "" : ApiSystem::getInstance()->getConnectedWifiSsid();
	if (es_wifi_already_connected(Utils::RustText::view(ssid), Utils::RustText::view(connected)))
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ALREADY CONNECTED")));
		return;
	}

	mOnSave(ssid);
	delete this;
}

void GuiWifi::search()
{
	mWindow->pushGui(new GuiLoading<std::vector<std::string>>(
	    mWindow, _("SEARCHING WI-FI NETWORKS"), [](auto /*gui*/)
	    { return ApiSystem::getInstance()->getWifiNetworks(true); },
	    [this](const std::vector<std::string>& ssids)
	    { load(ssids); }));
}

bool GuiWifi::input(InputConfig* config, Input input)
{
	if (MenuComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiWifi::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = MenuComponent::getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	return prompts;
}
