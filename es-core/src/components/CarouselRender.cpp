// Carousel rendering.
//
// Rust draws the background and gives the place, the scale, the rotation and
// the opacity of each logo. The selected entry is drawn last so it always sits
// on top of its neighbours.
#include "CarouselComponent.h"

#include "components/RustCanvas.h"

#include <vector>

void CarouselComponent::render(const Transform4x4f& parentTrans)
{
	updateItems();

	const EsWidgetCanvas canvas = rustCanvas(this);
	Transform4x4f trans;
	if (!es_widget_render(state(), rustNumbers(parentTrans), &canvas, &trans.r0().x()))
		return;

	renderLogos(trans);
	es_widget_render_over(state(), rustNumbers(trans), &canvas);

	if (!mWasRendered && mShowing)
	{
		mWasRendered = true;
		onShow();
	}
}

void CarouselComponent::updateSide()
{
	mOptions->side = EsCarouselSide::Center;
	if (mLogoAlignment == (isVertical() ? ALIGN_LEFT : ALIGN_TOP))
		mOptions->side = EsCarouselSide::Start;
	else if (mLogoAlignment == (isVertical() ? ALIGN_RIGHT : ALIGN_BOTTOM))
		mOptions->side = EsCarouselSide::End;
}

void CarouselComponent::renderLogos(const Transform4x4f& trans)
{
	updateSide();

	std::vector<EsCarouselLogo> logos;
	es_carousel_logos(state(), &logos, [](void* out, const EsCarouselLogo* logo)
	    { static_cast<std::vector<EsCarouselLogo>*>(out)->push_back(*logo); });

	for (const EsCarouselLogo& logo : logos)
	{
		ensureLogo(mEntries.at(logo.item));

		const std::shared_ptr<GuiComponent>& comp = mEntries.at(logo.item).data.logo;
		if (isWheel())
		{
			comp->setRotationDegrees(logo.rotation);
			comp->setRotationOrigin(mLogoRotationOrigin);
		}

		if (!mAnyLogoHasOpacityStoryboard)
			comp->setOpacity(logo.opacity);

		if (!mAnyLogoHasScaleStoryboard)
			comp->setScale(logo.scale);

		Transform4x4f logoTrans = trans;
		logoTrans.translate(Vector3f(logo.x, logo.y, 0));
		comp->render(logoTrans);
	}
}
