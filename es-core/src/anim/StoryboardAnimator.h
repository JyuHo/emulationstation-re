#pragma once

#include "ThemeAnimation.h"
#include "ThemeStoryboard.h"
#include "GuiComponent.h"
#include "es_rust_theme.h"
#include <vector>
#include <map>
#include <set>

class StoryAnimation
{
  public:
	// Tracks the playback position of one theme animation, including repeats and
	// auto-reverse. update() returns false once the animation has finished and
	// leaves the final property value in currentValue.
	explicit StoryAnimation(ThemeAnimation* anim)
	    : animation(anim) {}

	bool update(int elapsed)
	{
		const EsAnimationRules rules = { animation->duration, animation->repeat, animation->autoReverse, static_cast<uint8_t>(animation->easingMode) };
		float value = 0.0f;
		const bool running = es_animation_update(&mProgress, &rules, elapsed, &value);
		currentValue = animation->computeValue(value);
		return running;
	}

	ThemeData::ThemeElement::Property currentValue;

	ThemeAnimation* animation;

  private:
	EsAnimationProgress mProgress = {};
};

class StoryboardAnimator
{
  public:
	// Drives every animation of a storyboard against one component. The initial
	// property values are saved on first use so reset() can restore the theme
	// state, and disabled properties are skipped for inputs the user is editing.
	StoryboardAnimator(GuiComponent* comp, ThemeStoryboard* storyboard);
	~StoryboardAnimator();

	void reset(int atTime = 0, bool resetInitialProperties = true);
	void stop();
	bool update(int elapsed);
	void pause();

	bool isRunning()
	{
		return !mPaused;
	}

	bool hasPendingAnimations() const;
	void clearInitialProperties();

	const std::string getName();

	void enableProperty(const std::string& name, bool enable);

  private:
	void addNewAnimations();
	void clearStories();

	GuiComponent* mComponent;
	ThemeStoryboard* mStoryBoard;

	int mRepeatCount;
	int mCurrentTime;

	bool mPaused;

	std::vector<StoryAnimation*> _currentStories;
	std::vector<StoryAnimation*> _finishedStories;
	std::map<std::string, ThemeData::ThemeElement::Property> mInitialProperties;
	std::set<std::string> mDisabledProperties;

	bool mHasInitialProperties;
};
