#include "GuiComponent.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "anim/StoryboardAnimator.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

void GuiComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());   // getThemeTypeName()
	if (!elem)
		return;

	Vector2f screenScale = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector4f clientRectangle = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());
	Vector2f offset = Vector2f(clientRectangle.x(), clientRectangle.y());

	using namespace ThemeFlags;

	if (properties & POSITION && elem->has("pos"))
	{
		auto pos = mSourceBounds.xy() = elem->get<Vector2f>("pos");

		Vector2f denormalized = pos * scale + offset;
		setPosition(Vector3f(denormalized.x(), denormalized.y(), 0));
	}

	if (properties & POSITION && elem->has("x"))
	{
		auto x = mSourceBounds.x() = elem->get<float>("x");
		setPosition(Vector3f(x * scale.x() + offset.x(), mPosition.y(), 0));
	}

	if (properties & POSITION && elem->has("y"))
	{
		auto y = mSourceBounds.y() = elem->get<float>("y");
		setPosition(Vector3f(mPosition.x(), y * scale.y() + offset.y(), 0));
	}

	if (properties & ThemeFlags::SIZE && elem->has("size"))
	{
		auto sz = mSourceBounds.zw() = elem->get<Vector2f>("size");
		setSize(sz * scale);
	}

	if (properties & SIZE && elem->has("w"))
	{
		auto w = mSourceBounds.z() = elem->get<float>("w");
		setSize(Vector2f(w * scale.x(), mSize.y()));
	}

	if (properties & SIZE && elem->has("h"))
	{
		auto h = mSourceBounds.w() = elem->get<float>("h");
		setSize(Vector2f(mSize.x(), h * scale.y()));
	}

	if (elem->has("padding"))
	{
		auto padding = elem->get<Vector4f>("padding");
		if (abs(padding.x()) < 1 && abs(padding.y()) < 1 && abs(padding.z()) < 1 && abs(padding.w()) < 1)
			setPadding(padding * Vector4f(scale.x(), scale.y(), scale.x(), scale.y()));
		else
			setPadding(padding);   // Pixel size
	}

	// position + size also implies origin
	if ((properties & ORIGIN || (properties & POSITION && properties & ThemeFlags::SIZE)) && elem->has("origin"))
		setOrigin(elem->get<Vector2f>("origin"));

	if (properties & ThemeFlags::ROTATION)
	{
		if (elem->has("rotation"))
			setRotationDegrees(elem->get<float>("rotation"));

		if (elem->has("rotationOrigin"))
			setRotationOrigin(elem->get<Vector2f>("rotationOrigin"));

		if (elem->has("scale"))
			setScale(elem->get<float>("scale"));

		if (elem->has("scaleOrigin"))
			setScaleOrigin(elem->get<Vector2f>("scaleOrigin"));
	}

	if (properties & ThemeFlags::Z_INDEX && elem->has("zIndex"))
		setZIndex(elem->get<float>("zIndex"));
	else
		setZIndex(getDefaultZIndex());

	if (properties & ThemeFlags::VISIBLE)
		setVisible(!elem->has("visible") || elem->get<bool>("visible"));

	if (elem->has("opacity"))
		setOpacity((unsigned char)(elem->get<float>("opacity") * 255.0));

	if (properties & POSITION && elem->has("offset"))
	{
		Vector2f denormalized = elem->get<Vector2f>("offset") * screenScale;
		setScreenOffset(denormalized);
	}

	if (properties & POSITION && elem->has("offsetX"))
	{
		float denormalized = elem->get<float>("offsetX") * screenScale.x();
		setScreenOffset(Vector2f(denormalized, mScreenOffset.y()));
	}

	if (properties & POSITION && elem->has("offsetY"))
	{
		float denormalized = elem->get<float>("offsetY") * scale.y();
		setScreenOffset(Vector2f(mScreenOffset.x(), denormalized));
	}

	if (properties & POSITION && elem->has("clipRect"))
	{
		Vector4f val = elem->get<Vector4f>("clipRect") * Vector4f(screenScale.x(), screenScale.y(), screenScale.x(), screenScale.y());
		setClipRect(val);
	}
	else
		setClipRect(Vector4f());

	if (elem->has("clipChildren"))
		mClipChildren = elem->get<bool>("clipChildren");

	if (elem->has("onclick"))
		setClickAction(elem->get<std::string>("onclick"));
	else
		setClickAction("");

	for (const auto& prop : elem->properties)
		if (prop.second.type == ThemeData::ThemeElement::Property::PropertyType::String && Utils::String::endsWith(prop.first, "_binding"))
			mBindingExpressions[Utils::String::replace(prop.first, "_binding", "")] = prop.second.s;

	applyStoryboard(elem);
	loadThemedChildren(elem);

	mTransformDirty = true;
}
