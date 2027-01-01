#include "guis/InstallerChoices.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_ui_texts.h"
#include "guis/GuiSettings.h"
#include "guis/UiTextsHost.h"
#include "utils/RustText.h"

#include <vector>

static std::string nameOf(EsInstallChoice choice)
{
	switch (choice)
	{
	case EsInstallChoice::Install:
		return _U("\uF019 ") + _("INSTALL");
	case EsInstallChoice::Update:
		return _U("\uF019 ") + _("UPDATE");
	default:
		return _U("\uF014 ") + _("REMOVE");
	}
}

void showInstallerChoices(Window* window, const std::string& title, const std::string& subtitle, EsInstallState state, bool isUsed, const std::function<void(EsInstallChoice)>& onChoice)
{
	std::vector<EsInstallChoice> choices;
	es_installer_choices(state, isUsed, &choices, [](void* choices, EsInstallChoice choice)
	    { static_cast<std::vector<EsInstallChoice>*>(choices)->push_back(choice); });

	auto page = new GuiSettings(window, title);
	page->setSubTitle(subtitle);
	page->setTag("popup");
	for (const auto choice : choices)
		page->addEntry(nameOf(choice), false, [page, choice, onChoice]
		    {
			// this function goes away with the page
			const auto act = onChoice;
			const auto chosen = choice;
			page->close();
			act(chosen); });

	window->pushGui(page);
}

void enqueueInstall(Window* window, ContentInstaller::ContentType type, const std::string& id, const std::string& name)
{
	std::string text;
	es_installer_queue_message(Utils::RustText::view(name), &UiTexts::host(), &text, Utils::RustText::append);
	window->displayNotificationMessage(_U("\uF019 ") + text);

	ContentInstaller::Enqueue(window, type, id);
}
