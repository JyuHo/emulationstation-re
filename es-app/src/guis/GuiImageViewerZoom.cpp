// Zoomable image of the image viewer: the constructor scales the image to the screen, the first
// update animates it into place, and the input handlers zoom and pan. A locked image ignores the
// close keys, so it can be shown over another screen without being dismissed.
#include "guis/GuiImageViewerZoom.h"

#include "LocaleES.h"
#include "Window.h"
#include "animations/LambdaAnimation.h"
#include "components/HelpComponent.h"
#include "math/Misc.h"

#include <string>
#include <vector>

ZoomableImageComponent::ZoomableImageComponent(Window* window, const std::string& image)
    : ImageComponent(window, true, false)
{
	mLocked = false;
	mFirstShow = true;
	mZooming = 0;
	mMoving = Vector2f::Zero();

	mCheckClipping = false;

	setIsLinear(true);
	setImage(image, false, MaxSizeInfo(8192, 8192));

	setPosition(Renderer::getScreenWidth() * 0.5, Renderer::getScreenHeight() * 0.5);
	setOrigin(0.5, 0.5);
	setMaxSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
}

EsZoom ZoomableImageComponent::getZoom() const
{
	const auto origin = getOrigin();
	return { getScale(), { origin.x(), origin.y() } };
}

void ZoomableImageComponent::setZoom(const EsZoom& zoom)
{
	setScale(zoom.scale);
	setOrigin(zoom.origin[0], zoom.origin[1]);
}

void ZoomableImageComponent::zoom(float difference)
{
	EsZoom zoom = getZoom();
	es_zoom_grow(&zoom, difference);
	setScale(zoom.scale);
}

void ZoomableImageComponent::runAnimation()
{
	auto sz = getSize();
	if (sz.x() > 0 && sz.y() > 0)
	{
		const float size[] = { sz.x(), sz.y() };
		const float screen[] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
		const EsZoom from = getZoom();
		const EsZoom to = es_zoom_filling(&from, &size, &screen);

		Animation* infoFadeIn = new LambdaAnimation([this, from, to](float t)
		    { setZoom(es_zoom_towards(&from, &to, t)); }, 350);

		setAnimation(infoFadeIn);
	}
}

std::vector<HelpPrompt> ZoomableImageComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK"), [&]
	    { delete this; }));
	prompts.push_back(HelpPrompt("l", _("ZOOM OUT"), [&]
	    { onMouseWheel(-1); }));
	prompts.push_back(HelpPrompt("r", _("ZOOM IN"), [&]
	    { onMouseWheel(1); }));
	prompts.push_back(HelpPrompt("up/down/left/right", _("MOVE")));

	return prompts;
}

void ZoomableImageComponent::update(int deltaTime)
{
	ImageComponent::update(deltaTime);

	if (mFirstShow)
	{
		mFirstShow = false;
		runAnimation();
	}

	if (mZooming != 0)
		zoom(mZooming * (deltaTime * 0.0015f));

	if (mMoving.x() != 0 || mMoving.y() != 0)
	{
		float moveSpeed = deltaTime * 0.0003f;

		auto org = getOrigin();
		org.x() = org.x() + mMoving.x() * moveSpeed;
		org.y() = org.y() + mMoving.y() * moveSpeed;
		setOrigin(org);
	}
}

// Paged keys zoom while held and the directions pan; the hat and the key release stop the
// movement. A locked image keeps the close keys for the screen underneath.
bool ZoomableImageComponent::input(InputConfig* config, Input input)
{
	if (input.value != 0)
	{
		if (!mLocked && (config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo(BUTTON_OK, input)))
		{
			delete this;
			return true;
		}

		if (config->isMappedLike("pageup", input))
		{
			mZooming = -1;
			return true;
		}

		if (config->isMappedLike("pagedown", input))
		{
			mZooming = 1;
			return true;
		}

		if (config->isMappedLike("down", input))
		{
			mMoving.y() = 1;
			return true;
		}

		if (config->isMappedLike("up", input))
		{
			mMoving.y() = -1;
			return true;
		}

		if (config->isMappedLike("left", input))
		{
			mMoving.x() = -1;
			return true;
		}

		if (config->isMappedLike("right", input))
		{
			mMoving.x() = 1;
			return true;
		}
	}
	else
	{
		if (input.type == InputType::TYPE_HAT)
		{
			mMoving = Vector2f::Zero();
			return true;
		}

		if (config->isMappedLike("left", input) || config->isMappedLike("right", input))
		{
			mMoving.x() = 0;
			return true;
		}

		if (config->isMappedLike("down", input) || config->isMappedLike("up", input))
		{
			mMoving.y() = 0;
			return true;
		}

		if (config->isMappedLike("pagedown", input) || config->isMappedLike("pageup", input))
		{
			mZooming = 0;
			return true;
		}
	}

	return ImageComponent::input(config, input);
}

void ZoomableImageComponent::lock(bool state)
{
	mLocked = state;
}

bool ZoomableImageComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult != nullptr)
	{
		for (auto cp : *pResult)
			if (cp->isKindOf<HelpComponent>())
				return false;

		pResult->push_back(this);
	}

	return true;
}

bool ZoomableImageComponent::onMouseWheel(int delta)
{
	zoom(delta * 0.1f);
	return true;
}

void ZoomableImageComponent::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		const float size[] = { getSize().x(), getSize().y() };
		EsZoom zoom = getZoom();
		es_zoom_drag(&zoom, &size, mPressedPoint.x() - x, mPressedPoint.y() - y);
		setOrigin(zoom.origin[0], zoom.origin[1]);

		mPressedPoint = Vector2i(x, y);
	}
}

bool ZoomableImageComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1)
	{
		if (pressed)
		{
			mPressedPoint = Vector2i(x, y);
			mWindow->setMouseCapture(this);
		}
		else if (mWindow->hasMouseCapture(this))
			mWindow->releaseMouseCapture();

		return true;
	}

	return false;
}
