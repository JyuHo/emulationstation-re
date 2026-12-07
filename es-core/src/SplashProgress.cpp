#include "Splash.h"

#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"

// Progress bar setup is kept out of the constructor so the splash layout stays
// readable. The inactive bar uses the theme image as-is, the active bar is
// tinted and clipped by the rounded-corner stencil in render().
void Splash::setupProgressBar(const std::shared_ptr<ThemeData>& theme, bool useOldSplashLayout)
{
	float baseHeight = 0.036f;

	float w = Renderer::getScreenWidth() / 2.0f;
	float h = Renderer::getScreenHeight() * baseHeight;
	float x = Renderer::getScreenWidth() / 2.0f - w / 2.0f;
	float y = Renderer::getScreenHeight() - (Renderer::getScreenHeight() * 3 * baseHeight);

	auto blankTexture = TextureResource::get(":/white.png", false, true, true, false, false);

	mInactiveProgressbar.setImage(blankTexture);
	mActiveProgressbar.setImage(blankTexture);

	mInactiveProgressbar.setPosition(x, y);
	mInactiveProgressbar.setSize(w, h);
	mInactiveProgressbar.setResize(w, h);
	mActiveProgressbar.setPosition(x, y);
	mActiveProgressbar.setSize(w, h);
	mActiveProgressbar.setResize(w, h);

	mInactiveProgressbar.setColorShift(0x6060607F);
	mInactiveProgressbar.setColorShiftEnd(0x9090907F);
	mInactiveProgressbar.setColorGradientHorizontal(true);

	auto elem = theme->getElement("splash", "progressbar", "image");
	if (elem)
	{
		mInactiveProgressbar.applyTheme(theme, "splash", "progressbar", ThemeFlags::ALL);
		mActiveProgressbar.applyTheme(theme, "splash", "progressbar", ThemeFlags::ALL);

		mRoundCorners = mInactiveProgressbar.getRoundCorners();
	}

	if (useOldSplashLayout)
	{
		mActiveProgressbar.setColorShift(0x006C9EFF);
		mActiveProgressbar.setColorShiftEnd(0x003E5CFF);
	}
	else
	{
		mActiveProgressbar.setColorShift(0xDF1010FF);
		mActiveProgressbar.setColorShiftEnd(0x4F0000FF);
	}

	mActiveProgressbar.setColorGradientHorizontal(true);

	elem = theme->getElement("splash", "progressbar:active", "image");
	if (elem)
		mActiveProgressbar.applyTheme(theme, "splash", "progressbar:active", ThemeFlags::ALL);

	mInactiveProgressbar.setRoundCorners(0);
	mActiveProgressbar.setRoundCorners(0);
}
