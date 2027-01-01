#include "Splash.h"

#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "es_rust_splash.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"

// Draws the splash background, extras and progress bar. Extras are rendered in
// z-index buckets (below 5, 5..10, 10+) so theme decorations can sit behind or
// above the logo and the progress bar without changing the component tree.
void Splash::render(float opacity, bool swapBuffers)
{
	const auto progressSize = mInactiveProgressbar.getSize();
	const EsSplashRender plan = es_splash_render(opacity, mBackgroundColor, mPercent, mRoundCorners, progressSize.x(), progressSize.y(), !mText.getText().empty(), swapBuffers);
	if (plan.skip)
		return;

	unsigned char alpha = plan.alpha;

	mText.setOpacity(alpha);

	Transform4x4f trans = Transform4x4f::Identity();
	Renderer::setMatrix(trans);
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), plan.background);

	for (auto extra : mExtras)
		extra->setOpacity(alpha);

	for (auto extra : mExtras)
		if (es_splash_extra_bucket(extra->getZIndex()) == ES_SPLASH_BUCKET_BELOW_FIVE)
			extra->render(trans);

	mBackground.setOpacity(alpha);
	mBackground.render(trans);

	for (auto extra : mExtras)
		if (es_splash_extra_bucket(extra->getZIndex()) == ES_SPLASH_BUCKET_FIVE_TO_TEN)
			extra->render(trans);

	if (plan.showProgress)
	{
		Renderer::setMatrix(trans);

		auto pos = mInactiveProgressbar.getPosition();
		auto sz = mInactiveProgressbar.getSize();

		mInactiveProgressbar.setOpacity(alpha);
		mActiveProgressbar.setOpacity(alpha);
		mActiveProgressbar.setSize(plan.progressWidth, plan.progressHeight);

		if (plan.stencil)
			Renderer::enableRoundCornerStencil(pos.x(), pos.y(), sz.x(), sz.y(), plan.radius);

		mInactiveProgressbar.render(trans);
		mActiveProgressbar.render(trans);

		if (plan.stencil)
			Renderer::disableStencil();
	}

	if (plan.drawText)
	{
		// Ensure font is loaded
		auto font = mText.getFont();
		if (font != nullptr)
			font->reload();
		else
			Font::get(FONT_SIZE_MEDIUM)->reload();

		mText.render(trans);
	}

	for (auto extra : mExtras)
		if (es_splash_extra_bucket(extra->getZIndex()) == ES_SPLASH_BUCKET_TEN_AND_MORE)
			extra->render(trans);

	if (plan.swap)
	{
		Renderer::swapBuffers();
	}
}
