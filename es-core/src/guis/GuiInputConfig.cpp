#include "LocaleES.h"
#include "guis/GuiInputConfig.h"

#include "InputConfig.h"
#include "InputManager.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ComponentList.h"
#include "components/TextComponent.h"
#include "es_rust_input_config.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <cstdint>
#include <cstdio>

// Controller configuration dialog. It shows one row per mappable input, captures
// the next button/axis for the selected row, and saves the device configuration
// on OK. The rows, the capture and the hotkey choice live in Rust:
// rust/es-utils/src/input_config.rs

namespace
{
	Input toInput(const EsInputConfigInput& value)
	{
		return Input(value.device, static_cast<InputType>(value.kind), value.id, value.value, value.configured);
	}

	EsInputConfigInput toRust(const Input& value)
	{
		return { value.device, static_cast<int32_t>(value.type), value.id, value.value, value.configured };
	}

	void sayInputConfig(void*, EsInputConfigText text, int32_t seconds, const EsInputConfigInput* input, void* out, EsAppend append) noexcept
	{
		std::string words;
		switch (text)
		{
		case EsInputConfigText::Press:
			words = _("PRESS ANYTHING");
			break;
		case EsInputConfigText::NotDefined:
			words = _("-NOT DEFINED-");
			break;
		case EsInputConfigText::AlreadyTaken:
			words = _("ALREADY TAKEN");
			break;
		case EsInputConfigText::Assigned:
		{
			Input value = input != nullptr ? toInput(*input) : Input();
			words = Utils::String::toUpper(value.string());
			break;
		}
		case EsInputConfigText::HoldFor:
		{
			char strbuf[256];
			snprintf(strbuf, 256, ngettext("HOLD FOR %iS TO SKIP", "HOLD FOR %iS TO SKIP", seconds), seconds);
			words = strbuf;
			break;
		}
		}
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	bool hostMappedAny(void* context, const EsInputConfigInput* input) noexcept
	{
		return static_cast<InputConfig*>(context)->getMappedTo(toInput(*input)).size() > 0;
	}

	bool hostIsMappedTo(void* context, EsText name, const EsInputConfigInput* input) noexcept
	{
		return static_cast<InputConfig*>(context)->isMappedTo(Utils::RustText::text(name), toInput(*input));
	}

	void hostMapInput(void* context, EsText name, const EsInputConfigInput* input) noexcept
	{
		static_cast<InputConfig*>(context)->mapInput(Utils::RustText::text(name), toInput(*input));
	}

	void hostUnmapInput(void* context, EsText name) noexcept
	{
		static_cast<InputConfig*>(context)->unmapInput(Utils::RustText::text(name));
	}

	bool hostGetInput(void* context, EsText name, EsInputConfigInput* input) noexcept
	{
		Input mapping;
		if (!static_cast<InputConfig*>(context)->getInputByName(Utils::RustText::text(name), &mapping))
			return false;
		*input = toRust(mapping);
		return true;
	}

	void hostClear(void* context) noexcept
	{
		static_cast<InputConfig*>(context)->clear();
	}

	EsInputConfigHost hostFor(InputConfig* config)
	{
		return { config, hostMappedAny, hostIsMappedTo, hostMapInput, hostUnmapInput, hostGetInput, hostClear };
	}

	EsInputConfigTexts textsFor()
	{
		return { nullptr, sayInputConfig };
	}
}   // namespace

GuiInputConfig::GuiInputConfig(Window* window, InputConfig* target, bool reconfigureAll, const std::function<void()>& okCallback)
    : GuiComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 7)),
      mState(nullptr), mTargetConfig(target), mBusyAnim(window)
{
	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mGrid.setSeparatorColor(theme->Text.separatorColor);

	LOG(LogInfo) << "Configuring device " << target->getDeviceId() << " (" << target->getDeviceName() << ").";

#ifdef INVERTEDINPUTCONFIG
	const bool inverted = true;
#else
	const bool inverted = false;
#endif
	const EsInputConfigDevice device = { target->getDeviceId(), target->getDeviceNbButtons(), target->getDeviceNbAxes(), target->getDeviceNbHats() };
	const EsInputConfigHost host = hostFor(target);
	mState = es_input_config_new(device, inverted, Utils::RustText::view(BUTTON_OK), reconfigureAll, &host);
	es_input_config_rows(mState, this, addRow);

	addChild(&mBackground);
	addChild(&mGrid);

	// 0 is a spacer row
	mGrid.setEntry(std::make_shared<GuiComponent>(mWindow), Vector2i(0, 0), false);

	mTitle = std::make_shared<TextComponent>(mWindow, _("CONFIGURING"), theme->Title.font, theme->Title.color, ALIGN_CENTER);
	mGrid.setEntry(mTitle, Vector2i(0, 1), false, true);

	char strbuf[256];
	const EsInputConfigDeviceTitle title = es_input_config_device_title(target->getDeviceId());
	if (title.kind == EsInputConfigTitle::Keyboard)
		snprintf(strbuf, sizeof(strbuf), "%s", _("KEYBOARD").c_str());
	else if (title.kind == EsInputConfigTitle::Cec)
		snprintf(strbuf, sizeof(strbuf), "%s", _("CEC").c_str());
	else
	{
		snprintf(strbuf, 256, _("GAMEPAD %i").c_str(), title.number);
	}
	mSubtitle1 = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(strbuf), theme->Text.font, theme->Title.color, ALIGN_CENTER);
	mGrid.setEntry(mSubtitle1, Vector2i(0, 2), false, true);

	mSubtitle2 = std::make_shared<TextComponent>(mWindow, _("HOLD ANY BUTTON TO SKIP"), theme->TextSmall.font, theme->TextSmall.color, ALIGN_CENTER);
	mGrid.setEntry(mSubtitle2, Vector2i(0, 3), false, true);

	// 4 is a spacer row

	setupInputList();
	applyInitialChanges();
	setupButtons(okCallback);

	if (Renderer::ScreenSettings::fullScreenMenus())
		setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
		setSize(Renderer::getScreenWidth() * 0.6f, Renderer::getScreenHeight() * 0.75f);

	setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
}

