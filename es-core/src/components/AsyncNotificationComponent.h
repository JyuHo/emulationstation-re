#pragma once

#include <mutex>
#include "components/RustThemeComponent.h"
#include "components/FrameBehind.h"
#include "es_rust_notifications.h"

class Window;

// The box of a download or a scrape, at the top right of the screen. It is written in Rust:
// rust/es-utils/src/async_notification_widget.rs
class AsyncNotificationComponent : public RustThemeComponent
{
	friend class Window;

  protected:
	AsyncNotificationComponent(Window* window, bool actionLine = true);
	~AsyncNotificationComponent() override;

  public:
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void changeBehind(const Transform4x4f& place, const Vector2f& size) override;

	void updateTitle(const std::string& text);
	void updateText(const std::string& text, const std::string& action = "");
	void updatePercent(int percent);

	const EsProgress& progress()
	{
		return mProgress;
	}

	void close();

  private:
	std::string mNextGameName;
	std::string mNextTitle;
	std::string mNextAction;

	std::mutex mMutex;

	int mPercent;

	EsProgress mProgress = { 0, 0, false, { true, 0, 0.0f } };

	Vector2f mBackgroundCorner;
	FrameBehind mBehind;
};
