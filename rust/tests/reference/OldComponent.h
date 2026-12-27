#pragma once
// The C++ code that es-utils/src/component.rs and order() of bindings.rs replaced: GuiComponentLayout.cpp,
// GuiComponentProperties.cpp, and parts of GuiComponent.cpp, GuiComponentAnimation.cpp and GuiComponentStoryboard.cpp.
// The properties are kept without the components: the setters only store what they get.

#include "math/Misc.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "math/Vector3f.h"
#include "math/Vector4f.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace OldComponent
{
	struct Property
	{
		enum PropertyType
		{
			String,
			Int,
			Float,
			Bool,
			Pair,
			Rect,

			Unknown
		};

		Property(const Vector2f& value) : v(value), type(Pair) { }
		Property(const double& value) : f(value), type(Float) { }
		Property(const float& value) : f(value), type(Float) { }
		Property(const bool& value) : b(value), type(Bool) { }
		Property(const Vector4f& value) : r(value), type(Rect) { }
		Property() = default;

		double f = 0.0;
		bool b = false;
		Vector2f v;
		Vector4f r;
		PropertyType type = Unknown;
	};

	struct Component
	{
		Vector3f mPosition = Vector3f::Zero();
		Vector2f mOrigin = Vector2f::Zero();
		Vector2f mRotationOrigin = Vector2f(0.5f, 0.5f);
		Vector2f mSize = Vector2f::Zero();
		Vector2f mScaleOrigin = Vector2f(0.5f, 0.5f);
		Vector2f mScreenOffset = Vector2f(0.0f);
		Vector4f mSourceBounds = Vector4f::Zero();
		Vector4f mPadding = Vector4f(0, 0, 0, 0);
		Vector4f mClipRect;
		float mRotation = 0.0f;
		float mScale = 1.0f;
		float mZIndex = 0.0f;
		unsigned char mOpacity = 255;
		unsigned char mAmbientOpacity = 255;
		bool mVisible = true;

		Vector4f clientRectangle;   // of the parent
		Vector2f screenScale;

		// clang-format off
unsigned char getOpacity() const
{
	if (mAmbientOpacity == 255)
		return mOpacity;

	return (unsigned char)(((int)mOpacity * (int)mAmbientOpacity) / 255);
}

Vector4f getClientRect()
{
	return Vector4f(
		mPadding.x(),
		mPadding.y(),
		mSize.x() - mPadding.x() - mPadding.z(),
		mSize.y() - mPadding.y() - mPadding.w());
}

Transform4x4f getTransform(Vector2f rotationSize)
{
	Transform4x4f mTransform = Transform4x4f::Identity();
	mTransform.translate(mPosition);

	if (!mScreenOffset.empty())
		mTransform.translate(mScreenOffset.x(), mScreenOffset.y());

	if (mScale != 1.0)
	{
		float xOff = mSize.x() * mScaleOrigin.x();
		float yOff = mSize.y() * mScaleOrigin.y();

		if (mScaleOrigin != Vector2f::Zero())
			mTransform.translate(xOff, yOff);

		mTransform.scale(mScale);

		if (mScaleOrigin != Vector2f::Zero())
			mTransform.translate(-xOff, -yOff);
	}

	if (mRotation != 0.0)
	{
		// Calculate offset as difference between origin and rotation origin
		float xOff = (mOrigin.x() - mRotationOrigin.x()) * rotationSize.x();
		float yOff = (mOrigin.y() - mRotationOrigin.y()) * rotationSize.y();

		// transform to offset point
		if (xOff != 0.0 || yOff != 0.0)
			mTransform.translate(xOff * -1, yOff * -1);

		// apply rotation transform
		mTransform.rotateZ(mRotation);

		// Tranform back to original point
		if (xOff != 0.0 || yOff != 0.0)
			mTransform.translate(xOff, yOff);
	}

	mTransform.translate(mOrigin.x() * mSize.x() * -1, mOrigin.y() * mSize.y() * -1);
	return mTransform;
}

Property getProperty(const std::string& name)
{
	Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());

	if (name == "pos")
		return Vector2f(mPosition.x() - clientRectangle.x(), mPosition.y() - clientRectangle.y()) / scale;

	if (name == "x")
		return (mPosition.x() - clientRectangle.x()) / scale.x();

	if (name == "y")
		return (mPosition.y() - clientRectangle.y()) / scale.y();

	if (name == "size")
		return mSize / scale;

	if (name == "w")
		return mSize.x() / scale.x();

	if (name == "h")
		return mSize.y() / scale.y();

	if (name == "origin")
		return mOrigin;

	if (name == "rotation")
		return (float)ES_RAD_TO_DEG(mRotation);

	if (name == "rotationOrigin")
		return mRotationOrigin;

	if (name == "opacity")
		return mOpacity / 255.0f;

	if (name == "zIndex")
		return mZIndex;

	if (name == "scale")
		return mScale;

	if (name == "padding")
		return mPadding;

	if (name == "scaleOrigin")
		return mScaleOrigin;

	if (name == "offset")
		return mScreenOffset / screenScale;

	if (name == "offsetX")
		return mScreenOffset.x() / screenScale.x();

	if (name == "offsetY")
		return mScreenOffset.y() / screenScale.y();

	if (name == "clipRect")
		return Vector4f(mClipRect.x() / screenScale.x(), mClipRect.y() / screenScale.y(), mClipRect.z() / screenScale.x(), mClipRect.w() / screenScale.y());

	if (name == "visible")
		return mVisible;

	Property unk;
	unk.type = Property::Unknown;
	return unk;
}

void setProperty(const std::string& name, const Property& value)
{
	Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());
	Vector2f offset = Vector2f(clientRectangle.x(), clientRectangle.y());

	switch (value.type)
	{
	case Property::PropertyType::Pair:

		if (name == "pos")
		{
			mSourceBounds.xy() = value.v;
			mPosition = (Vector3f(offset.x() + value.v.x() * scale.x(), offset.y() + value.v.y() * scale.y(), 0));
		}
		else if (name == "size")
		{
			mSourceBounds.zw() = value.v;
			mSize = (Vector2f(value.v.x() * scale.x(), value.v.y() * scale.y()));
		}
		else if (name == "origin")
			mOrigin = (Vector2f(value.v.x(), value.v.y()));
		else if (name == "rotationOrigin")
			mRotationOrigin = (Vector2f(value.v.x(), value.v.y()));
		else if (name == "scaleOrigin")
			mScaleOrigin = (Vector2f(value.v.x(), value.v.y()));
		else if (name == "offset")
			mScreenOffset = (Vector2f(value.v.x() * screenScale.x(), value.v.y() * screenScale.y()));

		break;

	case Property::PropertyType::Float:

		if (name == "x")
		{
			mSourceBounds.x() = value.f;
			mPosition = (Vector3f(offset.x() + value.f * scale.x(), mPosition.y(), 0));
		}
		else if (name == "y")
		{
			mSourceBounds.y() = value.f;
			mPosition = (Vector3f(mPosition.x(), offset.y() + value.f * scale.y(), 0));
		}
		else if (name == "w")
		{
			mSourceBounds.z() = value.f;
			mSize = (Vector2f(value.f * scale.x(), mSize.y()));
		}
		else if (name == "h")
		{
			mSourceBounds.w() = value.f;
			mSize = (Vector2f(mSize.x(), value.f * scale.y()));
		}
		else if (name == "rotation")
			mRotation = (float)ES_DEG_TO_RAD((float)value.f);
		else if (name == "zIndex")
			mZIndex = (value.f);
		else if (name == "opacity")
			mOpacity = (value.f * 255.0f);
		else if (name == "scale")
			mScale = (value.f);
		else if (name == "offsetX")
			mScreenOffset = (Vector2f(value.f * screenScale.x(), mScreenOffset.y()));
		else if (name == "offsetY")
			mScreenOffset = (Vector2f(mScreenOffset.x(), value.f * screenScale.y()));

		break;

	case Property::PropertyType::Rect:
		if (name == "clipRect")
			mClipRect = (Vector4f(value.r.x() * screenScale.x(), value.r.y() * screenScale.y(), value.r.z() * screenScale.x(), value.r.w() * screenScale.y()));
		else if (name == "padding")
			mPadding = (value.r);

		break;

	case Property::PropertyType::Bool:
		if (name == "visible")
			mVisible = (value.b);

		break;

	default:
		break;
	}
}

