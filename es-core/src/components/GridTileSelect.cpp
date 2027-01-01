#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"
#include "es_rust_tile.h"
#include "es_rust_core_grid_image.h"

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
	const EsTileForceMarquee plan = es_tile_force_marquee(mHasStandardMarquee, path.empty(), mPictures[ES_TILE_MARQUEE] != nullptr);
	if (plan.action == ES_TILE_MARQUEE_REMOVE)
	{
		removePicture(ES_TILE_MARQUEE);
		mCurrentMarquee = "";
		return;
	}

	if (plan.createPicture)
	{
		const auto marquee = createPicture(ES_TILE_MARQUEE);
		marquee->setPosition(plan.position[0], plan.position[1]);
		marquee->setSize(plan.size[0], plan.size[1]);
		marquee->setIsLinear(plan.isLinear);

		for (const auto kind : { ES_TILE_DEFAULT, ES_TILE_SELECTED })
		{
			EsTilePictureLook& look = mOptions->looks[kind].pictures[ES_TILE_MARQUEE];
			look.isThere = true;
			look.size[0] = look.size[1] = kind == ES_TILE_SELECTED ? plan.selectedSize : plan.defaultSize;
		}
	}

	setMarquee(path);
}

GuiComponent* GridTileComponent::getLaunchMedia()
{
	if (!mOptions->hasTemplate)
	{
		const auto image = mPictures[ES_TILE_PICTURE];
		return image != nullptr && image->hasImage() ? image : nullptr;
	}

	const EsGameMediaHost host = {
		nullptr,
		[](void*, void* node) -> size_t
		{ return static_cast<GuiComponent*>(node)->getChildCount(); },
		[](void*, void* node, size_t index) -> void*
		{ return static_cast<GuiComponent*>(node)->getChild(index); },
		[](void*, void* node) -> bool
		{ return static_cast<GuiComponent*>(node)->isVisible(); },
		[](void*, void* node, void* out, EsAppend append) -> bool
		{
		    const auto& bindings = static_cast<GuiComponent*>(node)->getBindingExpressions();
		    const auto path = bindings.find("path");
		    if (path == bindings.cend())
			    return false;

		    append(out, reinterpret_cast<const uint8_t*>(path->second.data()), path->second.size());
		    return true;
		},
		[](void*, void* node) -> bool
		{
		    auto image = dynamic_cast<ImageComponent*>(static_cast<GuiComponent*>(node));
		    return image != nullptr && image->hasImage();
		},
		[](void*, void* node) -> bool
		{
		    auto video = dynamic_cast<VideoComponent*>(static_cast<GuiComponent*>(node));
		    return video != nullptr && !video->getVideoPath().empty();
		},
		[](void*, void* node, float out[2])
		{
		    const Vector2f size = VideoComponent::getShownMedia(static_cast<GuiComponent*>(node))->getSize();
		    out[0] = size.x();
		    out[1] = size.y();
		}
	};
	return static_cast<GuiComponent*>(es_tile_find_game_media(this, &host));
}
