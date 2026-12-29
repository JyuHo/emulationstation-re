#pragma once

#include <mutex>
#include "components/RustThemeComponent.h"
#include "components/FrameBehind.h"
#include "es_rust_notifications.h"

class Window;

// The box of the volume, at the top left of the screen. It is written in Rust:
// rust/es-utils/src/volume_info_widget.rs
class VolumeInfoComponent : public RustThemeComponent
{
  public:
	VolumeInfoComponent(Window* window, bool actionLine = true);
	~VolumeInfoComponent() override;

	void render(const Transform4x4f& parentTrans) override;
	void update(int deltaTime) override;
	void changeBehind(const Transform4x4f& place, const Vector2f& size) override;

	void reset()
	{
		mVolume.level = -1;
	}

  private:
	EsVolume mVolume = { -1, 0, -1 };

	Vector2f mBackgroundCorner;
	FrameBehind mBehind;
};
