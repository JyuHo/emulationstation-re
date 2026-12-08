#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

void GridTileComponent::setSelected(bool selected, bool allowAnimation, Vector3f* pPosition, bool force, bool startsVideo)
{
	if (!isShowing() || !ALLOWANIMATIONS)
		allowAnimation = false;

	if (mSelected == selected && !force)
	{
		if (mHasItemTemplate && !mSelected)
		{
			if (selectStoryboard("scroll"))
				startStoryboard();

			for (auto comp : enumerateExtraChildrens())
			{
				if (comp->isStoryBoardRunning("scroll"))
					comp->deselectStoryboard(false);

				if (comp->selectStoryboard("scroll"))
					comp->startStoryboard();
			}
		}
		else if (mSelected && startsVideo)
			startVideo();

		return;
	}

	if (mSelected != selected)
		handleStoryBoard(selected);

	mSelected = selected;

	if (mHasItemTemplate)
		return;

	if (!mSelected)
	{
		mBackground.setAnimateTiming(0);
		stopVideo();
	}

	if (selected)
	{
		if (pPosition == nullptr || !allowAnimation)
		{
			cancelAnimation(3);

			this->setSelectedZoom(1);
			mAnimPosition = Vector3f(0, 0, 0);

			if (startsVideo)
				startVideo();

			resize();
		}
		else
		{
			if (pPosition == nullptr)
				mAnimPosition = Vector3f(0, 0, 0);
			else
				mAnimPosition = Vector3f(pPosition->x(), pPosition->y(), pPosition->z());

			auto func = [this](float t)
			{
				t -= 1;   // cubic ease out
				float pct = Math::lerp(0, 1, t * t * t + 1);

				this->setSelectedZoom(pct);
			};

			cancelAnimation(3);
			setAnimation(new LambdaAnimation(func, 250), 0, [this, startsVideo]
			    {
				this->setSelectedZoom(1);
				mAnimPosition = Vector3f(0, 0, 0);
				if (startsVideo)
					startVideo(); }, false, 3);
		}
	}
	else   // if (!selected)
	{
		if (!allowAnimation)
		{
			cancelAnimation(3);
			this->setSelectedZoom(0);
			stopVideo();
			resize();
		}
		else
		{
			this->setSelectedZoom(1);
			stopVideo();

			auto func = [this](float t)
			{
				t -= 1;   // cubic ease out
				float pct = Math::lerp(0, 1, t * t * t + 1);
				this->setSelectedZoom(1.0 - pct);
			};

			cancelAnimation(3);
			setAnimation(new LambdaAnimation(func, 250), 0, [this]
			    { this->setSelectedZoom(0); }, false, 3);
		}
	}
}

void GridTileComponent::setSelectedZoom(float percent)
{
	if (mSelectedZoomPercent == percent)
		return;

	mSelectedZoomPercent = percent;
	resize();
}

Vector3f GridTileComponent::getBackgroundPosition()
{
	return Vector3f(mBackground.getPosition().x() + mPosition.x(), mBackground.getPosition().y() + mPosition.y(), 0);
}

static Vector2f mixVectors(const Vector2f& def, const Vector2f& sel, float percent)
{
	if (def == sel || percent == 0)
		return def;

	if (percent == 1)
		return sel;

	float x = def.x() * (1.0 - percent) + sel.x() * percent;
	float y = def.y() * (1.0 - percent) + sel.y() * percent;
	return Vector2f(x, y);
}

static Vector4f mixVectors(const Vector4f& def, const Vector4f& sel, float percent)
{
	if (def == sel || percent == 0)
		return def;

	if (percent == 1)
		return sel;

	float x = def.x() * (1.0 - percent) + sel.x() * percent;
	float y = def.y() * (1.0 - percent) + sel.y() * percent;
	float z = def.z() * (1.0 - percent) + sel.z() * percent;
	float w = def.w() * (1.0 - percent) + sel.w() * percent;
	return Vector4f(x, y, z, w);
}

static float mixFloat(const float def, const float sel, float percent)
{
	if (def == sel || percent == 0)
		return def;

	if (percent == 1)
		return sel;

	return def * (1.0 - percent) + sel * percent;
}

void GridImageProperties::mixProperties(GridImageProperties& def, GridImageProperties& sel, float percent)
{
	if (!def.Loaded)
		return;

	using namespace Renderer;

	pos = mixVectors(def.pos, sel.pos, percent);
	size = mixVectors(def.size, sel.size, percent);
	origin = mixVectors(def.origin, sel.origin, percent);
	color = mixColors(def.color, sel.color, percent);
	colorEnd = mixColors(def.colorEnd, sel.colorEnd, percent);
	reflexion = mixVectors(def.reflexion, sel.reflexion, percent);
	roundCorners = mixFloat(def.roundCorners, sel.roundCorners, percent);

	customShader = percent >= 0.02f ? sel.customShader : def.customShader;
}

