#pragma once
#ifndef ES_APP_GUIS_GUI_INFO_POPUP_H
#define ES_APP_GUIS_GUI_INFO_POPUP_H

#include "Window.h"
#include "components/RustComponent.h"
#include "es_rust_notifications.h"

class ComponentGrid;
class NinePatchComponent;

// A message at the top of the screen for a while: its size, its place and its look are in Rust,
// rust/es-utils/src/notifications.rs
class GuiInfoPopup : public RustComponent
{
public:
	enum class Align { CENTER, RIGHT }; // horizontally, at the top of the screen

	GuiInfoPopup(Window* window, std::string message, int duration, Align align = Align::CENTER);

	void render(const Transform4x4f& parentTrans) override;	
	void update(int deltaTime) override;

	EsNotificationLook look()
	{
		return es_popup_look(state());
	}

	std::string         getMessage() { return mMessage; }
	Align               getAlign() { return mAlign; }

private:
	Align               mAlign;
	std::string         mMessage;

	ComponentGrid*      mGrid;
	NinePatchComponent* mFrame;
};

#endif // ES_APP_GUIS_GUI_INFO_POPUP_H
