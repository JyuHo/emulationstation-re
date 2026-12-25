#pragma once

#include "ThemeAnimation.h"
#include <vector>

struct EsThemeStoryboard;   // of es_rust_theme.h

// A storyboard is an event-triggered sequence of property animations and
// sounds. The parsed animations are owned here and cloned by StoryboardAnimator
// for each component instance.
class ThemeStoryboard
{
  public:
	explicit ThemeStoryboard(const EsThemeStoryboard& storyboard);
	ThemeStoryboard(const ThemeStoryboard& src);

	~ThemeStoryboard();

	std::string eventName;
	int repeat;   // 0 = forever
	int repeatAt;

	std::vector<ThemeAnimation*> animations;
};