// One frame of animateTo()
Vector2f animate(Vector2f from, Vector2f to, float t, float& pct)
{
	float x1 = from.x();
	float x2 = to.x();
	float y1 = from.y();
	float y2 = to.y();

	t -= 1; // cubic ease out
	pct = Math::lerp(0, 1, t*t*t + 1);

	float x = (x1 + mSize.x() / 2 - (mSize.x() / 2 * mScale)) * (1 - pct) + (x2 + mSize.x() / 2 - (mSize.x() / 2 * mScale)) * pct;
	float y = (y1 + mSize.y() / 2 - (mSize.y() / 2 * mScale)) * (1 - pct) + (y2 + mSize.y() / 2 - (mSize.y() / 2 * mScale)) * pct;
	return Vector2f(x, y);
}

// Its end
Vector2f animated(Vector2f to)
{
	return Vector2f(to.x() + mSize.x() / 2 - (mSize.x() / 2 * mScale), to.y() + mSize.y() / 2 - (mSize.y() / 2 * mScale));
}

Vector4f recalcLayout()
{
	Vector2f newPos = mSourceBounds.xy() * clientRectangle.zw() + clientRectangle.xy();
	Vector2f newSize = mSourceBounds.zw() * clientRectangle.zw();
	return Vector4f(newPos.x(), newPos.y(), newSize.x(), newSize.y());
}
		// clang-format on
	};

	struct Item
	{
		std::string tag;
		std::map<std::string, std::string> expressions;
		const std::string& getTag() const { return tag; }
		const std::map<std::string, std::string>& getBindingExpressions() const { return expressions; }
	};

	// clang-format off
inline void visit(const std::vector<Item*>& items, const std::string& itemId, std::vector<Item*>& sortedItems, std::unordered_map<Item*, bool>& visited)
{
	auto itemIt = std::find_if(items.begin(), items.end(), [&](Item* item) { return !visited[item] && item->getTag() == itemId; });
	if (itemIt != items.end())
	{
		Item* comp = *itemIt;
		visited[comp] = true;

		for (const auto& expression : comp->getBindingExpressions())
		{
			for (const auto& name : Utils::String::extractStrings(expression.second, "{", ":"))
			{
				if (name == "system" || name == "game" || name == "collection" || name == "grid")
					continue;

				auto referenceIt = std::find_if(items.begin(), items.end(), [&](Item* item) { return item->getTag() == name; });
				if (referenceIt != items.end())
				{
					visit(items, name, sortedItems, visited);
					break;
				}
			}
		}

		sortedItems.push_back(comp);
	}
}
	// clang-format on
}   // namespace OldComponent
