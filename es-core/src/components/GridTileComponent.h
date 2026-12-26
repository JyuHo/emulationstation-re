#pragma once
#ifndef ES_CORE_COMPONENTS_GRID_TILE_COMPONENT_H
#define ES_CORE_COMPONENTS_GRID_TILE_COMPONENT_H

#include "NinePatchComponent.h"
#include "RustComponent.h"
#include "ImageComponent.h"
#include "TextComponent.h"
#include "ThemeData.h"
#include "resources/TextureResource.h"
#include "renderers/Renderer.h"
#include "es_rust_tile.h"

class VideoComponent;

struct GridNinePatchProperties
{
  public:
	GridNinePatchProperties()
	{
		Loaded = false;
		Visible = false;

		edgeColor = centerColor = animateColor = 0xFFFFFFFF;
		cornerSize = Vector2f(16, 16);
		path = ":/frame.png";
		animateTime = 0;
		padding = Vector4f::Zero();
		mTexture = TextureResource::get(path, false, true);
	}

	void setImagePath(const std::string _path)
	{
		path = _path;
		mTexture = TextureResource::get(path, false, true);
	}

	bool applyTheme(const ThemeData::ThemeElement* elem);

	void updateNinePatchComponent(NinePatchComponent* ctl)
	{
		if (ctl == nullptr)
			return;

		ctl->setCenterColor(centerColor);
		ctl->setEdgeColor(edgeColor);
		ctl->setCornerSize(cornerSize);
		ctl->setAnimateTiming(animateTime);
		ctl->setAnimateColor(animateColor);
		ctl->setImagePath(path);
		ctl->setPadding(padding);
	}

	bool Loaded;
	bool Visible;

	Vector2f cornerSize;
	unsigned int centerColor;
	unsigned int edgeColor;
	std::string path;
	Vector4f padding;

	unsigned int animateColor;
	float animateTime;

	// Store texture to avoid unloading & flickering
	std::shared_ptr<TextureResource> mTexture;
};

// What a look of a tile has besides its numbers (EsTileLook)
struct GridTileAssets
{
	GridNinePatchProperties Background;
	std::string FontPath;
	Renderer::ShaderInfo Shaders[ES_TILE_PICTURES];
};

// Grid tile used by ImageGridComponent.
//
// A tile owns its background nine-patch, label and main image, and can
// optionally create a marquee, a video overlay, favorite/cheevos badges and
// a custom image overlay. Theme values are parsed into a look for each state
// (default, selected, video playing). Rust goes from one look to another and
// places the parts: rust/es-utils/src/tile_widget.rs. Rendering, theme and
// selection are implemented in the companion GridTile*.cpp files.
class GridTileComponent : public RustComponent
{
  public:
	GridTileComponent(Window* window);
	~GridTileComponent() override;

	std::string getThemeTypeName() override
	{
		return "gridtile";
	}

	void render(const Transform4x4f& parentTrans) override;

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	// Made this a static function because the ImageGridComponent need to know the default tile max size
	// to calculate the grid dimension before it instantiate the GridTileComponents
	static Vector2f getDefaultTileSize();
	Vector2f getSelectedTileSize() const;
	Vector2f getLargestSize() const;
	bool isSelected() const;

	void resetImages();

	void setLabel(const std::string& name);
	void setVideo(const std::string& path, float defaultDelay = -1.0);

	void setImage(const std::string& path, bool isDefaultImage = false);
	void setMarquee(const std::string& path);

	void setFavorite(bool favorite);
	void setCheevos(bool favorite);
	bool hasFavoriteMedia();

	void setSelected(bool selected, bool allowAnimation = true, Vector3f* pPosition = NULL, bool force = false, bool startsVideo = true);

	void forceSize(Vector2f size, float selectedZoom = 1.0);

	void renderBackground(const Transform4x4f& parentTrans);
	void renderContent(const Transform4x4f& parentTrans, bool renderBackground = false);

	bool shouldSplitRendering()
	{
		return isAnimationPlaying(3);
	};

	Vector3f getBackgroundPosition();

	void onShow() override;
	void onHide() override;
	void update(int deltaTime) override;
	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;

	bool isMinSizeTile();
	bool hasMarquee();
	void setIsDefaultImage(bool value = true)
	{
		mOptions->isDefaultPicture = value;
	}

	void forceMarquee(const std::string& path);

	std::shared_ptr<TextureResource> getTexture(bool marquee = false);

	Vector3f getLaunchTarget();
	Vector2f getLaunchTargetSize();

	void startVideo();

	void updateBindings(IBindable* bindable) override;
	bool hasItemTemplate()
	{
		return mOptions->hasTemplate;
	}

  private:
	GuiComponent* getLaunchMedia();

	void handleStoryBoard(bool activate);
	void resetProperties();
	void createVideo();
	ImageComponent* createPicture(EsTilePart part);   // or the one that is there
	void removePicture(EsTilePart part);
	void stopVideo();

	// The state that Rust keeps, once it knows the video
	EsComponent* rustTile();

	void resize();
	void applyLook(EsTilePart part, const EsTileCurrent& now);
	void placePicture(const EsTileCurrent& now);
	void placeLabel(const EsTileCurrent& now);
	void placeVideo(const EsTileCurrent& now);
	void placeBackground(const EsTileCurrent& now);
	void renderPictures(const Transform4x4f& trans);

	bool applyThemeItemTemplate(const std::shared_ptr<ThemeData>& theme, const std::string& view, const ThemeData::ThemeElement* grid);
	void applyThemeVideo(const std::shared_ptr<ThemeData>& theme, const std::string& view);
	void applyThemeImages(const std::shared_ptr<ThemeData>& theme, const std::string& view);
	void applyThemeImage(const std::shared_ptr<ThemeData>& theme, const std::string& view, EsTilePart part, const std::string& name);
	void applyThemeTextAndBackground(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties);
	void applyThemeToLook(const ThemeData::ThemeElement* elem, EsTileKind kind);
	bool applyThemeToPicture(const ThemeData::ThemeElement* elem, EsTileKind kind, EsTilePart part);
	bool applyThemeToLabel(const ThemeData::ThemeElement* elem, EsTileKind kind);

	TextComponent mLabel;

	NinePatchComponent mBackground;

	EsTileOptions* mOptions;   // the looks
	GridTileAssets mAssets[ES_TILE_KINDS];

	std::string mCurrentMarquee;
	std::string mCurrentPath;
	std::string mVideoPath;

	void setSelectedZoom(float percent);
	void keepSelected(bool startsVideo);

	VideoComponent* mVideo;
	ImageComponent* mPictures[ES_TILE_PICTURES] = {};

	bool mHasStandardMarquee;

	bool mImageLoaded;
};

#endif   // ES_CORE_COMPONENTS_GRID_TILE_COMPONENT_H
