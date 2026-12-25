#pragma once

#include <mutex>
#include "GuiComponent.h"
#include "es_rust_notifications.h"

class ComponentGrid;
class NinePatchComponent;
class TextComponent;
class Window;

class AsyncNotificationComponent : public GuiComponent
{
	friend class Window;

protected:
	AsyncNotificationComponent(Window* window, bool actionLine = true);
	~AsyncNotificationComponent() override;

public:
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

	void updateTitle(const std::string& text);
	void updateText(const std::string& text, const std::string& action = "");
	void updatePercent(int percent);

	const EsProgress& progress()
	{
		return mProgress;
	}
	Vector2f getFullSize() { return mFullSize; };

	void close();
	
private:
	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mGameName;
	std::shared_ptr<TextComponent> mAction;

	std::string mNextGameName;
	std::string mNextTitle;
	std::string mNextAction;

	ComponentGrid* mGrid;
	NinePatchComponent* mFrame;

	std::mutex					mMutex;

	int mPercent;

	EsProgress mProgress = { 0, 0, false, { true, 0, 0.0f } };

	Vector2f			mFullSize;
};