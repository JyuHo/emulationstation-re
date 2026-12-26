#pragma once
#ifndef ES_CORE_COMPONENTS_IMAGE_COMPONENT_H
#define ES_CORE_COMPONENTS_IMAGE_COMPONENT_H

#include "renderers/Renderer.h"
#include "math/Vector2i.h"
#include "components/RustThemeComponent.h"
#include "ImageIO.h"
#include "resources/Font.h"

class TextureResource;
struct EsPictureOptions;
struct EsPictureLook;
struct EsWidgetVertex;
class MaxSizeInfo;

class IPlaylist
{
public:
	virtual ~IPlaylist() = default;
	virtual std::string getNextItem() = 0;
	virtual int getDelay() { return 10000; }
	virtual bool getRotateOnShow() { return false; }
};

// A picture, for the classes that are still in C++. Its place, its colors and its drawing are written in Rust:
// rust/es-utils/src/picture.rs. The loading of its texture is here
class ImageComponent : public RustThemeComponent
{
public:
	ImageComponent(Window* window, bool forceLoad = false, bool dynamic = true);
	~ImageComponent() override;

	std::string getThemeTypeName() override { return "image"; }

	std::string getValue() const override { return mPath.empty() ? mDefaultPath : mPath; }

	void setDefaultImage(const std::string& path);

	//Loads the image at the given filepath. Will tile if tile is true (retrieves texture as tiling, creates vertices accordingly).
	virtual void setImage(const std::string& path, bool tile = false, const MaxSizeInfo& maxSize = MaxSizeInfo::Empty, bool checkFileExists = true, bool allowMultiImagePlaylist = true);

	//Loads an image from memory.
	void setImage(const char* image, size_t length, bool tile = false);
	//Use an already existing texture.
	void setImage(const std::shared_ptr<TextureResource>& texture);

	void onSizeChanged() override;
	void onOpacityChanged() override;

	// Resize the image to fit this size. If one axis is zero, scale that axis to maintain aspect ratio.
	// If both are non-zero, potentially break the aspect ratio.  If both are zero, no resizing.
	// Can be set before or after an image is loaded.
	// setMaxSize() and setResize() are mutually exclusive.
	void setResize(float width, float height);
	inline void setResize(const Vector2f& size) { setResize(size.x(), size.y()); }

	// Resize the image to be as large as possible but fit within a box of this size.
	// Can be set before or after an image is loaded.
	// Never breaks the aspect ratio. setMaxSize() and setResize() are mutually exclusive.
	void setMaxSize(float width, float height);
	inline void setMaxSize(const Vector2f& size) { setMaxSize(size.x(), size.y()); }

	void setMinSize(float width, float height);
	inline void setMinSize(const Vector2f& size) { setMinSize(size.x(), size.y()); }

	Vector2f getRotationSize() const override;

	// Multiply all pixels in the image by this color when rendering.
	void setColorShift(unsigned int color);
	void setColorShiftEnd(unsigned int color);
	void setColorGradientHorizontal(bool horizontal);
	void setColor(unsigned int color) override { setColorShift(color); }

	void setFlipX(bool flip); // Mirror on the X axis.
	void setFlipY(bool flip); // Mirror on the Y axis.

	void setRotateByTargetSize(bool rotate);  // Flag indicating if rotation should be based on target size vs. actual size.

	// Returns the size of the current texture, or (0, 0) if none is loaded.  May be different than drawn size (use getSize() for that).
	Vector2i getTextureSize() const;

	Vector2f getSize() const override;
	void	 setSize(float w, float h) override;
	void	 setSize(const Vector2f& size) override { setSize(size.x(), size.y()); }

	bool hasImage();

	void render(const Transform4x4f& parentTrans) override;

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

	void setAllowFading(bool fade);
	void setMirroring(Vector2f mirror);

	std::shared_ptr<TextureResource> getTexture() { return mTexture; };

	const MaxSizeInfo getMaxSizeInfo();
	void setHorizontalAlignment(Alignment align);
	void setVerticalAlignment(Alignment align);

	float getRoundCorners();
	void setRoundCorners(float value);

	void onShow() override;
	void onHide() override;
	void update(int deltaTime) override;
	void onPaddingChanged() override;

	void setPlaylist(std::shared_ptr<IPlaylist> playList);

	std::string getImagePath() { return mPath; }
	bool isTiled();

	bool isLinear() { return mLinear; }
	void setIsLinear(bool value) { mLinear = value; }

	ThemeData::ThemeElement::Property getProperty(const std::string name) override;
	void setProperty(const std::string name, const ThemeData::ThemeElement::Property& value) override;
	void setTargetIsMax();
	bool getTargetIsMax();

	void setSaturation(float saturation);
	void setCustomShader(const Renderer::ShaderInfo& customShader);

	Vector2f getTargetSize() const;
	void setAlwaysDrawn();   // even if it is out of the screen

	bool bindTexture() override;

  protected:
	std::shared_ptr<TextureResource> mTexture;
	bool mTextureLoaded;

	std::shared_ptr<TextureResource> mLoadingTexture;
	bool mLoadingTextureLoaded;

	void	recalcLayout() override;

private:
  Vector2f getThemeScale();
  bool setSizeProperty(const std::string& name, const ThemeData::ThemeElement::Property& value);
  bool setPathProperty(const std::string& name, const ThemeData::ThemeElement::Property& value);
  void setTarget(float width, float height);
  void resizeTo(float width, float height, bool isMax, bool isMin);
  void updateVertices();
  void updateColors();
  void updateRoundCorners();
  bool watchTextureLoading();
  void drawPicture(const EsWidgetVertex* vertices, const EsPictureLook& look);
  void drawOutline(const float* transform, const float* area, bool isTarget);

  EsPictureOptions* mPicture;   // in Rust, as long as this is there

  std::string mDefaultPath;
  std::string mPath;

  bool mDynamic;
  bool mRotateByTargetSize;
  bool mSharedTexture;
  bool mLinear;

  Renderer::ShaderInfo mCustomShader;
  std::vector<Renderer::Vertex> mCut;   // what is seen of a picture with round corners
  std::vector<float> mCutPlace;

  std::shared_ptr<IPlaylist> mPlaylist;
  std::map<std::string, std::shared_ptr<TextureResource>> mPlaylistCache;
  float mPlaylistTimer;

protected:
  virtual void resize();
};

#endif // ES_CORE_COMPONENTS_IMAGE_COMPONENT_H
