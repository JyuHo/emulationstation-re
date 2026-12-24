#pragma once

#include "ThemeData.h"
#include "es_rust.h"
#include "renderers/Renderer.h"
#include <string>

class ThemeAnimation
{
public:
	virtual ~ThemeAnimation() = default;

	enum EasingMode
	{
		Linear,
		EaseIn,
		EaseInCubic,
		EaseInQuint,
		EaseOut,
		EaseOutCubic,
		EaseOutQuint,
		EaseInOut,
		Bump
	};

	ThemeAnimation()
	{
		repeat = 1;
		duration = 0;
		begin = 0;
		autoReverse = false;
		easingMode = EasingMode::Linear;
		enabled = true;

		from.type = ThemeData::ThemeElement::Property::PropertyType::Unknown;
		to.type = ThemeData::ThemeElement::Property::PropertyType::Unknown;
	}

	std::string propertyName;
	int duration;
	int begin;
	bool autoReverse;	
	int repeat; // 0 = forever
	EasingMode easingMode;

	bool enabled;

	std::string enabledExpression;

	ThemeData::ThemeElement::Property from;
	ThemeData::ThemeElement::Property to;
	
	virtual ThemeData::ThemeElement::Property computeValue(double value) = 0;
	virtual ThemeAnimation* clone() const = 0;

	void ensureInitialValue(const ThemeData::ThemeElement::Property& initialValue)
	{
		if (from.type == ThemeData::ThemeElement::Property::PropertyType::Unknown)
			from = initialValue;

		if (to.type == ThemeData::ThemeElement::Property::PropertyType::Unknown)
			to = initialValue;
	}	
};

template <typename Animation>
class CopiedAnimation : public ThemeAnimation
{
	ThemeAnimation* clone() const override
	{
		return new Animation(static_cast<const Animation&>(*this));
	}
};

class ThemeFloatAnimation : public CopiedAnimation<ThemeFloatAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		return from.f * (1.0 - value) + to.f * value;
	}	
};

class ThemeColorAnimation : public CopiedAnimation<ThemeColorAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		return Renderer::mixColors(from.i, to.i, value);
	}
};

class ThemeVector2Animation : public CopiedAnimation<ThemeVector2Animation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		auto ret = Vector2f(
			from.v.x() * (1.0f - value) + to.v.x() * value,
			from.v.y() * (1.0f - value) + to.v.y() * value);		

		return ret;
	}
};

class ThemeVector4Animation : public CopiedAnimation<ThemeVector4Animation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		return Vector4f(
			from.r.x() * (1.0f - value) + to.r.x() * value,
			from.r.y() * (1.0f - value) + to.r.y() * value,
			from.r.z() * (1.0f - value) + to.r.z() * value,
			from.r.w() * (1.0f - value) + to.r.w() * value);
	}
};

class ThemeStringAnimation : public CopiedAnimation<ThemeStringAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};

class ThemePathAnimation : public CopiedAnimation<ThemePathAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};

class ThemeBoolAnimation : public CopiedAnimation<ThemeBoolAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.b;

		return from.b;
	}
};

class ThemeSoundAnimation : public CopiedAnimation<ThemeSoundAnimation>
{
	ThemeData::ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};
