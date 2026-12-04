#pragma once

#ifndef ES_APP_GUIS_GUI_RENDER_DEMO_H
#define ES_APP_GUIS_GUI_RENDER_DEMO_H

#include "GuiComponent.h"
#include "math/Vector2f.h"

#include <string>
#include <vector>

class Window;
class TextComponent;
class RectangleComponent;

// A small validation screen for the rendering features added to this fork:
// single-pass text outlines, letter spacing, shaped Arabic, rectangle shadows
// and gradients, backdrop blur and the render statistics overlay.
//
// `--render-demo` opens it interactively. `--render-demo-capture <dir>` walks
// every page, writes one PNG per page and exits, which is what the screenshots
// in docs/render-improvements.md were produced with.
class GuiRenderDemo : public GuiComponent
{
  public:
	GuiRenderDemo(Window* window, const std::string& captureDir);

	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void onSizeChanged() override;

  private:
	struct Entry
	{
		int page;
		TextComponent* text;
		Vector2f pos;
		Vector2f size;
	};

	struct RectEntry
	{
		int page;
		RectangleComponent* rect;
		Vector2f pos;
		Vector2f size;
	};

	void buildComponents();
	void relayout();
	void setPage(int page);
	void updateStats();

	Window* mWindow;
	std::string mCaptureDir;
	std::vector<Entry> mTexts;
	std::vector<RectEntry> mRects;
	TextComponent* mStatsText = nullptr;

	int mPage = 0;
	static constexpr int PAGE_COUNT = 4;
	float mSettled = 0.0f;
	float mStatsElapsed = 0.0f;
	bool mCapturePending = false;
	bool mCaptured = false;
};

#endif
