#include "guis/GuiDetectDevice.h"

#include "components/TextComponent.h"
#include "es_rust_detect_device.h"
#include "guis/GuiInputConfig.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "InputManager.h"
#include "PowerSaver.h"
#include "Window.h"
#include "LocaleES.h"

#include <cstdint>
#include <cstdio>

// First-run input wizard: prompts the user to hold a button on a controller,
// then hands that device to GuiInputConfig. On later runs a configured device
// can skip the wizard when it is already known to InputManager.
// What it says, detects and times lives in Rust: rust/es-utils/src/detect_device.rs

namespace
{
	void sayText(void*, EsDetectText text, int32_t count, void* out, EsAppend append) noexcept
	{
		std::string words;
		switch (text)
		{
		case EsDetectText::Welcome:
			words = _("WELCOME");
			break;
		case EsDetectText::ConfigureInput:
			words = _("CONFIGURE INPUT");
			break;
		case EsDetectText::NoGamepads:
			words = _("NO GAMEPADS DETECTED");
			break;
		case EsDetectText::GamepadCount:
		{
			char strbuf[256];
			snprintf(strbuf, sizeof(strbuf), ngettext("%i GAMEPAD DETECTED", "%i GAMEPADS DETECTED", count), count);
			words = strbuf;
			break;
		}
		case EsDetectText::HoldButton:
			words = _("HOLD A BUTTON ON YOUR DEVICE TO CONFIGURE IT.");
			break;
		case EsDetectText::PressEscape:
			words = _("PRESS ESC TO CANCEL.");
			break;
		case EsDetectText::PressEscapeOrHotkey:
			words = _("PRESS ESC OR A HOTKEY TO CANCEL.");
			break;
		}
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	std::string text(const EsDetectDevice* state, EsDetectPart part, int32_t numGamepads = 0)
	{
		const EsDetectTexts texts = { nullptr, sayText };
		std::string words;
		es_detect_device_text(state, part, numGamepads, &texts, &words, Utils::RustText::append);
		return words;
	}
}   // namespace

GuiDetectDevice::GuiDetectDevice(Window* window, bool firstRun, const std::function<void()>& doneCallback)
    : GuiComponent(window), mState(es_detect_device_new(firstRun)),
      mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 5))
{
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mDoneCallback = doneCallback;
	PowerSaver::pause();   // until it closes

	addChild(&mBackground);
	addChild(&mGrid);

	// title
	mTitle = std::make_shared<TextComponent>(mWindow, text(mState, EsDetectPart::Title), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mGrid.setEntry(mTitle, Vector2i(0, 0), false, true, Vector2i(1, 1), GridFlags::BORDER_BOTTOM);

	// device info
	const int numDevices = InputManager::getInstance()->getNumJoysticks();
	mDeviceInfo = std::make_shared<TextComponent>(mWindow, text(mState, EsDetectPart::DeviceInfo, numDevices), theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	mGrid.setEntry(mDeviceInfo, Vector2i(0, 1), false, true);

	// message
	mMsg1 = std::make_shared<TextComponent>(mWindow, text(mState, EsDetectPart::HoldMessage), theme->TextSmall.font, theme->Text.color, ALIGN_CENTER);
	mGrid.setEntry(mMsg1, Vector2i(0, 2), false, true);

	mMsg2 = std::make_shared<TextComponent>(mWindow, text(mState, EsDetectPart::CancelMessage), theme->TextSmall.font, theme->Text.color, ALIGN_CENTER);
	mGrid.setEntry(mMsg2, Vector2i(0, 3), false, true);

	// currently held device
	mDeviceHeld = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.selectedColor, ALIGN_CENTER);
	mGrid.setEntry(mDeviceHeld, Vector2i(0, 4), false, true);

	const EsDetectDialogSize dialog = es_detect_device_dialog_size(Renderer::ScreenSettings::fullScreenMenus(), Renderer::getScreenWidth(), Renderer::getScreenHeight());
	setSize(dialog.width, dialog.height);

	setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
}

void GuiDetectDevice::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	// grid
	mGrid.setSize(mSize);
	const EsDetectDialogRows rows = es_detect_device_dialog_rows(mTitle->getFont()->getHeight(), mMsg1->getFont()->getHeight(), mMsg2->getFont()->getHeight());
	mGrid.setRowHeight(0, rows.title);
	mGrid.setRowHeight(2, rows.message1);
	mGrid.setRowHeight(3, rows.message2);
}

GuiDetectDevice::~GuiDetectDevice()
{
	es_detect_device_free(mState);
	PowerSaver::resume();
}

bool GuiDetectDevice::input(InputConfig* config, Input input)
{
	bool isHotkey = false;
	if (input.device != DEVICE_KEYBOARD && input.device != DEVICE_MOUSE)
		isHotkey = config->isMappedTo("hotkey", input);

	const EsDetectInput rustInput = { input.device, static_cast<int32_t>(input.type), input.id, input.value, isHotkey };
	const uint64_t device = reinterpret_cast<uint64_t>(reinterpret_cast<uintptr_t>(config));
	std::string heldText;
	const EsDetectInputResult result = es_detect_device_input(mState, device, Utils::RustText::view(config->getDeviceName()), rustInput, &heldText, Utils::RustText::append);

	if (result.canceled)
	{
		delete this;
		return true;
	}

	if (result.textChanged)
		mDeviceHeld->setText(heldText);

	return result.handled;
}

void GuiDetectDevice::update(int deltaTime)
{
	if (!es_detect_device_is_holding(mState))
		return;

	const bool configExists = Utils::FileSystem::exists(InputManager::getConfigPath());
	const int configuredDevices = InputManager::getInstance()->getNumConfiguredDevices();
	const EsDetectUpdate update = es_detect_device_update(mState, deltaTime, configExists, configuredDevices);
	if (!update.holding)
		return;

	if (update.earlyDone)
	{
		if (mDoneCallback)
			mDoneCallback();
		delete this;   // delete GUI element
		return;
	}

	mDeviceHeld->setColor(update.color);
	if (update.startConfig)
	{
		// picked one!
		InputConfig* config = reinterpret_cast<InputConfig*>(static_cast<uintptr_t>(update.config));
		mWindow->pushGui(new GuiInputConfig(mWindow, config, true, mDoneCallback));
		delete this;
	}
}