GuiInputConfig::~GuiInputConfig()
{
	es_input_config_free(mState);
}

void GuiInputConfig::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	// update grid
	mGrid.setSize(mSize);

	float h = (mTitle->getFont()->getHeight() +   // *0.75f
	              mSubtitle1->getFont()->getHeight() +
	              mSubtitle2->getFont()->getHeight() +
	              0.03f +
	              mButtonGrid->getSize().y()) /
	    mSize.y();

	int cnt = (1.0 - h) / (mList->getRowHeight(0) / mSize.y());

	mGrid.setRowHeight(1, mTitle->getFont()->getHeight());
	mGrid.setRowHeight(2, mSubtitle1->getFont()->getHeight());
	mGrid.setRowHeight(3, mSubtitle2->getFont()->getHeight());
	mGrid.setRowHeight(5, (mList->getRowHeight(0) * cnt + 2));
	mGrid.setRowHeight(6, mButtonGrid->getSize().y());

	mBusyAnim.setSize(mSize);
}

void GuiInputConfig::applyChange(const EsInputConfigRowChange* change)
{
	if (change == nullptr || change->row >= mMappings.size())
		return;
	mMappings[change->row]->setText(Utils::RustText::text(change->text));
	mMappings[change->row]->setColor(change->color);
}

void GuiInputConfig::addChange(void* out, const EsInputConfigRowChange* change) noexcept
{
	static_cast<GuiInputConfig*>(out)->applyChange(change);
}

void GuiInputConfig::addRow(void* out, const EsInputConfigRow* row) noexcept
{
	auto* self = static_cast<GuiInputConfig*>(out);
	self->GUI_INPUT_CONFIG_LIST.push_back({ Utils::RustText::text(row->name), row->skippable, Utils::RustText::text(row->display), Utils::RustText::text(row->icon) });
}

void GuiInputConfig::stopScrolling(void* out) noexcept
{
	auto* self = static_cast<GuiInputConfig*>(out);
	if (self->mList != nullptr)
		self->mList->stopScrolling();
}

int32_t GuiInputConfig::moveCursor(void* out) noexcept
{
	auto* self = static_cast<GuiInputConfig*>(out);
	if (self->mList == nullptr || !self->mList->moveCursor(1))
		return -1;
	return static_cast<int32_t>(self->mList->getCursorId());
}

void GuiInputConfig::applyInitialChanges()
{
	const EsInputConfigTexts texts = textsFor();
	const EsInputConfigChanges changes = { this, addChange };
	es_input_config_initial(mState, ThemeData::getMenuTheme()->Text.color, &texts, &changes);
}

bool GuiInputConfig::handleRowInput(int row, InputConfig* config, Input input)
{
	const EsInputConfigInput rustInput = toRust(input);
	const EsInputConfigHost host = hostFor(mTargetConfig);
	const EsInputConfigList list = { this, stopScrolling, moveCursor };
	const EsInputConfigTexts texts = textsFor();
	const EsInputConfigChanges changes = { this, addChange };
	const EsInputConfigCallbacks callbacks = { &host, &list, &texts, &changes };
	const EsInputConfigInputResult result = es_input_config_input(mState, static_cast<size_t>(row), config == mTargetConfig, &rustInput, &callbacks);

	if (result.hasAssigned && result.assignedRow < GUI_INPUT_CONFIG_LIST.size())
	{
		Input assigned = toInput(result.assignedInput);
		LOG(LogInfo) << "  Mapping [" << assigned.string() << "] -> " << GUI_INPUT_CONFIG_LIST[result.assignedRow].name;
	}

	if (result.moveGridCursor)
		mGrid.moveCursor(Vector2i(0, 1));

	return result.handled;
}

bool GuiInputConfig::hasHotkey()
{
	const EsInputConfigHost host = hostFor(mTargetConfig);
	return es_input_config_ok(mState, &host) == EsInputConfigOk::Save;
}

void GuiInputConfig::setSelectAsHotkey()
{
	const EsInputConfigHost host = hostFor(mTargetConfig);
	es_input_config_use_select(mState, &host);
}

void GuiInputConfig::disableHotkey()
{
	const EsInputConfigHost host = hostFor(mTargetConfig);
	es_input_config_disable_hotkey(mState, &host);
}

void GuiInputConfig::update(int deltaTime)
{
	const EsInputConfigHost host = hostFor(mTargetConfig);
	const EsInputConfigList list = { this, stopScrolling, moveCursor };
	const EsInputConfigTexts texts = textsFor();
	const EsInputConfigChanges changes = { this, addChange };
	const EsInputConfigCallbacks callbacks = { &host, &list, &texts, &changes };
	const EsInputConfigUpdateResult result = es_input_config_update(mState, deltaTime, ThemeData::getMenuTheme()->Text.color, &callbacks);
	if (result.moveGridCursor)
		mGrid.moveCursor(Vector2i(0, 1));
}
