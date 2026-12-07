#include "guis/GuiThemeInstaller.h"

#include "ApiSystem.h"
#include "ContentInstaller.h"
#include "LocaleES.h"
#include "Settings.h"
#include "ThemeData.h"
#include "Window.h"
#include "guis/GuiSettings.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#include <cstdio>

// Actions of the themes page: a completed install refreshes the row states, and the popup of a
// theme queues its install or uninstall depending on what is already on disk.
void GuiThemeInstaller::OnContentInstalled(int contentType, std::string contentName, bool success)
{
	if (contentType == ContentInstaller::CONTENT_THEME_INSTALL || contentType == ContentInstaller::CONTENT_THEME_UNINSTALL)
	{
		mReloadList = 2;

		for (const auto& theme : mThemes)
		{
			if (theme.name == contentName)
			{
				auto curr = Utils::String::toLower(Settings::getInstance()->getString("ThemeSet"));
				if (Utils::String::toLower(curr) == Utils::String::toLower(Utils::FileSystem::getFileName(theme.url)))
				{
					auto window = mWindow;

					window->postToUiThread([window]
					    {						
						auto win = window;
						auto viewController = ViewController::get();

						GuiComponent *gui;
						while ((gui = win->peekGui()) != nullptr)
						{
							win->removeGui(gui);

							if (gui != viewController)
								delete gui;
						}

						viewController->reloadAllGames(win); });
				}

				break;
			}
		}
	}
}

void GuiThemeInstaller::processTheme(BatoceraTheme theme, bool isCurrentTheme)   // NOLINT(performance-unnecessary-value-param)
{
	if (theme.name.empty())
		return;

	GuiSettings* msgBox = new GuiSettings(mWindow, theme.name);
	msgBox->setSubTitle(theme.url);
	msgBox->setTag("popup");

	if (theme.isInstalled)
	{
		msgBox->addEntry(_U("\uF019 ") + _("UPDATE"), false, [this, msgBox, theme]
		    {
			char trstring[1024];
			snprintf(trstring, 1024, _("'%s' ADDED TO DOWNLOAD QUEUE").c_str(), theme.name.c_str());
			mWindow->displayNotificationMessage(_U("\uF019 ") + std::string(trstring));

			ContentInstaller::Enqueue(mWindow, ContentInstaller::CONTENT_THEME_INSTALL, theme.name);
			
			mReloadList = 2;			
			msgBox->close(); });

		if (!isCurrentTheme)
		{
			msgBox->addEntry(_U("\uF014 ") + _("REMOVE"), false, [this, msgBox, theme]
			    {
				auto updateStatus = ApiSystem::getInstance()->uninstallBatoceraTheme(theme.name);

				if (updateStatus.second == 0)
					mWindow->displayNotificationMessage(_U("\uF019 ") + theme.name + " : " + _("THEME UNINSTALLED SUCCESSFULLY"));
				else
				{
					std::string error = _("AN ERROR OCCURRED") + std::string(": ") + updateStatus.first;
					mWindow->displayNotificationMessage(_U("\uF019 ") + error);
				}

				mReloadList = 2;
				msgBox->close(); });
		}
	}
	else
	{
		msgBox->addEntry(_U("\uF019 ") + _("INSTALL"), false, [this, msgBox, theme]
		    {
			char trstring[1024];
			snprintf(trstring, 1024, _("'%s' ADDED TO DOWNLOAD QUEUE").c_str(), theme.name.c_str());
			mWindow->displayNotificationMessage(_U("\uF019 ") + std::string(trstring));

			ContentInstaller::Enqueue(mWindow, ContentInstaller::CONTENT_THEME_INSTALL, theme.name);

			mReloadList = 2;
			msgBox->close(); });
	}

	mWindow->pushGui(msgBox);
}
