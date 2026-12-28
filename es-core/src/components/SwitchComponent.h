#pragma once
#ifndef ES_CORE_COMPONENTS_SWITCH_COMPONENT_H
#define ES_CORE_COMPONENTS_SWITCH_COMPONENT_H

#include "components/RustComponent.h"

#include <functional>

// A choice between yes, no, and sometimes "auto". It is written in Rust: rust/es-utils/src/switch_widget.rs
class SwitchComponent : public RustComponent
{
  public:
	explicit SwitchComponent(Window* window, bool state = false, bool hasAuto = false, bool autoState = false);

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;

	bool getState() const;
	void setState(bool state);
	std::string getValue() const override;
	void setValue(const std::string& value) override;
	bool changed() const;

	bool hasAuto() const;
	void setHasAuto(bool hasAuto);
	bool getAutoState() const;
	void setAutoState(bool isAuto);

	std::vector<HelpPrompt> getHelpPrompts() override;

	void setColor(unsigned int color) override;

	void setOnChangedCallback(const std::function<void()>& callback)
	{
		mOnChangedCallback = callback;
	}

  private:
	void onStateChanged() const;
	void sayState() const;

	std::function<void()> mOnChangedCallback;
};

#endif   // ES_CORE_COMPONENTS_SWITCH_COMPONENT_H
