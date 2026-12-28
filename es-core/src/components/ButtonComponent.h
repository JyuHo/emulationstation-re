#pragma once
#ifndef ES_CORE_COMPONENTS_BUTTON_COMPONENT_H
#define ES_CORE_COMPONENTS_BUTTON_COMPONENT_H

#include "components/RustComponent.h"

#include <functional>

// A frame with a text, for the pads and the mouse. It is written in Rust: rust/es-utils/src/button_widget.rs
class ButtonComponent : public RustComponent
{
  public:
	explicit ButtonComponent(Window* window, const std::string& text = "", const std::string& helpText = "", const std::function<void()>& func = nullptr, bool upperCase = true);

	void setEnabled(bool isEnabled);

	bool input(InputConfig* config, Input input) override;

	void setText(const std::string& text, const std::string& helpText, bool upperCase = true);

	const std::string& getText() const
	{
		return mText;
	}
	const std::function<void()>& getPressedFunc() const
	{
		return mPressedFunc;
	}

	void onSizeChanged() override;
	void onPaddingChanged() override;
	void onFocusGained() override;
	void onFocusLost() override;

	// Instead of the color of the theme
	void setColorShift(unsigned int color);
	void removeColorShift();

	std::vector<HelpPrompt> getHelpPrompts() override;

	// false: it only has a frame when it is selected
	void setRenderNonFocusedBackground(bool hasFrame);

	bool hasFocus() const
	{
		return mFocused;
	}

	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	void press() const;
	void setMousePressed(bool isPressed);

	std::function<void()> mPressedFunc;
	std::string mText;
	std::string mHelpText;
	bool mFocused = false;
	bool mEnabled = true;
	bool mMousePressed = false;
};

#endif   // ES_CORE_COMPONENTS_BUTTON_COMPONENT_H
