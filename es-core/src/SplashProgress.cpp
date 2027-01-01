#include "Splash.h"

#include "ThemeData.h"
#include "es_rust_splash.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"

// Progress bar setup is kept out of the constructor so the splash layout stays
// readable. The inactive bar uses the theme image as-is, the active bar is
// tinted and clipped by the rounded-corner stencil in render().
void Splash::setupProgressBar(const std::shared_ptr<ThemeData>& theme, bool useOldSplashLayout)
{
	const bool hasThemeProgressbar = theme->getElement("splash", "progressbar", "image") != nullptr;
	const bool hasThemeActive = theme->getElement("splash", "progressbar:active", "image") != nullptr;
	const EsSplashProgress progress = es_splash_progress(Renderer::getScreenWidth(), Renderer::getScreenHeight(), useOldSplashLayout, hasThemeProgressbar, hasThemeActive);

	auto blankTexture = TextureResource::get(":/white.png", false, true, true, false, false);

	mInactiveProgressbar.setImage(blankTexture);
	mActiveProgressbar.setImage(blankTexture);

	mInactiveProgressbar.setPosition(progress.x, progress.y);
	mInactiveProgressbar.setSize(progress.width, progress.height);
	mInactiveProgressbar.setResize(progress.width, progress.height);
	mActiveProgressbar.setPosition(progress.x, progress.y);
	mActiveProgressbar.setSize(progress.width, progress.height);
	mActiveProgressbar.setResize(progress.width, progress.height);

	mInactiveProgressbar.setColorShift(progress.inactiveShift);
	mInactiveProgressbar.setColorShiftEnd(progress.inactiveShiftEnd);
	mInactiveProgressbar.setColorGradientHorizontal(progress.inactiveGradientHorizontal);

	if (progress.applyTheme)
	{
		mInactiveProgressbar.applyTheme(theme, "splash", "progressbar", ThemeFlags::ALL);
		mActiveProgressbar.applyTheme(theme, "splash", "progressbar", ThemeFlags::ALL);
	}

	mRoundCorners = es_splash_progress_round_corners(progress.applyTheme, progress.applyTheme ? mInactiveProgressbar.getRoundCorners() : 0.0f);

	mActiveProgressbar.setColorShift(progress.activeShift);
	mActiveProgressbar.setColorShiftEnd(progress.activeShiftEnd);
	mActiveProgressbar.setColorGradientHorizontal(progress.activeGradientHorizontal);

	if (progress.applyActiveTheme)
		mActiveProgressbar.applyTheme(theme, "splash", "progressbar:active", ThemeFlags::ALL);

	mInactiveProgressbar.setRoundCorners(progress.barRoundCorners);
	mActiveProgressbar.setRoundCorners(progress.barRoundCorners);
}
