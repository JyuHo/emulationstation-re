#include "GuiComponent.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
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
		Vector2f denormalized;
		es_components_theme_pos(&pos.x(), &offset.x(), &scale.x(), &denormalized.x());
		setPosition(Vector3f(denormalized.x(), denormalized.y(), 0));
	}

	if (properties & POSITION && elem->has("x"))
	{
		auto x = mSourceBounds.x() = elem->get<float>("x");
		setPosition(Vector3f(es_components_theme_axis(x, offset.x(), scale.x()), mPosition.y(), 0));
	}

	if (properties & POSITION && elem->has("y"))
	{
		auto y = mSourceBounds.y() = elem->get<float>("y");
		setPosition(Vector3f(mPosition.x(), es_components_theme_axis(y, offset.y(), scale.y()), 0));
	}

	if (properties & ThemeFlags::SIZE && elem->has("size"))
	{
		auto sz = mSourceBounds.zw() = elem->get<Vector2f>("size");
		Vector2f scaled;
		es_components_theme_scaled_pair(&sz.x(), &scale.x(), &scaled.x());
		setSize(scaled);
	}

	if (properties & SIZE && elem->has("w"))
	{
		auto w = mSourceBounds.z() = elem->get<float>("w");
		setSize(Vector2f(es_components_theme_scaled(w, scale.x()), mSize.y()));
	}

	if (properties & SIZE && elem->has("h"))
	{
		auto h = mSourceBounds.w() = elem->get<float>("h");
		setSize(Vector2f(mSize.x(), es_components_theme_scaled(h, scale.y())));
	}

	if (elem->has("padding"))
	{
		Vector4f padding = elem->get<Vector4f>("padding");
		Vector4f normalized;
		es_components_theme_padding(&padding.x(), &scale.x(), &normalized.x());
		setPadding(normalized);
	}

	// position + size also implies origin
	if (es_components_theme_origin_applies(properties, elem->has("origin")))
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

	const bool hasZIndex = elem->has("zIndex");
	const float zIndex = hasZIndex ? elem->get<float>("zIndex") : 0.0f;
	setZIndex(es_components_theme_z_index(properties, hasZIndex, zIndex, getDefaultZIndex()));

	const bool hasVisible = elem->has("visible");
	setVisible(es_components_theme_visible(properties, hasVisible, hasVisible ? elem->get<bool>("visible") : false, isVisible()));

	if (elem->has("opacity"))
		setOpacity(es_components_theme_opacity(elem->get<float>("opacity")));

	if (properties & POSITION && elem->has("offset"))
	{
		auto value = elem->get<Vector2f>("offset");
		Vector2f denormalized;
		es_components_theme_scaled_pair(&value.x(), &screenScale.x(), &denormalized.x());
		setScreenOffset(denormalized);
	}

	if (properties & POSITION && elem->has("offsetX"))
	{
		const float value = elem->get<float>("offsetX");
		setScreenOffset(Vector2f(es_components_theme_scaled(value, screenScale.x()), mScreenOffset.y()));
	}

	if (properties & POSITION && elem->has("offsetY"))
	{
		const float value = elem->get<float>("offsetY");
		setScreenOffset(Vector2f(mScreenOffset.x(), es_components_theme_scaled(value, scale.y())));
	}

	const bool hasClipRect = elem->has("clipRect");
	float clipIn[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	if (hasClipRect)
	{
		const Vector4f value = elem->get<Vector4f>("clipRect");
		clipIn[0] = value.x();
		clipIn[1] = value.y();
		clipIn[2] = value.z();
		clipIn[3] = value.w();
	}
	Vector4f clipOut;
	es_components_theme_clip_rect(properties, hasClipRect, clipIn, &screenScale.x(), &clipOut.x());
	setClipRect(clipOut);

	const bool hasClipChildren = elem->has("clipChildren");
	mClipChildren = es_components_theme_clip_children(hasClipChildren, hasClipChildren ? elem->get<bool>("clipChildren") : false, mClipChildren);

	if (elem->has("onclick"))
		setClickAction(elem->get<std::string>("onclick"));
	else
		setClickAction("");

	for (const auto& prop : elem->properties)
	{
		if (prop.second.type != ThemeData::ThemeElement::Property::PropertyType::String)
			continue;

		std::string bindingName;
		if (es_components_binding_name(Utils::RustText::view(prop.first), &bindingName, Utils::RustText::append))
			mBindingExpressions[bindingName] = prop.second.s;
	}

	applyStoryboard(elem);
	loadThemedChildren(elem);

	mTransformDirty = true;
}
