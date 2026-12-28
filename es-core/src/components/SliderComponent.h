#pragma once
#ifndef ES_CORE_COMPONENTS_SLIDER_COMPONENT_H
#define ES_CORE_COMPONENTS_SLIDER_COMPONENT_H

#include "components/RustComponent.h"

#include <functional>

// A value between two others, with a line and a knob. It is written in Rust: rust/es-utils/src/slider_widget.rs
class SliderComponent : public RustComponent
{
  public:
	// increment: what left and right add. suffix: the unit, that is shown after the value
	SliderComponent(Window* window, float min, float max, float increment, const std::string& suffix = "", bool isAuto = false);

	using GuiComponent::getValue;
	using GuiComponent::setValue;
	void setValue(float value);
	float getValue();
	const std::string& getSuffix() const
	{
		return mSuffix;
	}

	// Whether the value is left to the emulator
	void setAuto(bool isAuto);
	bool getAuto() const;

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;

	void onSizeChanged() override;

	std::vector<HelpPrompt> getHelpPrompts() override;
	void setColor(unsigned int color) override;

	void setOnValueChanged(const std::function<void(const float&)>& callback)
	{
		mValueChanged = callback;
	}

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;
	void onMouseMove(int x, int y) override;

  private:
	void onValueChanged();
	void sayValue() const;

	std::string mSuffix;
	std::function<void(const float&)> mValueChanged;

	bool mIsKnobHot = false;   // the mouse is over the knob
	int mScreenX = -1;
};

#endif   // ES_CORE_COMPONENTS_SLIDER_COMPONENT_H
