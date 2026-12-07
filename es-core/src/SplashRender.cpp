#include "Splash.h"

#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "math/Misc.h"

// Draws the splash background, extras and progress bar. Extras are rendered in
// z-index buckets (below 5, 5..10, 10+) so theme decorations can sit behind or
// above the logo and the progress bar without changing the component tree.
void Splash::render(float opacity, bool swapBuffers)
{
	if (opacity == 0)
		return;

	unsigned char alpha = (unsigned char)(opacity * 255);

	mText.setOpacity(alpha);

	Transform4x4f trans = Transform4x4f::Identity();
	Renderer::setMatrix(trans);
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), (mBackgroundColor & 0xFFFFFF00) | alpha);

	for (auto extra : mExtras)
		extra->setOpacity(alpha);

	for (auto extra : mExtras)
		if (extra->getZIndex() < 5)
			extra->render(trans);

	mBackground.setOpacity(alpha);
	mBackground.render(trans);

	for (auto extra : mExtras)
		if (extra->getZIndex() >= 5 && extra->getZIndex() < 10)
			extra->render(trans);

	if (mPercent >= 0)
	{
		Renderer::setMatrix(trans);

		auto pos = mInactiveProgressbar.getPosition();
		auto sz = mInactiveProgressbar.getSize();

		mInactiveProgressbar.setOpacity(alpha);
		mActiveProgressbar.setOpacity(alpha);
		mActiveProgressbar.setSize(sz.x() * mPercent, sz.y());

		float radius = Math::max(sz.x(), sz.y()) * mRoundCorners;

		if (radius > 1)
			Renderer::enableRoundCornerStencil(pos.x(), pos.y(), sz.x(), sz.y(), radius);

		mInactiveProgressbar.render(trans);
		mActiveProgressbar.render(trans);

		if (radius > 1)
			Renderer::disableStencil();
	}

	if (!mText.getText().empty())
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
		if (extra->getZIndex() >= 10)
			extra->render(trans);

	if (swapBuffers)
	{
		Renderer::swapBuffers();
	}
}
