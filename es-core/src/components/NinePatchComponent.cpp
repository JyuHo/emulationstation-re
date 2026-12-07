#include "components/NinePatchComponent.h"

#include "resources/TextureResource.h"
#include "Log.h"
#include "ThemeData.h"

// Themed nine-patch frame around menus and popups. The component owns the edge
// and center colors, the corner size and an optional post-process shader; the
// vertex layout is rebuilt by NinePatchComponentGeometry.cpp and drawn by
// NinePatchComponentRender.cpp. fitTo() positions the frame inside a padded
// rectangle so callers can size the content independently of the border.
NinePatchComponent::NinePatchComponent(Window* window, const std::string& path, unsigned int edgeColor, unsigned int centerColor)
    : GuiComponent(window),
      mVertices(NULL),   // NOLINT
      mCornerSize(16, 16), mEdgeColor(edgeColor),
      mCenterColor(centerColor), mCustomShaderIsPostProcess(false), mCustomShaderIsCacheable(true), mPostProcessTextureId(-1)
{
	mTextureLoaded = false;
	mTimer = 0;
	mAnimateTiming = 0;
	mAnimateColor = 0xFFFFFFFF;

	mPreviousSize = Vector2f(0, 0);
	setImagePath(path);
}

NinePatchComponent::~NinePatchComponent()
{
	if (mPostProcessTextureId != (unsigned int)-1)
	{
		Renderer::destroyTexture(mPostProcessTextureId);
		mPostProcessTextureId = -1;
	}

	if (mTexture != nullptr)
		mTexture->setRequired(false);

	if (mVertices != NULL)
		delete[] mVertices;
}

void NinePatchComponent::onOpacityChanged()
{
	updateColors();
}

void NinePatchComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mAnimateTiming > 0)
	{
		mTimer += deltaTime;
		if (mTimer >= 2 * mAnimateTiming)
			mTimer = 0;
	}
}

const Vector2f& NinePatchComponent::getCornerSize() const
{
	return mCornerSize;
}

void NinePatchComponent::setCornerSize(float sizeX, float sizeY)
{
	if (mCornerSize.x() == sizeX && mCornerSize.y() == sizeY)
		return;

	mCornerSize = Vector2f(sizeX, sizeY);
	buildVertices();
}

void NinePatchComponent::fitTo(Vector2f size, Vector3f position, Vector2f padding)
{
	size += padding;
	position[0] -= padding.x() / 2;
	position[1] -= padding.y() / 2;

	setSize(size + mCornerSize * 2);
	setPosition(position.x() + Math::lerp(-mCornerSize.x(), mCornerSize.x(), mOrigin.x()),
	    position.y() + Math::lerp(-mCornerSize.y(), mCornerSize.y(), mOrigin.y()));
}

void NinePatchComponent::setImagePath(const std::string& path, bool asyncLoading)
{
	if (mPath == path)
		return;

	mPath = path;

	if (mTexture != nullptr)
		mTexture->setRequired(false);

	auto prev = mTexture;
	mTexture = TextureResource::get(mPath, false, true, !asyncLoading);
	mTextureLoaded = mTexture != nullptr && mTexture->isLoaded();

	if (isShowing() && mTexture != nullptr)
		mTexture->setRequired(true);

	buildVertices();
}

void NinePatchComponent::setEdgeColor(unsigned int edgeColor)
{
	if (mEdgeColor == edgeColor)
		return;

	mEdgeColor = edgeColor;
	updateColors();
}

void NinePatchComponent::setCenterColor(unsigned int centerColor)
{
	if (mCenterColor == centerColor)
		return;

	mCenterColor = centerColor;
	updateColors();
}

void NinePatchComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "ninepatch");
	if (!elem)
		return;

	if (properties & PATH && elem->has("path"))
		setImagePath(elem->get<std::string>("path"));

	if (properties & COLOR)
	{
		if (elem->has("color"))
		{
			setCenterColor(elem->get<unsigned int>("color"));
			setEdgeColor(elem->get<unsigned int>("color"));
		}

		if (elem->has("centerColor"))
			setCenterColor(elem->get<unsigned int>("centerColor"));

		if (elem->has("edgeColor"))
			setEdgeColor(elem->get<unsigned int>("edgeColor"));
	}

	if (elem->has("cornerSize"))
		setCornerSize(elem->get<Vector2f>("cornerSize"));

	if (elem->has("animateColor"))
		setAnimateColor(elem->get<unsigned int>("animateColor"));

	if (elem->has("animateColorTime"))
		setAnimateTiming(elem->get<float>("animateColorTime"));

	if (elem->has("padding"))
	{
		Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

		auto padding = elem->get<Vector4f>("padding");
		if (abs(padding.x()) < 1 && abs(padding.y()) < 1 && abs(padding.z()) < 1 && abs(padding.w()) < 1)
			setPadding(padding * Vector4f(scale.x(), scale.y(), scale.x(), scale.y()));
		else
			setPadding(padding);   // Pixel size
	}
	//	setPadding(elem->get<Vector4f>("padding"));
}

void NinePatchComponent::onShow()
{
	GuiComponent::onShow();

	if (mTexture != nullptr)
		mTexture->setRequired(true);
}

void NinePatchComponent::onHide()
{
	GuiComponent::onHide();

	// Post-process textures are raw renderer objects rather than reloadable
	// TextureResources. Release the cache while the context is still valid so a
	// renderer/context restart cannot leave this component holding a stale name.
	if (mPostProcessTextureId != (unsigned int)-1)
	{
		Renderer::destroyTexture(mPostProcessTextureId);
		mPostProcessTextureId = (unsigned int)-1;
	}

	if (mTexture != nullptr)
		mTexture->setRequired(false);
}

ThemeData::ThemeElement::Property NinePatchComponent::getProperty(const std::string name)
{
	if (name == "color")
		return mCenterColor;

	if (name == "centerColor")
		return mCenterColor;

	if (name == "edgeColor")
		return mEdgeColor;

	if (name == "cornerSize")
		return mCornerSize;

	if (name == "animateColor")
		return mAnimateColor;

	if (name == "path")
		return mPath;

	return GuiComponent::getProperty(name);
}

void NinePatchComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (name == "color" && value.type == ThemeData::ThemeElement::Property::PropertyType::Int)
	{
		setCenterColor(value.i);
		setEdgeColor(value.i);
	}
	else if (name == "centerColor" && value.type == ThemeData::ThemeElement::Property::PropertyType::Int)
		setCenterColor(value.i);
	else if (name == "edgeColor" && value.type == ThemeData::ThemeElement::Property::PropertyType::Int)
		setEdgeColor(value.i);
	else if (name == "animateColor" && value.type == ThemeData::ThemeElement::Property::PropertyType::Int)
		setAnimateColor(value.i);
	else if (name == "cornerSize" && value.type == ThemeData::ThemeElement::Property::PropertyType::Pair)
		setCornerSize(value.v);
	else if (name == "path" && value.type == ThemeData::ThemeElement::Property::PropertyType::String)
		setImagePath(value.s);
	else
		GuiComponent::setProperty(name, value);
}

void NinePatchComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	if (mPreviousSize == mSize)
		return;

	mPreviousSize = mSize;
	buildVertices();
}

void NinePatchComponent::onPaddingChanged()
{
	buildVertices();
}

void NinePatchComponent::setPostProcessShader(const Renderer::ShaderInfo& shader, bool cacheable)
{
	mCustomShader = shader;
	mCustomShaderIsCacheable = cacheable;
	mCustomShaderIsPostProcess = true;
}
