#pragma once
#ifndef ES_CORE_COMPONENTS_BUSY_COMPONENT_H
#define ES_CORE_COMPONENTS_BUSY_COMPONENT_H

#include "components/RustThemeComponent.h"
#include "components/FrameBehind.h"
#include <SDL3/SDL_mutex.h>

// The box that says that something is being done: a frame, a turning picture and a text. It is written in Rust:
// rust/es-utils/src/busy_widget.rs
class BusyComponent : public RustThemeComponent
{
  public:
	explicit BusyComponent(Window* window, const std::string& text = "__default__");
	~BusyComponent() override;

	void onSizeChanged() override;
	void setText(const std::string& txt);

	void reset(); // reset to frame 0

	void render(const Transform4x4f& parentTrans) override;
	void changeBehind(const Transform4x4f& place, const Vector2f& size) override;

	void setBackgroundVisible(bool visible);

	// Opt-in: the text keeps this width (pixels) whatever it says, so the box does not resize as the
	// text changes (progress messages). 0 (default) : the box fits the text.
	void setFixedTextWidth(float width);

  private:
	SDL_Mutex* mutex;
	bool threadMessagechanged;
	std::string threadMessage;
	Vector2f mBackgroundCorner;
	FrameBehind mBehind;
};

#endif // ES_CORE_COMPONENTS_BUSY_COMPONENT_H
