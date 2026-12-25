#include "components/RatingComponent.h"
#include "es_rust.h"

#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"
#include "Settings.h"

// Star rating widget. Both the filled and unfilled star strips are drawn from
// two textured quads: updateVertices() sizes the filled quad to mValue stars
// and aligns the pair inside the padded bounds. Textures are loaded lazily so a
// theme without ratings does not pay for an SVG rasterization.
RatingComponent::RatingComponent(Window* window) : GuiComponent(window), mColorShift(0xFFFFFFFF), mUnfilledColor(0xFFFFFFFF)
{
	mHorizontalAlignment = ALIGN_LEFT;
	mValue = 0.5f;
	mSize = Vector2f(64 * NUM_RATING_STARS, 64);

	updateVertices();
}

void RatingComponent::setValue(const std::string& value)
{
	float newValue = Math::clamp(0.0f, 1.0f, Utils::String::toFloat(value));
	if (mValue == newValue)
		return;

	mValue = newValue;
	updateVertices();
}

std::string RatingComponent::getValue() const
{
	// do not use std::to_string here as it will use the current locale
	// and that sometimes encodes decimals as commas
	std::stringstream ss;
	ss << mValue;
	return ss.str();
}

void RatingComponent::onOpacityChanged()
{
	updateColors();
}

void RatingComponent::setColorShift(unsigned int color)
{
	if (mColorShift == color)
		return;

	mColorShift = color;
	updateColors();
}

void RatingComponent::setUnfilledColor(unsigned int color)
{
	if (mUnfilledColor == color)
		return;

	mUnfilledColor = color;
	updateColors();
}

void RatingComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	es_rating_size(&mSize.x(), &mPadding.x());

	if (mSize.y() > 0)
	{
		size_t heightPx = (size_t)Math::round(mSize.y());
		if (mFilledTexture)
			mFilledTexture->rasterizeAt(heightPx, heightPx);
		if (mUnfilledTexture)
			mUnfilledTexture->rasterizeAt(heightPx, heightPx);
	}

	updateVertices();
}

void RatingComponent::onPaddingChanged()
{
	GuiComponent::onPaddingChanged();
	updateVertices();
}

void RatingComponent::updateVertices()
{
	EsImageCorner corners[8];
	es_rating_corners(&mSize.x(), &mPadding.x(), mValue, mHorizontalAlignment == ALIGN_RIGHT, corners);
	for (int i = 0; i < 8; ++i)
		mVertices[i] = { { corners[i].place[0], corners[i].place[1] }, { corners[i].texture[0], corners[i].texture[1] }, 0 };

	updateColors();
}

void RatingComponent::updateColors()
{
	float opacity = getOpacity() / 255.0;

	const unsigned int color = Renderer::convertColor(es_color_fade(mColorShift, opacity));
	for (int i = 0; i < 4; i++)
		mVertices[i].col = color;

	const unsigned int unFilledColor = Renderer::convertColor(es_color_fade(mUnfilledColor, opacity));
	for (int i = 4; i < 8; i++)
		mVertices[i].col = unFilledColor;
}

void RatingComponent::render(const Transform4x4f& parentTrans)
{
	// Textures are created on first render because ThemeData is not available
	// during construction in every caller.
	if (mFilledTexture == nullptr)
		mFilledTexture = TextureResource::get(":/star_filled.svg", true, true);

	if (mUnfilledTexture == nullptr)
		mUnfilledTexture = TextureResource::get(":/star_unfilled.svg", true, true);

	if (!isVisible() || mFilledTexture == nullptr || mUnfilledTexture == nullptr)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (mRotation == 0 && trans.r0().y() == 0 && !Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::setMatrix(trans);

	if (Settings::DebugImage())
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFFFF0033, 0xFFFF0033);

	if (mUnfilledTexture->bind())
	{
		Renderer::drawTriangleStrips(&mVertices[4], 4);
		Renderer::bindTexture(0);
	}

	if (mFilledTexture->bind())
	{
		Renderer::drawTriangleStrips(&mVertices[0], 4);
		Renderer::bindTexture(0);
	}

	renderChildren(trans);
}

bool RatingComponent::input(InputConfig* config, Input input)
{
	if (config->isMappedTo(BUTTON_OK, input) && input.value != 0)
	{
		mValue = es_rating_next(mValue);
		updateVertices();
	}

	return GuiComponent::input(config, input);
}

void RatingComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "rating");
	if (!elem)
		return;

	bool imgChanged = false;

	if (properties & PATH && elem->has("filledPath"))
	{
		mFilledTexture = TextureResource::get(elem->get<std::string>("filledPath"), true, true);
		imgChanged = true;
	}

	if (properties & PATH && elem->has("unfilledPath"))
	{
		mUnfilledTexture = TextureResource::get(elem->get<std::string>("unfilledPath"), true, true);
		imgChanged = true;
	}

	if (properties & COLOR)
	{
		if (elem->has("color"))
			setColorShift(elem->get<unsigned int>("color"));

		if (elem->has("unfilledColor"))
			setUnfilledColor(elem->get<unsigned int>("unfilledColor"));
		else
			setUnfilledColor(mColorShift);
	}

	if (properties & ALIGNMENT && elem->has("horizontalAlignment"))
	{
		std::string str = elem->get<std::string>("horizontalAlignment");
		if (str == "left")
			setHorizontalAlignment(ALIGN_LEFT);
		else if (str == "right")
			setHorizontalAlignment(ALIGN_RIGHT);
		else
			setHorizontalAlignment(ALIGN_CENTER);
	}

	if (elem->has("value"))
	{
		mValue = Math::clamp(0.0f, 1.0f, elem->get<float>("value"));
		updateVertices();
	}

	if (imgChanged)
		onSizeChanged();
}

std::vector<HelpPrompt> RatingComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_OK, "add star"));
	return prompts;
}

void RatingComponent::setHorizontalAlignment(Alignment align)
{
	if (mHorizontalAlignment == align)
		return;

	mHorizontalAlignment = align;
	updateVertices();
}

ThemeData::ThemeElement::Property RatingComponent::getProperty(const std::string name)
{
	if (name == "value")
		return mValue;

	return GuiComponent::getProperty(name);
}

void RatingComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (name == "value" && value.type == ThemeData::ThemeElement::Property::PropertyType::Float)
	{
		mValue = Math::clamp(0.0f, 1.0f, value.f);
		updateVertices();
	}
	else
		GuiComponent::setProperty(name, value);
}