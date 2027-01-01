// Grid tile component.
//
// Owns the background, label and main image of a grid tile, plus the optional
// marquee, video overlay and status badges. The constructors set up the child
// components and default properties; resize, rendering, theme parsing and
// selection behavior are split into companion files.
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
#include "es_rust_core_grid_image.h"
#include "utils/RustText.h"

#define VIDEODELAY 100

GridTileComponent::GridTileComponent(Window* window)
    : RustComponent(window), mLabel(window), mBackground(window), mOptions(es_tile_init(state())), mVideo(nullptr)
{
	mHasStandardMarquee = false;
	mImageLoaded = false;

	resetProperties();

	mLabel.setFont(Font::get(FONT_SIZE_SMALL));
	mLabel.setDefaultZIndex(10);

	addChild(&mBackground);
	createPicture(ES_TILE_PICTURE);
	addChild(&mLabel);

	setSelected(false);
	setVisible(true);
}

void GridTileComponent::resetProperties()
{
	const Vector2f size = getDefaultTileSize();
	es_tile_reset(state(), &size.x());

	for (auto& assets : mAssets)
		assets = GridTileAssets();

	mAssets[ES_TILE_DEFAULT].Background.centerColor = mAssets[ES_TILE_DEFAULT].Background.edgeColor = 0xAAAAEEFF;
}

void GridTileComponent::forceSize(Vector2f size, float selectedZoom)
{
	mSize = size;

	const float sizeIn[2] = { size.x(), size.y() };
	float selected[2];
	es_tile_force_size(sizeIn, selectedZoom, selected);
	std::copy_n(sizeIn, 2, mOptions->looks[ES_TILE_DEFAULT].size);
	std::copy_n(selected, 2, mOptions->looks[ES_TILE_SELECTED].size);
	std::copy_n(selected, 2, mOptions->looks[ES_TILE_VIDEO].size);
}

GridTileComponent::~GridTileComponent()
{
	for (auto& picture : mPictures)
	{
		delete picture;
		picture = nullptr;
	}

	delete mVideo;
	mVideo = nullptr;
}

EsComponent* GridTileComponent::rustTile()
{
	const bool isPlaying = mVideo != nullptr && mVideo->isPlaying();
	const EsTileVideo video = { mVideo != nullptr, isPlaying, isPlaying && mVideo->isFading(), isPlaying ? mVideo->getFade() : 0.0f, ALLOWANIMATIONS };
	es_tile_watch(state(), &video);
	return state();
}

std::shared_ptr<TextureResource> GridTileComponent::getTexture(bool marquee)
{
	const auto picture = mPictures[marquee ? ES_TILE_MARQUEE : ES_TILE_PICTURE];
	return picture != nullptr ? picture->getTexture() : nullptr;
}

Vector3f GridTileComponent::getLaunchTarget()
{
	auto media = getLaunchMedia();
	if (media == nullptr)
		return Vector3f(getCenter().x(), getCenter().y(), 0);

	Vector2f center = VideoComponent::getShownMedia(media)->getCenter();
	for (auto parent = media->getParent(); parent != nullptr && parent != this; parent = parent->getParent())
		center += parent->getPosition().v2() - parent->getSize() * parent->getOrigin();

	center += mPosition.v2() - mSize * mOrigin;
	return Vector3f(center.x(), center.y(), 0);
}

Vector2f GridTileComponent::getLaunchTargetSize()
{
	auto media = getLaunchMedia();
	if (media == nullptr)
		return getSize();

	return VideoComponent::getShownMedia(media)->getSize();
}

void GridTileComponent::updateBindings(IBindable* bindable)
{
	if (bindable != nullptr)
	{
		std::vector<IBindable*> bindables;

		IBindable* currentParent = bindable;

		auto childs = enumerateExtraChildrens();
		for (auto comp : childs)
		{
			auto id = comp->getTag();
			if (id.empty() || id == comp->getThemeTypeName())
				continue;

			IBindable* bindable = new ComponentBinding(comp, currentParent);
			bindables.push_back(bindable);

			currentParent = bindable;
		}

		GridTemplateBinding localBinding(this, Utils::String::trim(mLabel.getText()), currentParent);
		GuiComponent::updateBindings(&localBinding);

		for (auto bindable : bindables)
			delete bindable;
	}
	else
		GuiComponent::updateBindings(bindable);
}

bool GridTileComponent::hasFavoriteMedia()
{
	for (auto comp : enumerateExtraChildrens())
		for (const auto& xp : comp->getBindingExpressions())
			if (es_tile_favorite_binding(Utils::RustText::view(xp.second)))
				return true;

	return mPictures[ES_TILE_FAVORITE] != nullptr;
}
