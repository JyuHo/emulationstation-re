#pragma once
#ifndef ES_APP_GUIS_GUI_INFO_POPUP_H
#define ES_APP_GUIS_GUI_INFO_POPUP_H

#include "GuiComponent.h"
#include "Window.h"
#include "es_rust_notifications.h"

class ComponentGrid;
class NinePatchComponent;

class GuiInfoPopup : public GuiComponent
{
public:
	enum class Align { CENTER, RIGHT }; // horizontally, at the top of the screen

	GuiInfoPopup(Window* window, std::string message, int duration, Align align = Align::CENTER);

	void render(const Transform4x4f& parentTrans) override;	
	void update(int deltaTime) override;

	const EsNotificationLook& look()
	{
		return mLook;
	}

	std::string         getMessage() { return mMessage; }
	Align               getAlign() { return mAlign; }

private:
	Align               mAlign;
	std::string         mMessage;

	int                 mStartTime;
	int                 mDuration;
	EsNotificationLook mLook = { true, 0, 0.0f };

	ComponentGrid*      mGrid;
	NinePatchComponent* mFrame;
};

#endif // ES_APP_GUIS_GUI_INFO_POPUP_H
