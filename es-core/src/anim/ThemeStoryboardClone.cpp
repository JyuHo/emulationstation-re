#include "anim/ThemeStoryboardParser.h"

ThemeAnimation* cloneStoryboardAnimation(const ThemeAnimation* source)
{
	if (const auto* animation = dynamic_cast<const ThemeFloatAnimation*>(source))
		return new ThemeFloatAnimation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeColorAnimation*>(source))
		return new ThemeColorAnimation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeVector2Animation*>(source))
		return new ThemeVector2Animation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeVector4Animation*>(source))
		return new ThemeVector4Animation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeStringAnimation*>(source))
		return new ThemeStringAnimation(*animation);
	if (const auto* animation = dynamic_cast<const ThemePathAnimation*>(source))
		return new ThemePathAnimation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeBoolAnimation*>(source))
		return new ThemeBoolAnimation(*animation);
	if (const auto* animation = dynamic_cast<const ThemeSoundAnimation*>(source))
		return new ThemeSoundAnimation(*animation);

	return nullptr;
}
