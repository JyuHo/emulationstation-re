// What the window draws for the light guns.
#include "Window.h"

#include "InputManager.h"
#include "SystemConf.h"
#include "math/Transform4x4f.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"

#include <algorithm>

// The borders are for the camera of a Sinden gun. "controllers.guns.bordersmode":
// - empty: when a gun needs them
// - hidden: something else draws them, such as a bezel
// - gameonly: only in the games, for a computer whose gun is always plugged in
// - force: even without a gun
void Window::renderGunBorders()
{
	const auto guns = InputManager::getInstance()->getGuns();
	const bool isNeeded = std::ranges::any_of(guns, [](const auto& gun)
	    { return gun->needBorders(); });

	const auto setting = [](const char* name)
	{ return SystemConf::getInstance()->get(std::string("controllers.guns.") + name); };
	const std::string mode = setting("bordersmode"), size = setting("borderssize"), color = setting("borderscolor"), ratio = setting("bordersratio");
	using Utils::RustText::view;
	const EsGunBorderStyle style = { view(mode), view(size), view(color), view(ratio) };
	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };

	EsGunBorders borders;
	Renderer::setScreenMargin(0, 0);
	if (mRenderScreenSaver || !es_gun_borders(&style, isNeeded, &screen, &borders))
		return;

	Renderer::setMatrix(Transform4x4f::Identity());
	for (const auto& [x, y, width, height] : borders.outer)
		Renderer::drawRect(x, y, width, height, 0x000000FF);
	for (const auto& [x, y, width, height] : borders.inner)
		Renderer::drawRect(x, y, width, height, borders.color);

	Renderer::setScreenMargin(borders.margin[0], borders.margin[1]);
	Renderer::setMatrix(Transform4x4f::Identity());
}

void Window::renderGunAims()
{
	const auto guns = InputManager::getInstance()->getGuns();
	if (mRenderScreenSaver || guns.empty() || !Settings::DrawGunCrosshair())
		return;

	const auto margin = Renderer::setScreenMargin(0, 0);
	Renderer::setMatrix(Transform4x4f::Identity());

	if (mGunAimTexture == nullptr)
		mGunAimTexture = TextureResource::get(":/gun.png", false, false, true, false);

	if (mGunAimTexture->bind())
	{
		const int side = Renderer::isVerticalScreen() ? Renderer::getScreenWidth() : Renderer::getScreenHeight();
		const int size = side / 32;
		for (const auto& gun : guns)
		{
			if (gun->isMouse() || gun->isLastTickElapsed())
				continue;

			const unsigned int color = es_gun_aim_color(gun->index(), guns.size(), gun->isLButtonDown() || gun->isRButtonDown());
			const float left = gun->x() - size, top = gun->y() - size, right = gun->x() + size, bottom = gun->y() + size;
			const Renderer::Vertex vertices[4] = {
				{ { left, top }, { 0.0f, 0.0f }, color },
				{ { left, bottom }, { 0.0f, 1.0f }, color },
				{ { right, top }, { 1.0f, 0.0f }, color },
				{ { right, bottom }, { 1.0f, 1.0f }, color },
			};
			Renderer::drawTriangleStrips(&vertices[0], 4);
		}
	}

	Renderer::setScreenMargin(margin.x(), margin.y());
}
