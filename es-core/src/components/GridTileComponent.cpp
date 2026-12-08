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

#define VIDEODELAY 100

GridTileComponent::GridTileComponent(Window* window) : GuiComponent(window), mLabel(window), mBackground(window), mVideo(nullptr), mHasItemTemplate(false)
{
	mHasStandardMarquee = false;
	mSelectedZoomPercent = 1.0f;
	mAnimPosition = Vector3f(0, 0);
	mVideo = nullptr;
	mMarquee = nullptr;
	mFavorite = nullptr;
	mCheevos = nullptr;
	mImageOverlay = nullptr;
	mIsDefaultImage = false;
	mImageLoaded = false;

	mLabelMerged = false;

	resetProperties();

	mImage = new ImageComponent(mWindow);
	mImage->setOrigin(0.5f, 0.5f);

	mLabel.setFont(Font::get(FONT_SIZE_SMALL));
	mLabel.setDefaultZIndex(10);

	addChild(&mBackground);
	addChild(&(*mImage));
	addChild(&mLabel);

	setSelected(false);
	setVisible(true);
}

void GridTileComponent::resetProperties()
{
	mDefaultProperties.Size = getDefaultTileSize();
	mDefaultProperties.Padding = Vector4f(16.0f, 16.0f, 16.0f, 16.0f);

	mSelectedProperties.Size = getSelectedTileSize();
	mSelectedProperties.Padding = mDefaultProperties.Padding;

	mDefaultProperties.Label = mSelectedProperties.Label = GridTextProperties();
	mDefaultProperties.Image = mSelectedProperties.Image = GridImageProperties();
	mDefaultProperties.Marquee = mSelectedProperties.Marquee = GridImageProperties();
	mDefaultProperties.Favorite = mSelectedProperties.Favorite = GridImageProperties();
	mDefaultProperties.Cheevos = mSelectedProperties.Cheevos = GridImageProperties();
	mDefaultProperties.Background = mSelectedProperties.Background = GridNinePatchProperties();

	mDefaultProperties.Background.centerColor = mDefaultProperties.Background.edgeColor = 0xAAAAEEFF;
	mDefaultProperties.Image.color = mDefaultProperties.Image.colorEnd = 0xFFFFFFDD;

	mVideoPlayingProperties = mSelectedProperties;
}

void GridTileComponent::forceSize(Vector2f size, float selectedZoom)
{
	mSize = size;
	mDefaultProperties.Size = size;
	mSelectedProperties.Size = size * selectedZoom;
	mVideoPlayingProperties.Size = mSelectedProperties.Size;
}

GridTileComponent::~GridTileComponent()
{
	if (mImage != nullptr)
		delete mImage;

	if (mImageOverlay != nullptr)
		delete mImageOverlay;

	if (mFavorite != nullptr)
		delete mFavorite;

	if (mCheevos != nullptr)
		delete mCheevos;

	if (mMarquee != nullptr)
		delete mMarquee;

	if (mVideo != nullptr)
		delete mVideo;

	mFavorite = nullptr;
	mCheevos = nullptr;
	mMarquee = nullptr;
	mImage = nullptr;
	mVideo = nullptr;
	mImageOverlay = nullptr;
}

std::shared_ptr<TextureResource> GridTileComponent::getTexture(bool marquee)
{
	if (marquee && mMarquee != nullptr)
		return mMarquee->getTexture();
	else if (!marquee && mImage != nullptr)
		return mImage->getTexture();

	return nullptr;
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
			if (xp.second == "{game:favorite}")
				return true;

	return mFavorite != nullptr;
}
