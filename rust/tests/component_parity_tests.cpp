// Compares the base of the components in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldComponent.h"

#include "ComponentState.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	const char* const NAMES[] = { "pos", "x", "y", "size", "w", "h", "origin", "rotation", "rotationOrigin", "opacity", "zIndex", "scale", "padding",
		"scaleOrigin", "offset", "offsetX", "offsetY", "clipRect", "visible", "color", "", "Pos", "xy" };

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	float number()
	{
		static const float KNOWN[] = { 0.0f, 1.0f, -1.0f, 0.5f };
		return below(3) == 0 ? KNOWN[below(4)] : static_cast<float>(static_cast<int>(below(400000)) - 200000) / 97.0f;
	}

	float part()
	{
		return below(4) == 0 ? static_cast<float>(below(3)) / 2.0f : static_cast<float>(below(3000)) / 1999.0f - 0.25f;
	}

	Vector2f parts()
	{
		return Vector2f(part(), part());
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// 0 and -0 are the same
	void check(const float* old, const float* now, size_t count, const std::string& what)
	{
		for (size_t i = 0; i < count; ++i)
			check(old[i] == now[i], what + " " + std::to_string(i) + ": " + std::to_string(old[i]) + " " + std::to_string(now[i]));
	}

	OldComponent::Component component()
	{
		OldComponent::Component result;
		result.mPosition = Vector3f(number(), number(), below(4) == 0 ? number() : 0.0f);
		result.mOrigin = parts();
		result.mRotationOrigin = below(3) == 0 ? result.mOrigin : parts();
		result.mSize = Vector2f(number(), number());
		result.mScaleOrigin = below(3) == 0 ? Vector2f::Zero() : parts();
		result.mScreenOffset = below(2) == 0 ? Vector2f::Zero() : Vector2f(number(), number());
		result.mSourceBounds = Vector4f(part(), part(), part(), part());
		result.mPadding = Vector4f(number(), number(), number(), number());
		result.mClipRect = Vector4f(number(), number(), number(), number());
		result.mRotation = below(2) == 0 ? 0.0f : number() / 100.0f;
		result.mScale = below(2) == 0 ? 1.0f : part();
		result.mZIndex = number();
		result.mOpacity = static_cast<unsigned char>(below(256));
		result.mAmbientOpacity = static_cast<unsigned char>(below(3) == 0 ? 255 : below(256));
		result.mVisible = below(2) == 0;
		result.clientRectangle = Vector4f(number(), number(), number() + 3000.0f, number() + 3000.0f);
		result.screenScale = below(2) == 0 ? Vector2f(1280.0f, 720.0f) : Vector2f(1080.0f, 1920.0f);
		return result;
	}

	EsComponentPlace toRust(const OldComponent::Component& c)
	{
		return { { c.mPosition.x(), c.mPosition.y(), c.mPosition.z() }, { c.mOrigin.x(), c.mOrigin.y() }, { c.mRotationOrigin.x(), c.mRotationOrigin.y() },
			{ c.mSize.x(), c.mSize.y() }, { c.mScaleOrigin.x(), c.mScaleOrigin.y() }, { c.mScreenOffset.x(), c.mScreenOffset.y() },
			{ c.mPadding.x(), c.mPadding.y(), c.mPadding.z(), c.mPadding.w() }, { c.mClipRect.x(), c.mClipRect.y(), c.mClipRect.z(), c.mClipRect.w() },
			c.mRotation, c.mScale, c.mZIndex, c.mOpacity, c.mVisible };
	}

	ComponentState state(const OldComponent::Component& c)
	{
		ComponentState result;
		result->place = toRust(c);
		result.at<Vector4f>(result->bounds) = c.mSourceBounds;
		result->ambientOpacity = c.mAmbientOpacity;
		return result;
	}

	EsComponentSpace space(const OldComponent::Component& c)
	{
		const Vector4f& parent = c.clientRectangle;
		return { { parent.x(), parent.y(), parent.z(), parent.w() }, { c.screenScale.x(), c.screenScale.y() } };
	}

	void same(const OldComponent::Component& old, const OldComponent::Component& now, const std::string& what)
	{
		const EsComponentPlace a = toRust(old);
		const EsComponentPlace b = toRust(now);
		check(a.position, b.position, 3, what + " position");
		check(a.origin, b.origin, 2, what + " origin");
		check(a.rotationOrigin, b.rotationOrigin, 2, what + " rotationOrigin");
		check(a.size, b.size, 2, what + " size");
		check(a.scaleOrigin, b.scaleOrigin, 2, what + " scaleOrigin");
		check(a.screenOffset, b.screenOffset, 2, what + " screenOffset");
		check(a.padding, b.padding, 4, what + " padding");
		check(a.clip, b.clip, 4, what + " clip");
		check(&a.rotation, &b.rotation, 3, what + " rotation, scale, zIndex");
		check(a.opacity == b.opacity && a.isVisible == b.isVisible, what + " opacity " + std::to_string(a.opacity) + " " + std::to_string(b.opacity));
		check(&old.mSourceBounds.x(), &now.mSourceBounds.x(), 4, what + " bounds");
	}

	// What GuiComponent::apply does
	void apply(OldComponent::Component& c, const EsComponentChange& change)
	{
		const float* n = change.numbers;
		const Vector2f pair(n[0], n[1]);
		const Vector4f area(n[0], n[1], n[2], n[3]);
		switch (change.kind)
		{
		case ES_CHANGE_NONE:
			break;
		case ES_CHANGE_POSITION:
			c.mPosition = Vector3f(n[0], n[1], 0.0f);
			break;
		case ES_CHANGE_SIZE:
			c.mSize = pair;
			break;
		case ES_CHANGE_ORIGIN:
			c.mOrigin = pair;
			break;
		case ES_CHANGE_ROTATION_ORIGIN:
			c.mRotationOrigin = pair;
			break;
		case ES_CHANGE_SCALE_ORIGIN:
			c.mScaleOrigin = pair;
			break;
		case ES_CHANGE_SCREEN_OFFSET:
			c.mScreenOffset = pair;
			break;
		case ES_CHANGE_ROTATION:
			c.mRotation = (float)ES_DEG_TO_RAD(n[0]);
			break;
		case ES_CHANGE_Z_INDEX:
			c.mZIndex = n[0];
			break;
		case ES_CHANGE_SCALE:
			c.mScale = n[0];
			break;
		case ES_CHANGE_OPACITY:
			c.mOpacity = static_cast<unsigned char>(n[0]);
			break;
		case ES_CHANGE_CLIP:
			c.mClipRect = area;
			break;
		case ES_CHANGE_PADDING:
			c.mPadding = area;
			break;
		case ES_CHANGE_VISIBLE:
			c.mVisible = n[0] != 0.0f;
			break;
		}
	}

	void places()
	{
		OldComponent::Component old = component();
		const EsComponentPlace place = toRust(old);
		const ComponentState component = state(old);
		const Vector2f turned = below(2) == 0 ? old.mSize : Vector2f(number(), number());

		const Transform4x4f transform = old.getTransform(turned);
		float now[16];
		check(component->isMoved, "a new component has no transform yet");
		es_component_update_transform(component.get(), &turned.x());
		check(&transform.r0().x(), component->transform, 16, "transform");
		check(!component->isMoved, "the transform is up to date");

		const Vector4f inside = old.getClientRect();
		es_component_room(component.get(), place.size, now);
		check(&inside.x(), now, 4, "inside");

		const Vector4f layout = old.recalcLayout();
		es_component_place_in(component.get(), &old.clientRectangle.x(), now);
		check(&layout.x(), now, 4, "in the parent");

		check(old.getOpacity() == es_component_seen_opacity(component.get()), "opacity");

		const Vector2f from(number(), number());
		const Vector2f to(number(), number());
		const float time = static_cast<float>(below(1001)) / 1000.0f;
		float percent = 0.0f;
		const Vector2f shown = old.animate(from, to, time, percent);
		const float appearing = es_component_appearing(time);
		check(&percent, &appearing, 1, "appearing");
		es_component_growing(&from.x(), &to.x(), place.size, place.scale, percent, now);
		check(&shown.x(), now, 2, "growing");
		const Vector2f end = old.animated(to);
		es_component_growing(&from.x(), &to.x(), place.size, place.scale, 1.0f, now);
		check(&end.x(), now, 2, "grown");
	}

	void read(OldComponent::Component& old, const std::string& name)
	{
		const ComponentState component = state(old);
		const EsComponentSpace in = space(old);
		const OldComponent::Property property = old.getProperty(name);
		const EsComponentValue now = es_component_read(component.get(), Utils::RustText::view(name), &in);
		switch (property.type)
		{
		case OldComponent::Property::Float:
			return check(now.kind == ES_COMPONENT_NUMBER && now.number == property.f, name + ": " + std::to_string(property.f) + " " + std::to_string(now.number));
		case OldComponent::Property::Pair:
			check(now.kind == ES_COMPONENT_PAIR, name);
			return check(&property.v.x(), now.numbers, 2, name);
		case OldComponent::Property::Rect:
			check(now.kind == ES_COMPONENT_AREA, name);
			return check(&property.r.x(), now.numbers, 4, name);
		case OldComponent::Property::Bool:
			return check(now.kind == ES_COMPONENT_BOOL && now.isTrue == property.b, name);
		default:
			return check(now.kind == ES_COMPONENT_NONE, name);
		}
	}

	void write(OldComponent::Component& old, const std::string& name)
	{
		OldComponent::Property property;
		EsComponentValue value = {};
		switch (below(5))
		{
		case 0:
			break;
		case 1:
			// Some have more decimals than a float
			property = name == "opacity" ? static_cast<double>(below(1001)) / 1000.0 : static_cast<double>(part()) / 3.0;
			value.kind = ES_COMPONENT_NUMBER;
			value.number = property.f;
			break;
		case 2:
			property = parts();
			value = { ES_COMPONENT_PAIR, false, { property.v.x(), property.v.y() }, 0.0 };
			break;
		case 3:
			property = Vector4f(part(), part(), part(), part());
			value = { ES_COMPONENT_AREA, false, { property.r.x(), property.r.y(), property.r.z(), property.r.w() }, 0.0 };
			break;
		default:
			property = below(2) == 0;
			value.kind = ES_COMPONENT_BOOL;
			value.isTrue = property.b;
			break;
		}

		OldComponent::Component now = old;
		const ComponentState component = state(now);
		const EsComponentSpace in = space(now);
		old.setProperty(name, property);
		apply(now, es_component_write(component.get(), Utils::RustText::view(name), &value, &in));
		now.mSourceBounds = component.at<Vector4f>(component->bounds);
		same(old, now, "set " + name + " of type " + std::to_string(property.type));
	}

	void properties()
	{
		OldComponent::Component old = component();
		for (int i = 0; i < 10; ++i)
		{
			const std::string name = NAMES[below(std::size(NAMES))];
			read(old, name);
			write(old, name);

			const bool isOfContainer = name == "pos" || name == "x" || name == "y" || name == "size" || name == "w" || name == "h" || name == "offset" || name == "offsetX" || name == "offsetY";
			check(isOfContainer == es_component_is_of_container(Utils::RustText::view(name)), name + " of the container");
		}
	}

	// A component that nobody changed yet
	void start()
	{
		const ComponentState now;
		OldComponent::Component old;
		old.mRotationOrigin = old.mScaleOrigin = Vector2f(0.5f, 0.5f);
		const EsComponentPlace place = toRust(old);
		check(place.position, now->place.position, 3, "first position");
		check(place.origin, now->place.origin, 2, "first origin");
		check(place.rotationOrigin, now->place.rotationOrigin, 2, "first rotationOrigin");
		check(place.scaleOrigin, now->place.scaleOrigin, 2, "first scaleOrigin");
		check(now->place.scale == 1.0f && now->place.rotation == 0.0f && now->place.zIndex == 0.0f && now->defaultZIndex == 0.0f, "first numbers");
		check(now->place.opacity == 255 && now->ambientOpacity == 255 && now->place.isVisible, "first look");
		check(!now->isShowing && !now->isToSort && !now->isUnderMouse && !now->clipsChildren, "first signs");
	}

	void order()
	{
		static const char* const TAGS[] = { "a", "b", "c", "d", "e", "game", "system", "grid", "collection", "", "Game" };
		static const char* const PIECES[] = { "{", ":", "}", " + ", "{a:x}", "{b:x}", "{c:size:w}", "{d:", "{game:name}", "{grid:x} {a:x}", "{system:x}{b:x}", "{collection:x}", "{e:x} {a:y}", "\"text\"", "{:x}" };
		std::vector<OldComponent::Item> items(below(9));
		std::vector<OldComponent::Item*> pointers;
		for (auto& item : items)
		{
			item.tag = TAGS[below(std::size(TAGS))];
			for (size_t i = below(4); i > 0; --i)
			{
				std::string& expression = item.expressions[std::string(1, static_cast<char>('p' + below(5)))];
				for (size_t j = below(4); j > 0; --j)
					expression += PIECES[below(std::size(PIECES))];
			}
			pointers.push_back(&item);
		}

		std::vector<OldComponent::Item*> old;
		std::unordered_map<OldComponent::Item*, bool> visited;
		for (auto* item : pointers)
			OldComponent::visit(pointers, item->getTag(), old, visited);

		std::vector<std::vector<EsText>> expressions(items.size());
		std::vector<EsNamedComponent> components;
		for (size_t i = 0; i < items.size(); ++i)
		{
			for (const auto& expression : items[i].expressions)
				expressions[i].push_back(Utils::RustText::view(expression.second));
			components.push_back({ Utils::RustText::view(items[i].tag), { expressions[i].data(), expressions[i].size() } });
		}
		std::vector<size_t> now(items.size());
		es_binding_order(components.data(), components.size(), now.data());

		check(old.size() == now.size(), "number of components");
		for (size_t i = 0; i < std::min(old.size(), now.size()); ++i)
			check(old[i] == pointers[now[i]], "order " + std::to_string(i) + " of " + std::to_string(now.size()));
	}
}   // namespace

int main()
{
	start();
	for (int i = 0; i < 100000; ++i)
	{
		places();
		properties();
		order();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
