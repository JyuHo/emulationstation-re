#include "components/RectangleComponent.h"
#include "utils/StringUtil.h"
#include "resources/TextureResource.h"

#include <map>
#include <string>

namespace
{
	std::map<std::string, std::string> borderShaderParameters(float borderSize, unsigned int borderColor,
	    float roundCorners, float innerShadowSize, unsigned int innerShadowColor, float outerShadowSize,
	    unsigned int outerShadowColor)
	{
		return {
			{ "borderSize", std::to_string(borderSize) },
			{ "borderColor", Utils::String::toHexString(borderColor) },
			{ "cornerRadius", std::to_string(roundCorners) },
			{ "innerShadowSize", std::to_string(innerShadowSize) },
			{ "innerShadowColor", Utils::String::toHexString(innerShadowColor) },
			{ "outerShadowSize", std::to_string(outerShadowSize) },
			{ "outerShadowColor", Utils::String::toHexString(outerShadowColor) },
			{ "bilinearFiltering", "false" }
		};
	}
}   // namespace

RectangleComponent::RectangleComponent(Window* window)
    : GuiComponent(window),
      mColor(0), mColorEnd(0), mBorderColor(0), mInnerShadowColor(0), mOuterShadowColor(0),
      mBorderSize(1.0f), mRoundCorners(0.0f), mInnerShadowSize(0.0f), mOuterShadowSize(0.0f),
      mGradient(false), mGradientHorizontal(false)
{
	mCustomShader.path = ":/shaders/border.glsl";
	mCustomShader.parameters = borderShaderParameters(mBorderSize, mBorderColor, mRoundCorners, mInnerShadowSize,
	    mInnerShadowColor, mOuterShadowSize, mOuterShadowColor);
}

RectangleComponent::~RectangleComponent()
{
}

void RectangleComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	// Don't use soft clip if rotation applied : let renderer do the work
	if (mRotation == 0 && trans.r0().y() == 0)
	{
		auto rect = Renderer::getScreenRect(trans, mSize);
		if (!Renderer::isVisibleOnScreen(rect))
			return;
	}

	Renderer::setMatrix(trans);

	const bool hasFill = (mColor & 0xFFu) != 0u;
	const bool hasBorder = mBorderSize > 0.0f && (mBorderColor & 0xFFu) != 0u;
	const bool useShader = Renderer::supportShaders() && !mCustomShader.path.empty() &&
	    (mRoundCorners != 0.0f || mInnerShadowSize > 0.0f || mOuterShadowSize > 0.0f ||
	        mGradient || hasBorder);

	if (!hasFill && !hasBorder)
	{
		GuiComponent::renderChildren(trans);
		return;
	}

	if (useShader)
	{
		if (mWhiteTexture == nullptr)
			mWhiteTexture = TextureResource::get(":/white.png");

		if (mWhiteTexture != nullptr && mWhiteTexture->bind())
		{
			const float outerPx = mOuterShadowSize < 1.0f ? mSize.y() * mOuterShadowSize : mOuterShadowSize;
			const float borderPx = mBorderSize < 1.0f ? mSize.y() * mBorderSize : mBorderSize;
			const float expand = Math::max(0.0f, outerPx + (mBorderSize > 0.0f ? borderPx : 0.0f));

			const unsigned int topColor = Renderer::convertColor(mColor);
			const unsigned int bottomColor = Renderer::convertColor(mGradient ? mColorEnd : mColor);

			Renderer::Vertex vertices[4];
			vertices[0] = { { -expand, -expand }, { 0.0f, 0.0f }, topColor };
			vertices[1] = { { -expand, mSize.y() + expand }, { 0.0f, 1.0f }, bottomColor };
			vertices[2] = { { mSize.x() + expand, -expand }, { 1.0f, 0.0f }, topColor };
			vertices[3] = { { mSize.x() + expand, mSize.y() + expand }, { 1.0f, 1.0f }, bottomColor };

			if (mGradient && mGradientHorizontal)
			{
				vertices[0].col = vertices[1].col = topColor;
				vertices[2].col = vertices[3].col = bottomColor;
			}

			vertices[0].customShader = &mCustomShader;
			Renderer::drawTriangleStrips(&vertices[0], 4);
			vertices[0].customShader = nullptr;
		}

		GuiComponent::renderChildren(trans);
		return;
	}

	float borderPadding = mRoundCorners != 0.0f ? (mBorderSize + 1.0f) / 2.0f : 0.0f;

	if (mColor != 0)
	{
		Renderer::setMatrix(trans);
		Renderer::drawSolidRectangle(borderPadding, borderPadding, mSize.x() - 2.0f * borderPadding, mSize.y() - 2.0f * borderPadding, mColor, 0, mBorderSize, mRoundCorners);
	}

	GuiComponent::renderChildren(trans);

	if (mBorderSize != 0 && mBorderColor != 0)
	{
		Renderer::setMatrix(trans);
		Renderer::drawSolidRectangle(borderPadding, borderPadding, mSize.x() - 2.0f * borderPadding, mSize.y() - 2.0f * borderPadding, 0, mBorderColor, mBorderSize, mRoundCorners);
	}
}

void RectangleComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	if (elem->has("color"))
		mColor = elem->get<unsigned int>("color");

	if (elem->has("colorEnd"))
	{
		mColorEnd = elem->get<unsigned int>("colorEnd");
		mGradient = true;
	}

	if (elem->has("gradientType"))
	{
		mGradient = true;
		mGradientHorizontal = elem->get<std::string>("gradientType") == "horizontal";
	}

	if (elem->has("borderColor"))
		mBorderColor = elem->get<unsigned int>("borderColor");

	if (elem->has("borderSize"))
		mBorderSize = elem->get<float>("borderSize");

	if (elem->has("roundCorners"))
		mRoundCorners = elem->get<float>("roundCorners");

	if (elem->has("innerShadowSize"))
		mInnerShadowSize = elem->get<float>("innerShadowSize");

	if (elem->has("innerShadowColor"))
		mInnerShadowColor = elem->get<unsigned int>("innerShadowColor");

	if (elem->has("outerShadowSize"))
		mOuterShadowSize = elem->get<float>("outerShadowSize");

	if (elem->has("outerShadowColor"))
		mOuterShadowColor = elem->get<unsigned int>("outerShadowColor");

	GuiComponent::applyTheme(theme, view, element, properties);
	mCustomShader.parameters = borderShaderParameters(mBorderSize, mBorderColor, mRoundCorners, mInnerShadowSize,
	    mInnerShadowColor, mOuterShadowSize, mOuterShadowColor);
}

ThemeData::ThemeElement::Property RectangleComponent::getProperty(const std::string name)
{
	if (name == "color")
		return mColor;

	if (name == "borderColor")
		return mBorderColor;

	if (name == "borderSize")
		return mBorderSize;

	if (name == "roundCorners")
		return mRoundCorners;

	if (name == "colorEnd")
		return mColorEnd;

	if (name == "innerShadowSize")
		return mInnerShadowSize;

	if (name == "innerShadowColor")
		return mInnerShadowColor;

	if (name == "outerShadowSize")
		return mOuterShadowSize;

	if (name == "outerShadowColor")
		return mOuterShadowColor;

	return GuiComponent::getProperty(name);
}

void RectangleComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "color")
		mColor = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "borderColor")
		mBorderColor = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "borderSize")
		mBorderSize = value.f;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "roundCorners")
		mRoundCorners = value.f;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "gradientType")
	{
		mGradient = true;
		mGradientHorizontal = value.s == "horizontal";
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "colorEnd")
		mColorEnd = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "innerShadowSize")
		mInnerShadowSize = value.f;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "innerShadowColor")
		mInnerShadowColor = value.i;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "outerShadowSize")
		mOuterShadowSize = value.f;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "outerShadowColor")
		mOuterShadowColor = value.i;
	else
		GuiComponent::setProperty(name, value);

	mCustomShader.parameters = borderShaderParameters(mBorderSize, mBorderColor, mRoundCorners, mInnerShadowSize,
	    mInnerShadowColor, mOuterShadowSize, mOuterShadowColor);
}
