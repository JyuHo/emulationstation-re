#pragma once
#ifndef ES_CORE_COMPONENTS_NINE_PATCH_COMPONENT_H
#define ES_CORE_COMPONENTS_NINE_PATCH_COMPONENT_H

#include "components/RustThemeComponent.h"

class TextureResource;

// The frame of a window or a button, whose corners keep their size, for the classes that are still in C++. It is
// written in Rust: rust/es-utils/src/frame_widget.rs. Its picture and what a shader does behind it are here
class NinePatchComponent : public RustThemeComponent
{
  public:
	explicit NinePatchComponent(Window* window, const std::string& path = "", unsigned int edgeColor = 0xFFFFFFFF, unsigned int centerColor = 0xFFFFFFFF);
	~NinePatchComponent() override;

	std::string getThemeTypeName() override { return "ninepatch"; }

	void render(const Transform4x4f& parentTrans) override;

	void fitTo(const Vector2f& size, const Vector3f& position = Vector3f::Zero(), const Vector2f& padding = Vector2f::Zero());

	void setImagePath(const std::string& path, bool asyncLoading = true);
	void setEdgeColor(unsigned int edgeColor);
	void setCenterColor(unsigned int centerColor);
	Vector2f getCornerSize() const;
	void setCornerSize(const Vector2f& size);
	void setCornerSize(float sizeX, float sizeY)
	{
		setCornerSize(Vector2f(sizeX, sizeY));
	}
	void setAnimateColor(unsigned int color);
	void setAnimateTiming(float timing);
	void setPostProcessShader(const Renderer::ShaderInfo& shader, bool cacheable = true);

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;
	ThemeData::ThemeElement::Property getProperty(const std::string name) override;
	void setProperty(const std::string name, const ThemeData::ThemeElement::Property& value) override;

	void onSizeChanged() override;
	void onOpacityChanged() override;
	void onPaddingChanged() override;
	void onShow() override;
	void onHide() override;

	bool bindTexture(int number) override;
	void changeBehind(const Transform4x4f& place) override;
	std::shared_ptr<TextureResource> getTexture()
	{
		return mTexture;
	}

  private:
	static constexpr unsigned int NO_TEXTURE = static_cast<unsigned int>(-1);

	void updateTexture();
	void forgetBehind();   // what the shader made is not right any more

	std::string mPath;
	std::shared_ptr<TextureResource> mTexture;
	bool mTextureLoaded = false;
	Vector2f mPreviousSize;

	Renderer::ShaderInfo mBehindShader;
	bool mIsBehindKept = true;
	unsigned int mBehindTextureId = NO_TEXTURE;
};

#endif   // ES_CORE_COMPONENTS_NINE_PATCH_COMPONENT_H