void GridTextProperties::mixProperties(GridTextProperties& def, GridTextProperties& sel, float percent)
{
	if (!def.Loaded)
		return;

	using namespace Renderer;

	pos = mixVectors(def.pos, sel.pos, percent);
	size = mixVectors(def.size, sel.size, percent);
	color = mixColors(def.color, sel.color, percent);
	backColor = mixColors(def.backColor, sel.backColor, percent);
	glowColor = mixColors(def.glowColor, sel.glowColor, percent);
	glowSize = mixFloat(def.glowSize, sel.glowSize, percent);
	fontSize = mixFloat(def.fontSize, sel.fontSize, percent);
	padding = mixVectors(def.padding, sel.padding, percent);
}

GridTileProperties& GridTileComponent::getCurrentProperties(bool mixValues)
{
	GridTileProperties& prop = mSelected ? mSelectedProperties : mDefaultProperties;

	if (mSelectedZoomPercent == 0.0f || mSelectedZoomPercent == 1.0f)
		if (!mSelected || (mVideo != nullptr && !mVideo->isPlaying()))
			return prop;

	if (mixValues)
	{
		mMixedProperties = prop;

		GridTileProperties* from = &mDefaultProperties;
		GridTileProperties* to = &mSelectedProperties;
		float pc = mSelectedZoomPercent;

		if (mSelected && mVideo != nullptr && mVideo->isPlaying())
		{
			if (!mVideo->isFading() || !ALLOWANIMATIONS)
				return mVideoPlayingProperties;

			from = &mSelectedProperties;
			to = &mVideoPlayingProperties;

			float t = mVideo->getFade() - 1;   // cubic ease in
			pc = Math::lerp(0, 1, t * t * t + 1);
		}

		mMixedProperties.Size = mixVectors(from->Size, to->Size, pc);
		mMixedProperties.Padding = mixVectors(from->Padding, to->Padding, pc);

		mMixedProperties.Label.mixProperties(from->Label, to->Label, pc);
		mMixedProperties.Image.mixProperties(from->Image, to->Image, pc);
		mMixedProperties.Marquee.mixProperties(from->Marquee, to->Marquee, pc);

		mMixedProperties.Favorite.mixProperties(from->Favorite, to->Favorite, pc);
		mMixedProperties.Cheevos.mixProperties(from->Cheevos, to->Cheevos, pc);
		mMixedProperties.ImageOverlay.mixProperties(from->ImageOverlay, to->ImageOverlay, pc);

		return mMixedProperties;
	}
	else if (mSelected && mVideo != nullptr && mVideo->isPlaying() && !mVideo->isFading())
		return mVideoPlayingProperties;

	return prop;
}

void GridTileComponent::onScreenSaverActivate()
{
	GuiComponent::onScreenSaverActivate();

	if (mVideo)
		mVideo->onScreenSaverActivate();
}

void GridTileComponent::onScreenSaverDeactivate()
{
	GuiComponent::onScreenSaverDeactivate();

	if (mVideo)
		mVideo->onScreenSaverDeactivate();
}

void GridTileComponent::forceMarquee(const std::string& path)
{
	if (mHasStandardMarquee)
	{
		setMarquee(path);
		return;
	}

	bool isMarqueeForced = !path.empty();

	if (isMarqueeForced)
	{
		if (mMarquee == nullptr)
		{
			createMarquee();

			mMarquee->setOrigin(0.5, 0.5);
			mMarquee->setPosition(0.5, 0.5);
			mMarquee->setSize(0.5, 0.5);
			mMarquee->setIsLinear(true);

			mDefaultProperties.Marquee = GridImageProperties();
			mDefaultProperties.Marquee.size = Vector2f(0.55f, 0.55f);
			mDefaultProperties.Marquee.Visible = true;
			mDefaultProperties.Marquee.Loaded = true;
			mSelectedProperties.Marquee = mDefaultProperties.Marquee;
			mSelectedProperties.Marquee.size = Vector2f(0.65f, 0.65f);
		}

		setMarquee(path);
	}
	else if (mMarquee != nullptr)
	{
		removeChild(mMarquee);
		delete mMarquee;
		mMarquee = nullptr;

		mCurrentMarquee = "";
	}
}

static void findGameMedia(GuiComponent* comp, GuiComponent*& media, float& area)
{
	if (!comp->isVisible())
		return;

	auto bindings = comp->getBindingExpressions();
	auto path = bindings.find("path");
	if (path != bindings.cend() && path->second.find("{game:") != std::string::npos)
	{
		auto image = dynamic_cast<ImageComponent*>(comp);
		auto video = dynamic_cast<VideoComponent*>(comp);
		if ((image != nullptr && image->hasImage()) || (video != nullptr && !video->getVideoPath().empty()))
		{
			auto size = VideoComponent::getShownMedia(comp)->getSize();
			if (size.x() * size.y() > area)
			{
				media = comp;
				area = size.x() * size.y();
			}
		}
	}

	for (unsigned int i = 0; i < comp->getChildCount(); i++)
		findGameMedia(comp->getChild(i), media, area);
}

GuiComponent* GridTileComponent::getLaunchMedia()
{
	if (!mHasItemTemplate)
		return mImage != nullptr && mImage->hasImage() ? mImage : nullptr;

	GuiComponent* media = nullptr;
	float area = 0;
	for (unsigned int i = 0; i < getChildCount(); i++)
		findGameMedia(getChild(i), media, area);

	return media;
}
