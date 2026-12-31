#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"
#include "es_rust_tile.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

// Selected again: the components of the theme go on, or the video starts
void GridTileComponent::keepSelected(bool startsVideo)
{
	if (isSelected())
	{
		if (startsVideo)
			startVideo();
		return;
	}

	if (!mOptions->hasTemplate)
		return;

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

void GridTileComponent::setSelected(bool selected, bool allowAnimation, Vector3f* pPosition, bool force, bool startsVideo)
{
	if (isSelected() == selected && !force)
	{
		keepSelected(startsVideo);
		return;
	}

	if (isSelected() != selected)
		handleStoryBoard(selected);

	// A tile is selected at once when its background does not come from another one
	const bool slides = es_tile_slides(allowAnimation, isShowing(), ALLOWANIMATIONS, selected, pPosition != nullptr);
	es_tile_select(state(), selected, slides && selected ? &pPosition->x() : nullptr);

	if (mOptions->hasTemplate)
		return;

	cancelAnimation(3);

	if (!selected)
	{
		mBackground.setAnimateTiming(0);
		stopVideo();
	}

	if (!slides)
	{
		setSelectedZoom(selected ? 1.0f : 0.0f);
		if (selected && startsVideo)
			startVideo();
		resize();
		return;
	}

	if (!selected)
		setSelectedZoom(1);

	auto go = [this](float t)
	{
		if (es_tile_go(state(), t))
			resize();
	};
	setAnimation(new LambdaAnimation(go, 250), 0, [this, selected, startsVideo]
	    {
		setSelectedZoom(selected ? 1.0f : 0.0f);
		es_tile_select(state(), selected, nullptr);
		if (selected && startsVideo)
			startVideo(); }, false, 3);
}

void GridTileComponent::setSelectedZoom(float percent)
{
	if (es_tile_set_zoom(state(), percent))
		resize();
}

Vector3f GridTileComponent::getBackgroundPosition()
{
	return Vector3f(mBackground.getPosition().x() + mPosition.x(), mBackground.getPosition().y() + mPosition.y(), 0);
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

	if (path.empty())
	{
		removePicture(ES_TILE_MARQUEE);
		mCurrentMarquee = "";
		return;
	}

	if (mPictures[ES_TILE_MARQUEE] == nullptr)
	{
		const auto marquee = createPicture(ES_TILE_MARQUEE);
		marquee->setPosition(0.5, 0.5);
		marquee->setSize(0.5, 0.5);
		marquee->setIsLinear(true);

		for (const auto kind : { ES_TILE_DEFAULT, ES_TILE_SELECTED })
		{
			EsTilePictureLook& look = mOptions->looks[kind].pictures[ES_TILE_MARQUEE];
			look.isThere = true;
			look.size[0] = look.size[1] = kind == ES_TILE_SELECTED ? 0.65f : 0.55f;
		}
	}

	setMarquee(path);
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
	if (!mOptions->hasTemplate)
	{
		const auto image = mPictures[ES_TILE_PICTURE];
		return image != nullptr && image->hasImage() ? image : nullptr;
	}

	GuiComponent* media = nullptr;
	float area = 0;
	for (unsigned int i = 0; i < getChildCount(); i++)
		findGameMedia(getChild(i), media, area);

	return media;
}
