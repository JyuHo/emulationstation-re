#include "GuiComponent.h"

#include "components/ScrollableContainer.h"
#include "es_rust.h"
#include "renderers/Renderer.h"
#include "Sound.h"
#include "ThemeData.h"
#include "utils/RustText.h"

// Theme property access.
//
// The rules are in Rust (component.rs): the values that themes read and write are parts of the inside of the
// parent, or of the screen. What a property changes goes through the setters, that the components override.
using Property = ThemeData::ThemeElement::Property;

namespace
{
	EsComponentValue toRust(const Property& value)
	{
		EsComponentValue result = {};
		switch (value.type)
		{
		case Property::PropertyType::Float:
			result.kind = ES_COMPONENT_NUMBER;
			result.number = value.f;
			break;
		case Property::PropertyType::Pair:
			result = { ES_COMPONENT_PAIR, false, { value.v.x(), value.v.y() }, 0.0 };
			break;
		case Property::PropertyType::Rect:
			result = { ES_COMPONENT_AREA, false, { value.r.x(), value.r.y(), value.r.z(), value.r.w() }, 0.0 };
			break;
		case Property::PropertyType::Bool:
			result.kind = ES_COMPONENT_BOOL;
			result.isTrue = value.b;
			break;
		default:
			break;
		}
		return result;
	}

	Property fromRust(const EsComponentValue& value)
	{
		const float* numbers = value.numbers;
		switch (value.kind)
		{
		case ES_COMPONENT_NUMBER:
			return value.number;
		case ES_COMPONENT_PAIR:
			return Vector2f(numbers[0], numbers[1]);
		case ES_COMPONENT_AREA:
			return Vector4f(numbers[0], numbers[1], numbers[2], numbers[3]);
		case ES_COMPONENT_BOOL:
			return value.isTrue;
		default:
			break;
		}

		Property unknown;
		unknown.type = Property::PropertyType::Unknown;
		return unknown;
	}
}   // namespace

EsComponentSpace GuiComponent::getSpace() const
{
	const auto width = static_cast<float>(Renderer::getScreenWidth());
	const auto height = static_cast<float>(Renderer::getScreenHeight());
	const Vector4f parent = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, width, height);
	return { { parent.x(), parent.y(), parent.z(), parent.w() }, { width, height } };
}

Property GuiComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	const EsText property = Utils::RustText::view(name);
	if (getParent() != nullptr && es_component_is_of_container(property) && getParent()->isKindOf<ScrollableContainer>())
		return getParent()->getProperty(name);

	if (name == "sound")
		return mStoryBoardSound;

	const EsComponentPlace place = getPlace();
	const EsComponentSpace space = getSpace();
	return fromRust(es_component_property(property, &place, &space));
}

void GuiComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	const EsText property = Utils::RustText::view(name);
	if (getParent() != nullptr && es_component_is_of_container(property) && getParent()->isKindOf<ScrollableContainer>())
	{
		getParent()->setProperty(name, value);
		return;
	}

	if (value.type == Property::PropertyType::String)
	{
		if (name == "sound" && mStoryBoardSound != value.s)
		{
			mStoryBoardSound = value.s;
			if (!mStoryBoardSound.empty())
				Sound::get(mStoryBoardSound)->play();
		}
	}
	else
	{
		const EsComponentPlace place = getPlace();
		const EsComponentSpace space = getSpace();
		const EsComponentValue changed = toRust(value);
		apply(es_component_change(property, &changed, &place, &space, &mSourceBounds.x()));
	}

	mTransformDirty = true;
}

void GuiComponent::apply(const EsComponentChange& change)
{
	const float* numbers = change.numbers;
	const Vector2f pair(numbers[0], numbers[1]);
	const Vector4f area(numbers[0], numbers[1], numbers[2], numbers[3]);
	switch (change.kind)
	{
	case ES_CHANGE_NONE:
		break;
	case ES_CHANGE_POSITION:
		return setPosition(pair.x(), pair.y());
	case ES_CHANGE_SIZE:
		return setSize(pair);
	case ES_CHANGE_ORIGIN:
		return setOrigin(pair);
	case ES_CHANGE_ROTATION_ORIGIN:
		return setRotationOrigin(pair);
	case ES_CHANGE_SCALE_ORIGIN:
		return setScaleOrigin(pair);
	case ES_CHANGE_SCREEN_OFFSET:
		return setScreenOffset(pair);
	case ES_CHANGE_ROTATION:
		return setRotationDegrees(numbers[0]);
	case ES_CHANGE_Z_INDEX:
		return setZIndex(numbers[0]);
	case ES_CHANGE_SCALE:
		return setScale(numbers[0]);
	case ES_CHANGE_OPACITY:
		return setOpacity(static_cast<unsigned char>(numbers[0]));
	case ES_CHANGE_CLIP:
		return setClipRect(area);
	case ES_CHANGE_PADDING:
		return setPadding(area);
	case ES_CHANGE_VISIBLE:
		return setVisible(numbers[0] != 0.0f);
	}
}
