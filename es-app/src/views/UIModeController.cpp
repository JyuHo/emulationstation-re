#include "UIModeController.h"

#include "InputConfig.h"
#include "Log.h"
#include "ViewController.h"
#include "es_rust_ui_mode.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void give(const std::string& value, void* out, EsAppend append) noexcept
	{
		if (!value.empty())
		{
			const EsText piece = view(value);
			append(out, piece.data, piece.length);
		}
	}

	void passKey(void*, void* out, EsAppend append) noexcept
	{
		give(Settings::getInstance()->getString("UIMode_passkey"), out, append);
	}

	void uiMode(void*, void* out, EsAppend append) noexcept
	{
		give(Settings::getInstance()->getString("UIMode"), out, append);
	}

	bool debug(void*) noexcept
	{
		return Settings::getInstance()->getBool("Debug");
	}

	bool forceKiosk(void*) noexcept
	{
		return Settings::getInstance()->getBool("ForceKiosk");
	}

	bool forceKid(void*) noexcept
	{
		return Settings::getInstance()->getBool("ForceKid");
	}

	bool loadEmptySystems(void*) noexcept
	{
		return Settings::LoadEmptySystems();
	}

	void setUIMode(void*, EsText mode) noexcept
	{
		Settings::getInstance()->setString("UIMode", text(mode));
	}

	void saveFile(void*) noexcept
	{
		Settings::getInstance()->saveFile();
	}

	void reloadAndGoToStart(void*) noexcept
	{
		ViewController::get()->ReloadAndGoToStart();
	}

	void logDebug(void*, EsText message) noexcept
	{
		LOG(LogDebug) << text(message);
	}

	const EsUIModeHost HOST = { nullptr,
		passKey,
		uiMode,
		debug,
		forceKiosk,
		forceKid,
		loadEmptySystems,
		setUIMode,
		saveFile,
		reloadAndGoToStart,
		logDebug };

	Input toInput(const EsUIModeInput& input)
	{
		return Input(input.device, static_cast<InputType>(input.kind), input.id, input.value, input.configured);
	}

	EsUIModeInput fromInput(const Input& input)
	{
		return { input.device, static_cast<int32_t>(input.type), input.id, input.value, input.configured };
	}

	bool isMappedLike(void* context, EsText name, const EsUIModeInput* input) noexcept
	{
		return static_cast<InputConfig*>(context)->isMappedLike(text(name), toInput(*input));
	}

	void mappedTo(void* context, const EsUIModeInput* input, void* out, EsAppend add) noexcept
	{
		for (const std::string& name : static_cast<InputConfig*>(context)->getMappedTo(toInput(*input)))
		{
			const EsText piece = view(name);
			add(out, piece.data, piece.length);
		}
	}

	void deviceName(void* context, void* out, EsAppend append) noexcept
	{
		give(static_cast<InputConfig*>(context)->getDeviceName(), out, append);
	}

	void inputText(void* context, const EsUIModeInput* input, void* out, EsAppend append) noexcept
	{
		Input value = toInput(*input);
		give(value.string(), out, append);
	}
}   // namespace

UIModeController* UIModeController::sInstance = nullptr;

UIModeController* UIModeController::getInstance()
{
	if (sInstance == nullptr)
		sInstance = new UIModeController();

	return sInstance;
}

UIModeController::UIModeController()
    : mState(es_ui_mode_controller_new(&HOST))
{
	Settings::settingChanged += this;
}

UIModeController::~UIModeController()
{
	es_ui_mode_controller_free(mState);
}

void UIModeController::onSettingChanged(const std::string& name)
{
	es_ui_mode_controller_on_setting_changed(mState, &HOST, view(name));
}

void UIModeController::monitorUIMode()
{
	es_ui_mode_controller_monitor(mState, &HOST);
}

bool UIModeController::listen(InputConfig* config, Input input)
{
	const EsUIModeInputHost inputHost = { config, isMappedLike, mappedTo, deviceName, inputText };
	return es_ui_mode_controller_listen(mState, &HOST, &inputHost, fromInput(input));
}

bool UIModeController::LoadEmptySystems()
{
	return es_ui_mode_controller_load_empty_systems(getInstance()->mState, &HOST);
}

bool UIModeController::isUIModeFull()
{
	return es_ui_mode_controller_is_full(mState, &HOST);
}

bool UIModeController::isUIModeKid()
{
	return es_ui_mode_controller_is_kid(mState, &HOST);
}

bool UIModeController::isUIModeKiosk()
{
	return es_ui_mode_controller_is_kiosk(mState, &HOST);
}

std::string UIModeController::getFormattedPassKeyStr()
{
	std::string out;
	es_ui_mode_controller_formatted_pass_key(mState, &out, Utils::RustText::append);
	return out;
}

std::vector<std::string> UIModeController::getUIModes()
{
	std::vector<std::string> modes;
	es_ui_mode_controller_modes(mState, &modes, Utils::RustText::addItem);
	return modes;
}
