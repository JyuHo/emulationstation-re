// Storage/power request handling.
//
// Storage events arrive from the platform layer as plain text lines; this
// helper parses the request and forwards it to the matching subsystem without
// blocking the UI thread. Unrecognized lines are ignored so newer platform
// integrations can add request types without breaking older builds.
#include "Window.h"

#include "components/HelpComponent.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include <algorithm>
#include <iomanip>
#include "guis/GuiInfoPopup.h"
#include "SystemConf.h"
#include "LocaleES.h"
#include "AudioManager.h"
#include <SDL3/SDL_events.h>
#include "ThemeData.h"
#include <mutex>
#include "components/AsyncNotificationComponent.h"
#include "components/ControllerActivityComponent.h"
#include "components/BatteryIndicatorComponent.h"
#include "guis/GuiMsgBox.h"
#include "components/VolumeInfoComponent.h"
#include "Splash.h"
#include "PowerSaver.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include <ctime>
#include <SDL3/SDL_timer.h>
#include "Paths.h"
#include <thread>
#include "../es-app/src/ApiSystem.h"
#include "utils/StringUtil.h"

void Window::processStorageRequest(const std::string& line)
{
	static std::vector<std::string> storageQueue;
	static bool isProcessing = false;
	static bool needReload = false;

	// Helper function to process the next item in the queue
	auto processNext = [this]()
	{
		if (storageQueue.empty())
		{
			isProcessing = false;
			if (needReload && mReloadGamelistsCallback)
			{
				mReloadGamelistsCallback();
				this->displayNotificationMessage(_("Reloaded the games list..."));
				needReload = false;
			}
			return;
		}

		// Trigger the logic for the next item
		this->processStorageRequest("");
	};

	// Add new incoming API request to the queue
	if (!line.empty())
	{
		LOG(LogInfo) << "Storage Request Received via API: " << line;
		storageQueue.push_back(line);
		if (isProcessing)
			return;
	}

	if (storageQueue.empty())
		return;

	// Start processing the front of the queue
	isProcessing = true;
	std::string currentTask = storageQueue.front();
	storageQueue.erase(storageQueue.begin());

	std::vector<std::string> parts = Utils::String::split(currentTask, ':');
	if (parts.empty())
	{
		processNext();
		return;
	}

	const std::string& type = parts[0];

	if (type == "REQUEST_MERGE" && parts.size() >= 5)
	{
		const std::string& deviceName = parts[1];
		const std::string& deviceModel = parts[2];
		const std::string& deviceSize = parts[3];
		const std::string& mountPoint = parts[4];
		std::string uniqueId = (parts.size() > 5 && !parts[5].empty()) ? parts[5] : "";

		std::string message = _("GAME DRIVE DETECTED") + "\n\n" +
		    _("DEVICE") + ": " + deviceName + "\n" +
		    _("MODEL") + ": " + deviceModel + "\n" +
		    _("SIZE") + ": " + deviceSize + "\n" +
		    _("MOUNT") + ": " + mountPoint + "\n\n" +
		    _("Merge games from this drive partition now?") + "\n" +
		    _("(This will also apply on future boots)");

		auto mergeLambda = [this, mountPoint, processNext]
		{
			this->displayNotificationMessage(_("Merge requested... Please wait."));
			needReload = true;

			std::thread([this, mountPoint, processNext]()
			    {
					bool success = ApiSystem::getInstance()->mergeDrive(mountPoint);
					this->postToUiThread([this, success, processNext]() {
						if (!success) {
							this->pushGui(new GuiMsgBox(this, _("MERGE FAILED") + "\n" + _("Please check the logs."), _("OK"), [processNext] { processNext(); }));
						} else {
							processNext(); 
						}
					}); })
			    .detach();
		};

		if (!uniqueId.empty())
		{
			auto* msg = new GuiMsgBox(this, message, _("NO, IGNORE THIS TIME"), [processNext]
			    { processNext(); }, _("NO, IGNORE FOREVER"), [this, uniqueId, processNext]
			    {
					this->displayNotificationMessage(_("Adding drive to ignore list..."));
					std::thread([uniqueId, processNext, this]() {
						ApiSystem::getInstance()->ignoreDevicePermanently(uniqueId);
						this->postToUiThread([processNext] { processNext(); });
					}).detach(); }, _("YES, MERGE DRIVE"), mergeLambda);
			pushGui(msg);
		}
		else
		{
			auto* msg = new GuiMsgBox(this, message,
			    _("YES"), mergeLambda,
			    _("NO"), [processNext]
			    { processNext(); });
			pushGui(msg);
		}
	}
	else if (type == "REQUEST_FORMAT" && parts.size() >= 2)
	{
		const std::string& deviceName = parts[1];
		const std::string& deviceModel = (parts.size() > 2 && !parts[2].empty()) ? parts[2] : _("N/A");
		const std::string& deviceSize = (parts.size() > 3 && !parts[3].empty()) ? parts[3] : _("N/A");
		std::string uniqueId = (parts.size() > 4 && !parts[4].empty()) ? parts[4] : "";

		std::string message = _("NEW DRIVE DETECTED") + "\n\n" +
		    _("DEVICE") + ": " + deviceName + "\n" +
		    _("MODEL") + ": " + deviceModel + "\n" +
		    _("SIZE") + ": " + deviceSize + "\n\n" +
		    _("Format and prepare this drive for game storage?") + "\n" +
		    _("(ALL EXISTING DATA WILL BE ERASED)");

		auto formatLambda = [this, deviceName, processNext]
		{
			this->displayNotificationMessage(_("Starting format process..."));
			needReload = true;

			std::thread([this, deviceName, processNext]()
			    {
				std::string fsType = SystemConf::getInstance()->get("system.external_disk_format");
				if (fsType.empty()) fsType = "btrfs";
				bool success = ApiSystem::getInstance()->prepareDrive(deviceName, fsType);
				this->postToUiThread([this, success, processNext]() {
					if (!success) {
						this->pushGui(new GuiMsgBox(this, _("FORMAT FAILED") + "\n" + _("Please check the logs."), _("OK"), [processNext] { processNext(); }));
					} else {
						processNext();
					}
				}); })
			    .detach();
		};

		auto confirmLambda = [this, formatLambda, processNext]
		{
			this->pushGui(new GuiMsgBox(this, _("ARE YOU SURE?"), _("NO"), [processNext]
			    { processNext(); }, _("YES"), formatLambda));
		};

		if (!uniqueId.empty())
		{
			auto* msg = new GuiMsgBox(this, message, _("NO, IGNORE THIS TIME"), [processNext]
			    { processNext(); }, _("NO, IGNORE FOREVER"), [this, uniqueId, processNext]
			    {
					this->displayNotificationMessage(_("Adding drive to ignore list..."));
					std::thread([uniqueId, processNext, this]() {
						ApiSystem::getInstance()->ignoreDevicePermanently(uniqueId);
						this->postToUiThread([processNext] { processNext(); });
					}).detach(); }, _("YES, FORMAT & MERGE"), confirmLambda);
			pushGui(msg);
		}
		else
		{
			auto* msg = new GuiMsgBox(this, message, _("NO, IGNORE"), [processNext]
			    { processNext(); }, _("YES, FORMAT & MERGE"), confirmLambda);
			pushGui(msg);
		}
	}
	else
	{
		// Cleanup
		processNext();
	}
}
