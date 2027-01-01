// Storage/power request handling.
//
// Storage events arrive from the platform layer as plain text lines; this
// helper parses the request and forwards it to the matching subsystem without
// blocking the UI thread. Unrecognized lines are ignored so newer platform
// integrations can add request types without breaking older builds.
//
// Parsing, messages, button decisions, the queue and the reload decision are in Rust:
// rust/es-utils/src/window_storage.rs. Here stay the threads, the message boxes,
// ApiSystem, the notifications and the UI actions.
#include "Window.h"
#include "WindowStorageSupport.h"

#include "Log.h"
#include "SystemConf.h"
#include "../es-app/src/ApiSystem.h"
#include "es_rust_window_storage.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"

#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace
{
	using storage_support::ReplyTexts;
	class StoragePresenter : public std::enable_shared_from_this<StoragePresenter>
	{
	  public:
		struct Reply
		{
			EsStorageReply action = {};
			ReplyTexts texts;
		};

		using PostFromThread = std::function<void(const std::function<void()>&)>;
		using ReloadGamelists = std::function<bool()>;

		StoragePresenter(Window* window, EsWindowStorage* state, PostFromThread postFromThread, ReloadGamelists reloadGamelists)
		    : mWindow(window), mState(state), mPostFromThread(std::move(postFromThread)), mReloadGamelists(std::move(reloadGamelists))
		{
		}

		void process(const std::string& line)
		{
			Reply reply;
			const EsStorageTexts texts = { nullptr, storage_support::sayText };
			reply.action = es_window_storage_process(mState, Utils::RustText::view(line), &texts, &reply.texts, storage_support::collectText);
			handle(std::move(reply));
		}

	  private:
		Reply choose(size_t button)
		{
			Reply reply;
			const EsStorageTexts texts = { nullptr, storage_support::sayText };
			reply.action = es_window_storage_choose(mState, button, &texts, &reply.texts, storage_support::collectText);
			return reply;
		}

		Reply mergeDone(bool success)
		{
			Reply reply;
			const EsStorageTexts texts = { nullptr, storage_support::sayText };
			reply.action = es_window_storage_merge_done(mState, success, &texts, &reply.texts, storage_support::collectText);
			return reply;
		}

		Reply formatDone(bool success)
		{
			Reply reply;
			const EsStorageTexts texts = { nullptr, storage_support::sayText };
			reply.action = es_window_storage_format_done(mState, success, &texts, &reply.texts, storage_support::collectText);
			return reply;
		}

		Reply ignoreDone()
		{
			Reply reply;
			const EsStorageTexts texts = { nullptr, storage_support::sayText };
			reply.action = es_window_storage_ignore_done(mState, &texts, &reply.texts, storage_support::collectText);
			return reply;
		}

		void handle(Reply reply)
		{
			switch (reply.action.step)
			{
			case EsStorageStep::None:
				return;
			case EsStorageStep::Prompt:
				showPrompt(reply.action, reply.texts);
				return;
			case EsStorageStep::Start:
				mWindow->displayNotificationMessage(reply.texts.notification);
				startOperation(reply.action.operation, reply.texts);
				return;
			case EsStorageStep::Reload:
				if (!mReloadGamelists || !mReloadGamelists())
					return;
				mWindow->displayNotificationMessage(reply.texts.notification);
				return;
			}
		}

		void showPrompt(const EsStorageReply& action, const ReplyTexts& texts)
		{
			auto self = shared_from_this();
			auto press = [self](size_t button) -> std::function<void()>
			{
				return [self, button]()
				{ self->handle(self->choose(button)); };
			};

			if (action.buttonCount <= 1)
				mWindow->pushGui(new GuiMsgBox(mWindow, texts.message, texts.buttons[0], press(0)));
			else if (action.buttonCount == 2)
				mWindow->pushGui(new GuiMsgBox(mWindow, texts.message,
				    texts.buttons[0], press(0),
				    texts.buttons[1], press(1)));
			else
				mWindow->pushGui(new GuiMsgBox(mWindow, texts.message,
				    texts.buttons[0], press(0),
				    texts.buttons[1], press(1),
				    texts.buttons[2], press(2)));
		}

		void startOperation(EsStorageOperation operation, const ReplyTexts& texts)
		{
			auto self = shared_from_this();
			auto postFromThread = mPostFromThread;

			switch (operation)
			{
			case EsStorageOperation::Merge:
			{
				const std::string mountPoint = texts.mountPoint;
				std::thread([self, mountPoint, postFromThread]()
				    {
					bool success = ApiSystem::getInstance()->mergeDrive(mountPoint);
					postFromThread([self, success]() {
						self->handle(self->mergeDone(success));
					}); })
				    .detach();
				break;
			}
			case EsStorageOperation::Format:
			{
				const std::string deviceName = texts.deviceName;
				std::thread([self, deviceName, postFromThread]()
				    {
					std::string fsType = SystemConf::getInstance()->get("system.external_disk_format");
					if (fsType.empty())
						fsType = "btrfs";
					bool success = ApiSystem::getInstance()->prepareDrive(deviceName, fsType);
					postFromThread([self, success]() {
						self->handle(self->formatDone(success));
					}); })
				    .detach();
				break;
			}
			case EsStorageOperation::Ignore:
			{
				const std::string uniqueId = texts.uniqueId;
				std::thread([self, uniqueId, postFromThread]()
				    {
					ApiSystem::getInstance()->ignoreDevicePermanently(uniqueId);
					postFromThread([self]() {
						self->handle(self->ignoreDone());
					}); })
				    .detach();
				break;
			}
			}
		}

		Window* mWindow;
		EsWindowStorage* mState;
		PostFromThread mPostFromThread;
		ReloadGamelists mReloadGamelists;
	};
}   // namespace

void Window::processStorageRequest(const std::string& line)
{
	if (mStorageState == nullptr)
	{
		mStorageState = es_window_storage_new();
		es_window_storage_set_reload_callback(mStorageState, static_cast<bool>(mReloadGamelistsCallback));
	}

	if (!line.empty())
		LOG(LogInfo) << "Storage Request Received via API: " << line;

	auto postFromThread = [this, state = mStorageDispatch](const std::function<void()>& function)
	{
		const std::scoped_lock lock(state->mutex);
		if (state->alive)
			this->postToUiThread(function, this);
	};

	auto reloadGamelists = [this]() -> bool
	{
		if (!mReloadGamelistsCallback)
			return false;
		mReloadGamelistsCallback();
		return true;
	};

	auto presenter = std::make_shared<StoragePresenter>(this, mStorageState, postFromThread, reloadGamelists);
	presenter->process(line);
}
