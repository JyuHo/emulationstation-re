#include "ThemeStoryboard.h"

#include "es_rust_theme.h"
#include "utils/RustText.h"

using Utils::RustText::text;

namespace
{
	ThemeAnimation* createAnimation(EsThemeAnimationKind kind)
	{
		switch (kind)
		{
		case ES_ANIMATION_RECT:
			return new ThemeVector4Animation();
		case ES_ANIMATION_PAIR:
			return new ThemeVector2Animation();
		case ES_ANIMATION_PATH:
			return new ThemePathAnimation();
		case ES_ANIMATION_TEXT:
			return new ThemeStringAnimation();
		case ES_ANIMATION_COLOR:
			return new ThemeColorAnimation();
		case ES_ANIMATION_FLOAT:
			return new ThemeFloatAnimation();
		case ES_ANIMATION_BOOL:
			return new ThemeBoolAnimation();
		case ES_ANIMATION_SOUND:
			break;
		}

		return new ThemeSoundAnimation();
	}
}   // namespace

ThemeStoryboard::ThemeStoryboard(const EsThemeStoryboard& storyboard)
    : eventName(text(storyboard.event)), repeat(storyboard.repeat), repeatAt(storyboard.repeatAt)
{
	for (size_t i = 0; i < storyboard.count; ++i)
	{
		const EsThemeAnimation& source = storyboard.animations[i];
		ThemeAnimation* animation = createAnimation(source.kind);
		animation->propertyName = text(source.property);
		animation->duration = source.duration;
		animation->begin = source.begin;
		animation->autoReverse = source.autoReverse;
		animation->repeat = source.repeat;
		animation->easingMode = static_cast<ThemeAnimation::EasingMode>(source.easing);
		animation->enabled = source.enabled;
		animation->enabledExpression = text(source.enabledExpression);
		animation->from = ThemeElement::Property(source.from);
		animation->to = ThemeElement::Property(source.to);
		animations.push_back(animation);
	}
}

ThemeStoryboard::ThemeStoryboard(const ThemeStoryboard& src)
    : eventName(src.eventName), repeat(src.repeat), repeatAt(src.repeatAt)
{
	for (const ThemeAnimation* animation : src.animations)
		animations.push_back(animation->clone());
}

ThemeStoryboard::~ThemeStoryboard()
{
	for (ThemeAnimation* animation : animations)
		delete animation;

	animations.clear();
}
