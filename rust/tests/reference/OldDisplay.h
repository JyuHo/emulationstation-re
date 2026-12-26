#pragma once
// The C++ code that es-utils/src/display.rs replaced: parts of RendererWindow.cpp. The settings and the answers of SDL are
// given instead of being asked for.

#include "OldGeometry.h"

#include "es_rust.h"

namespace OldDisplay
{
	using OldGeometry::Rect;
	using OldGeometry::Transform4x4f;

	struct Window
	{
		int windowWidth, windowHeight, screenWidth, screenHeight, screenOffsetX, screenOffsetY, screenRotate;
		int x = -1, y = -1;
		Vector2i screenMargin = Vector2i(0, 0);

		void create(const EsDisplay& settings, int desktopWidth, int desktopHeight, const EsRect* rc)
		{
			windowWidth = settings.windowWidth ? settings.windowWidth : desktopWidth;
			windowHeight = settings.windowHeight ? settings.windowHeight : desktopHeight;
			screenWidth = settings.width ? settings.width : windowWidth;
			screenHeight = settings.height ? settings.height : windowHeight;
			screenOffsetX = settings.offsetX ? settings.offsetX : 0;
			screenOffsetY = settings.offsetY ? settings.offsetY : 0;
			screenRotate = settings.turns ? settings.turns : 0;

			if (screenRotate == 1 || screenRotate == 3)
			{
				int tmp = screenWidth;
				screenWidth = screenHeight;
				screenHeight = tmp;
			}

			if (rc != nullptr)
			{
				x = rc->x;
				y = rc->y;

				if (!settings.isWindowed)
				{
					windowWidth = screenWidth = rc->width;
					windowHeight = screenHeight = rc->height;

					if (screenRotate == 1 || screenRotate == 3)
					{
						int tmp = screenWidth;
						screenWidth = screenHeight;
						screenHeight = tmp;
					}
				}

				if (settings.isWindowed && (settings.windowWidth || settings.width))
				{
					if (windowWidth != rc->width || windowHeight != rc->height)
					{
						x = rc->x + (rc->width - windowWidth) / 2;
						y = rc->y + (rc->height - windowHeight) / 2;
					}
				}
			}
		}

		void drawable(const EsDisplay& settings, int pixelWidth, int pixelHeight)
		{
			windowWidth = pixelWidth;
			windowHeight = pixelHeight;

			if (!settings.width && !settings.height)
			{
				screenWidth = (screenRotate == 1 || screenRotate == 3) ? pixelHeight : pixelWidth;
				screenHeight = (screenRotate == 1 || screenRotate == 3) ? pixelWidth : pixelHeight;
			}
		}

		void updateProjection(Rect& viewport, Transform4x4f& projection) const
		{
			projection = Transform4x4f::Identity();
			viewport = Rect(0, 0, 0, 0);

			switch (screenRotate)
			{
			case 0:
			{
				viewport.x = screenOffsetX + screenMargin.x();
				viewport.y = screenOffsetY + screenMargin.y();
				viewport.w = screenWidth - 2 * screenMargin.x();
				viewport.h = screenHeight - 2 * screenMargin.y();

				projection.orthoProjection(0, screenWidth, screenHeight, 0, -1.0, 1.0);
			}
			break;

			case 1:
			{
				viewport.x = windowWidth - screenOffsetY - screenHeight;
				viewport.y = screenOffsetX;
				viewport.w = screenHeight;
				viewport.h = screenWidth;

				projection.orthoProjection(0, screenHeight, screenWidth, 0, -1.0, 1.0);
				projection.rotate((float)ES_DEG_TO_RAD(90), { 0, 0, 1 });
				projection.translate({ 0, screenHeight * -1.0f, 0 });
			}
			break;

			case 2:
			{
				viewport.x = windowWidth - screenOffsetX - screenWidth;
				viewport.y = windowHeight - screenOffsetY - screenHeight;
				viewport.w = screenWidth;
				viewport.h = screenHeight;

				projection.orthoProjection(0, screenWidth, screenHeight, 0, -1.0, 1.0);
				projection.rotate((float)ES_DEG_TO_RAD(180), { 0, 0, 1 });
				projection.translate({ screenWidth * -1.0f, screenHeight * -1.0f, 0 });
			}
			break;

			case 3:
			{
				viewport.x = screenOffsetY;
				viewport.y = windowHeight - screenOffsetX - screenWidth;
				viewport.w = screenHeight;
				viewport.h = screenWidth;

				projection.orthoProjection(0, screenHeight, screenWidth, 0, -1.0, 1.0);
				projection.rotate((float)ES_DEG_TO_RAD(270), { 0, 0, 1 });
				projection.translate({ screenWidth * -1.0f, 0, 0 });
			}
			break;
			}
		}

		Rect viewportOfMargin() const
		{
			return Rect(screenOffsetX + screenMargin.x(), screenOffsetY + screenMargin.y(), screenWidth - 2 * screenMargin.x(), screenHeight - 2 * screenMargin.y());
		}
	};
}   // namespace OldDisplay
