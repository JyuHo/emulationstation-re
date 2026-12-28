#pragma once
#ifndef ES_CORE_COMPONENTS_HELP_COMPONENT_H
#define ES_CORE_COMPONENTS_HELP_COMPONENT_H

#include "components/RustComponent.h"
#include "HelpStyle.h"

// The help bar at the bottom of the screen. It is written in Rust: rust/es-utils/src/help_widget.rs
class HelpComponent : public RustComponent
{
  public:
	explicit HelpComponent(Window* window);

	void clearPrompts();
	void setPrompts(const std::vector<HelpPrompt>& prompts);

	void render(const Transform4x4f& parent) override;

	void setStyle(const HelpStyle& style);

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	std::string getIconPath(const std::string& name) const;
	void updateGrid();

	std::vector<HelpPrompt> mPrompts;
	HelpStyle mStyle;

	int mHotItem = -1;
	int mShown = 0;
	bool mActive = false;
};

#endif   // ES_CORE_COMPONENTS_HELP_COMPONENT_H
