#include "views/SystemView.h"

#include "components/RustCanvas.h"
#include "renderers/Renderer.h"

// Drawing of the view of the systems, in the order given by SystemViewScene.cpp.

void SystemView::render(const Transform4x4f& parentTrans)
{
	if (mEntries.empty() || !mVisible)
		return;

	const Transform4x4f trans = getTransform() * parentTrans;
	if (!Renderer::isVisibleOnScreen(Renderer::getScreenRect(trans, mSize)))
		return;

	for (const EsSystemsStep& step : steps(trans))
		renderStep(step, trans);
}

void SystemView::renderStep(const EsSystemsStep& step, const Transform4x4f& trans)
{
	switch (step.kind)
	{
	case EsSystemsStepKind::Clip:
		Renderer::pushClipRect(step.area[0], step.area[1], step.area[2], step.area[3]);
		break;
	case EsSystemsStepKind::EndOfClip:
		Renderer::popClipRect();
		break;
	case EsSystemsStepKind::Extra:
		renderExtra(step);
		break;
	case EsSystemsStepKind::Backgrounds:
		for (auto background : mStaticBackgrounds)
			background->render(trans);
		break;
	case EsSystemsStepKind::Carousel:
		mCarousel.render(trans);
		break;
	case EsSystemsStepKind::Information:
		Renderer::setMatrix(trans);
		mSystemInfo.render(trans);
		break;
	}
}

void SystemView::renderExtra(const EsSystemsStep& step)
{
	GuiComponent* extra = mEntries[step.system].backgroundExtras[step.extra];
	if (step.opacity == 1.0f)
	{
		extra->render(rustTransform(step.place));
		return;
	}

	const auto opacity = extra->getOpacity();
	extra->setOpacity(step.opacity * opacity);
	extra->render(rustTransform(step.place));
	extra->setOpacity(opacity);
}
