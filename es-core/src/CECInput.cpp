#include "CECInput.h"

#include "es_rust_core_input.h"
#include "utils/RustText.h"

#ifdef HAVE_LIBCEC
#include "Log.h"
#include <SDL3/SDL_events.h>
#include <iostream> // bad bad cecloader
#include <libcec/cecloader.h>
#endif // HAVE_LIBCEC

// hack for cec support
extern int SDL_USER_CECBUTTONDOWN;
extern int SDL_USER_CECBUTTONUP;

// HDMI-CEC remote input events. With libcec the callbacks forward key
// presses to SDL; without it the class remains a no-op stub. The event
// codes are resolved through getKeyCodeString() so the log lines stay
// readable and the input mapping only sees the SDL side.
//
// Initialisation failures (no adapter, permission denied, port busy) are
// logged and leave the singleton in the stub state instead of aborting
// startup, because CEC is an optional convenience on TV-connected boxes.
// The first detected adapter is opened, matching the behaviour users get
// from the Batocera CEC service; additional adapters are only logged.
//
// CEC sends a key-down event followed by a key-up event carrying the hold
// duration. onKeyPress maps the second one to SDL_USER_CECBUTTONUP and the
// first to SDL_USER_CECBUTTONDOWN, so the regular input layer can treat the
// remote exactly like a gamepad with a repeat-capable button. Log messages
// are debug-only to keep the boot log quiet on systems without a TV. The
// helper tables below are also used by the CEC configuration GUI, so they
// intentionally return readable labels rather than numeric codes. Unknown
// values fall back to "Unknown" so a newer libcec cannot break the display.
// The same helpers are used by the CEC settings page when it lists devices.
CECInput* CECInput::sInstance = nullptr;

#ifdef HAVE_LIBCEC
static void onAlert(void* /*cbParam*/, const CEC::libcec_alert type, const CEC::libcec_parameter param)
{
	LOG(LogDebug) << "CECInput::onAlert type: " << CECInput::getAlertTypeString(type) << " parameter: " << (char*)(param.paramData);

} // onAlert

static void onCommand(void* /*cbParam*/, const CEC::cec_command* command)
{
	LOG(LogDebug) << "CECInput::onCommand opcode: " << CECInput::getOpCodeString(command->opcode);

} // onCommand

static void onKeyPress(void* /*cbParam*/, const CEC::cec_keypress* key)
{
	LOG(LogDebug) << "CECInput::onKeyPress keycode: " << CECInput::getKeyCodeString(key->keycode);

	SDL_Event event;
	event.type      = (key->duration > 0) ? SDL_USER_CECBUTTONUP : SDL_USER_CECBUTTONDOWN;
	event.user.code = key->keycode;
	SDL_PushEvent(&event);

} // onKeyPress

static void onLogMessage(void* /*cbParam*/, const CEC::cec_log_message* message)
{
	LOG(LogDebug) << "CECInput::onLogMessage message: " << message->message;

} // onLogMessage

#endif // HAVE_LIBCEC

void CECInput::init()
{
	if(!sInstance)
		sInstance = new CECInput();

} // init

void CECInput::deinit()
{
	if(sInstance)
	{
		delete sInstance;
		sInstance = nullptr;
	}

} // deinit

CECInput::CECInput()
{

#ifdef HAVE_LIBCEC

	// CEC::ICECCallbacks        callbacks;
	// CEC::libcec_configuration config;

	callbacks.Clear();
	config.Clear();

	callbacks.alert           = &onAlert;
	callbacks.commandReceived = &onCommand;
	callbacks.keyPress        = &onKeyPress;
	callbacks.logMessage      = &onLogMessage;

	sprintf(config.strDeviceName, "Batocera"); // batocera
	config.clientVersion   = CEC::LIBCEC_VERSION_CURRENT;
	config.bActivateSource = 0;
	config.callbacks       = &callbacks;
	config.deviceTypes.Add(CEC::CEC_DEVICE_TYPE_PLAYBACK_DEVICE);

	mlibCEC = LibCecInitialise(&config);

	if(!mlibCEC)
	{
		LOG(LogError) << "CECInput::LibCecInitialise failed";
		return;
	}

	CEC::cec_adapter_descriptor adapters[10];
	int                         numAdapters = mlibCEC->DetectAdapters(adapters, 10, nullptr, true);

	if(numAdapters <= 0)
	{
		LOG(LogError) << "CECInput::mAdapter->DetectAdapters failed";
		UnloadLibCec(mlibCEC);
		mlibCEC = nullptr;
		return;
	}

	for(int i = 0; i < numAdapters; ++i)
		LOG(LogDebug) << "CEC adapter: " << i << " path: " << adapters[i].strComPath << " name: " << adapters[i].strComName;

	if(!mlibCEC->Open(adapters[0].strComName))
	{
		LOG(LogError) << "CECInput::mAdapter->Open failed";
		UnloadLibCec(mlibCEC);
		mlibCEC = nullptr;
		return;
	}
#endif // HAVE_LIBCEC

} // CECInput

CECInput::~CECInput()
{

#ifdef HAVE_LIBCEC
	if(mlibCEC)
	{
		mlibCEC->Close();
		UnloadLibCec(mlibCEC);
		mlibCEC = nullptr;
	}

#endif // HAVE_LIBCEC

} // ~CECInput

std::string CECInput::getAlertTypeString(const unsigned int _type)
{
#ifdef HAVE_LIBCEC
	return Utils::RustText::text(es_core_cec_alert_string(_type));
#else
	return "Unknown";
#endif
}

std::string CECInput::getOpCodeString(const unsigned int _opCode)
{
#ifdef HAVE_LIBCEC
	return Utils::RustText::text(es_core_cec_opcode_string(_opCode));
#else
	return "Unknown";
#endif
}

std::string CECInput::getKeyCodeString(const unsigned int _keyCode)
{
#ifdef HAVE_LIBCEC
	return Utils::RustText::text(es_core_cec_key_code_string(_keyCode));
#else
	return "Unknown";
#endif
}
