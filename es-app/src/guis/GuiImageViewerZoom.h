#pragma once
#ifndef ES_APP_GUIS_GUI_IMAGE_VIEWER_ZOOM_H
#define ES_APP_GUIS_GUI_IMAGE_VIEWER_ZOOM_H

#include "es_rust_views.h"
#include "components/ImageComponent.h"

#include <string>
#include <vector>

// Full-screen zoomable image opened from the image viewer: the image starts scaled to the screen
// and the page and direction keys zoom and pan it. Mouse drag and wheel do the same.
class ZoomableImageComponent : public ImageComponent
{
  public:
	ZoomableImageComponent(Window* window, const std::string& image);

	std::vector<HelpPrompt> getHelpPrompts() override;
	void update(int deltaTime) override;
	bool input(InputConfig* config, Input input) override;

	void lock(bool state);

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult) override;
	bool onMouseWheel(int delta) override;
	void onMouseMove(int x, int y) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	void runAnimation();

	EsZoom getZoom() const;
	void setZoom(const EsZoom& zoom);
	void zoom(float difference);

	Vector2i mPressedPoint;
	EsZoomControl mControl = { 0.0f, { 0.0f, 0.0f } };
	bool mFirstShow;
	bool mLocked;
};

#endif   // ES_APP_GUIS_GUI_IMAGE_VIEWER_ZOOM_H
