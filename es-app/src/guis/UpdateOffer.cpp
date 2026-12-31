#include "guis/UpdateOffer.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "updates/SelfUpdater.h"
#include "updates/UpdateChannel.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include "es_rust.h"
#include "es_rust_ui_final_guards.h"

namespace
{
	// Why ES cannot install the release by itself, empty if it can
	std::string whyNot(const selfupdate::Release& release, const std::string& platform)
	{
		const EsUpdateBlock block = es_update_block(Utils::RustText::view(platform), release.packages.count(platform) != 0, +[](EsText text)
		    { return SelfUpdater::canInstall(Utils::RustText::text(text)); });
		switch (block)
		{
		case EsUpdateBlock::NotPackaged:
			return _("EMULATIONSTATION WAS NOT INSTALLED FROM ITS PACKAGE: UPDATE IT THE WAY YOU INSTALLED IT.");
		case EsUpdateBlock::NoPackage:
			return _("THIS RELEASE HAS NO PACKAGE FOR THIS SYSTEM.");
		case EsUpdateBlock::NeedPkexec:
			return _("PKEXEC (POLKIT) IS NEEDED TO INSTALL UPDATES.");
		case EsUpdateBlock::None:
			return "";
		}
		return "";
	}

	std::string withVersions(const std::string& text, const std::string& offered, const std::string& current)
	{
		return Utils::String::format(text.c_str(), offered.c_str(), current.c_str()) + "\n\n";
	}
}   // namespace

bool UpdateOffer::isBackPossible()
{
	return es_update_can_go_back(selfupdate::channel() == "stable", Utils::RustText::view(ApiSystem::getInstance()->getVersion()));
}

void UpdateOffer::show(Window* window, const selfupdate::Release& release, const std::string& platform, const std::function<void()>& install)
{
	const auto current = ApiSystem::getInstance()->getVersion();
	const auto offer = es_update_offer(Utils::RustText::view(release.version), Utils::RustText::view(current), selfupdate::channel() == "stable");
	if (offer == EsUpdateOffer::UpToDate)
	{
		window->pushGui(new GuiMsgBox(window, Utils::String::format(_("EMULATIONSTATION IS UP TO DATE (VERSION %s)").c_str(), current.c_str())));
		return;
	}

	const bool isBack = offer == EsUpdateOffer::Back;
	const auto available = withVersions(isBack ? _("VERSION %s IS THE LATEST STABLE VERSION (YOU HAVE %s)") : _("VERSION %s IS AVAILABLE (YOU HAVE %s)"), release.version, current);
	const auto why = whyNot(release, platform);
	if (!why.empty())
	{
		window->pushGui(new GuiMsgBox(window, available + why + "\n" + release.url));
		return;
	}

	const auto question = isBack ? _("GO BACK TO THIS VERSION?") : _("INSTALL IT NOW?");
	window->pushGui(new GuiMsgBox(window, available + question, _("INSTALL"), install, _("CANCEL"), nullptr));
}
