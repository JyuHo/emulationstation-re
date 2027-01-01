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

// Takes a picture to its look. The logo keeps its shape
void GridTileComponent::applyLook(EsTilePart part, const EsTileCurrent& now)
{
	const auto image = mPictures[part];
	const EsTilePictureLook& look = now.look.pictures[part];
	if (image == nullptr || !look.isThere)
		return;

	const EsTilePlaces& places = now.places;
	const Vector2f size(look.size[0] * places.size[0], look.size[1] * places.size[1]);
	image->setPosition(places.place[0] + look.place[0] * places.size[0], places.place[1] + look.place[1] * places.size[1]);

	if (part != ES_TILE_MARQUEE && look.fit == ES_TILE_STRETCH)
		image->setSize(size.x(), size.y());
	else if (look.fit == ES_TILE_COVER)
		image->setMinSize(size);
	else
		image->setMaxSize(size);

	image->setOrigin(Vector2f(look.origin[0], look.origin[1]));
	image->setColorShift(look.color);
	image->setColorShiftEnd(look.colorEnd);
	image->setMirroring(Vector2f(look.reflection[0], look.reflection[1]));
	image->setRoundCorners(look.roundCorners);
	image->setCustomShader(mAssets[now.shaders[part]].Shaders[part]);
}

void GridTileComponent::placePicture(const EsTileCurrent& now)
{
	const auto image = mPictures[ES_TILE_PICTURE];
	const EsTilePictureLook& look = now.look.pictures[ES_TILE_PICTURE];
	const Vector2f place(now.places.place[0], now.places.place[1]);
	const Vector2f size(now.places.size[0], now.places.size[1]);
	const bool isDefault = mOptions->isDefaultPicture;

	if (look.isThere)
	{
		applyLook(ES_TILE_PICTURE, now);

		if (isDefault)
			image->setRoundCorners(0);
		if (isDefault && look.fit != ES_TILE_INSIDE)
			image->setMaxSize(size);
	}
	else
	{
		// Retrocompatibility : imagegrid.image is not defined
		const float placeIn[2] = { place.x(), place.y() };
		const float sizeIn[2] = { size.x(), size.y() };
		const EsTileLegacyPicture legacy = es_tile_legacy_picture(placeIn, sizeIn, static_cast<uint8_t>(look.fit), isDefault);
		image->setOrigin(legacy.origin[0], legacy.origin[1]);
		image->setPosition(legacy.position[0], legacy.position[1]);
		image->setColorShift(look.color);
		image->setMirroring(Vector2f(look.reflection[0], look.reflection[1]));

		if (legacy.mode == ES_TILE_LEGACY_MIN)
			image->setMinSize(legacy.size[0], legacy.size[1]);
		else if (legacy.mode == ES_TILE_LEGACY_RESIZE)
			image->setSize(legacy.size[0], legacy.size[1]);
		else
			image->setMaxSize(legacy.size[0], legacy.size[1]);
	}

	// The other parts follow the size that the picture has found, unless the overlay is under it
	const auto overlay = mPictures[ES_TILE_OVERLAY];
	const bool isOverlayUnder = overlay != nullptr && overlay->hasImage() && overlay->isVisible() && overlay->getZIndex() < image->getZIndex();
	if (look.fit == ES_TILE_INSIDE && !isOverlayUnder)
	{
		const Vector2f found = image->getSize();
		const float area[4] = { image->getPosition().x() - found.x() * image->getOrigin().x(), image->getPosition().y() - found.y() * image->getOrigin().y(), found.x(), found.y() };
		es_tile_set_picture(state(), area);
	}
}

void GridTileComponent::placeLabel(const EsTileCurrent& now)
{
	const EsTileLabelLook& look = now.look.label;
	mLabel.setVisible(es_tile_label_shown(!mLabel.getText().empty(), look.isVisible, mOptions->isDefaultPicture));

	const auto image = mPictures[ES_TILE_PICTURE];
	const float picture[4] = { image->getPosition().x(), image->getPosition().y(), image->getSize().x(), image->getSize().y() };
	float area[4];
	if (!es_tile_label(state(), picture, area))
		return;

	mLabel.setPosition(area[0], area[1]);
	mLabel.setSize(area[2], area[3]);

	if (!look.isVisible)
	{
		mLabel.setColor(0xFFFFFFFF);
		mLabel.setGlowColor(0x00000010);
		mLabel.setGlowSize(2);
		mLabel.setOpacity(255);
		return;
	}

	mLabel.setColor(look.color);
	mLabel.setBackgroundColor(look.backColor);
	mLabel.setGlowColor(look.glowColor);
	mLabel.setGlowSize(look.glowSize);
	mLabel.setAutoScroll(look.autoScroll);
	mLabel.setFont(mAssets[now.kind].FontPath, es_tile_label_font_size(look.fontSize, Renderer::getScreenWidth(), Renderer::getScreenHeight()));
}

void GridTileComponent::placeVideo(const EsTileCurrent& now)
{
	if (mVideo == nullptr || !mVideo->isPlaying())
		return;

	float area[4];
	es_tile_video(state(), area);
	mVideo->setOrigin(0.5f, 0.5f);
	mVideo->setPosition(area[0], area[1]);

	if (now.look.pictures[ES_TILE_PICTURE].fit == ES_TILE_STRETCH)
		mVideo->setSize(area[2], area[3]);
	else
	{
		mVideo->setMinSize(area[2], area[3]);
		mVideo->setRoundCorners(mPictures[ES_TILE_PICTURE]->getRoundCorners());
	}
}

void GridTileComponent::placeBackground(const EsTileCurrent& now)
{
	const bool hasPicture = mPictures[ES_TILE_PICTURE]->getSize() != Vector2f(0, 0);
	float area[4];
	const uint8_t opacity = es_tile_background(state(), hasPicture, area);

	mBackground.setPosition(area[0], area[1]);
	mBackground.setSize(area[2], area[3]);
	mAssets[now.kind].Background.updateNinePatchComponent(&mBackground);
	mBackground.setOpacity(opacity);
}

void GridTileComponent::resize()
{
	if (mOptions->hasTemplate || mPictures[ES_TILE_PICTURE] == nullptr)
		return;

	EsTileCurrent now = *es_tile_update(rustTile());

	const Vector2f size(now.look.size[0], now.look.size[1]);
	if (mSize != size)
		setSize(size);

	placePicture(now);
	now.places = *es_tile_places(state());

	placeLabel(now);
	for (const auto part : { ES_TILE_FAVORITE, ES_TILE_CHEEVOS, ES_TILE_MARQUEE, ES_TILE_OVERLAY })
		applyLook(part, now);
	placeVideo(now);
	placeBackground(now);
}
