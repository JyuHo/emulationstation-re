#pragma once
// The C++ code that es-utils/src/story_player.rs replaced: the animations and the storyboards of the themes
// (ThemeAnimation.h, ThemeStoryboard.h), and StoryboardAnimator, that played them on a component.

#include "OldAnimation.h"
#include "ThemeElement.h"
#include "es_rust_theme.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

// What a storyboard needs of its component, and of PowerSaver
class OldActor
{
  public:
	virtual ~OldActor() = default;
	virtual ThemeElement::Property getProperty(const std::string& name) = 0;
	virtual void setProperty(const std::string& name, const ThemeElement::Property& value) = 0;

	int awake = 0;
};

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

		from.type = ThemeElement::Property::PropertyType::Unknown;
		to.type = ThemeElement::Property::PropertyType::Unknown;
	}

	std::string propertyName;
	int duration;
	int begin;
	bool autoReverse;	
	int repeat; // 0 = forever
	EasingMode easingMode;

	bool enabled;

	std::string enabledExpression;

	ThemeElement::Property from;
	ThemeElement::Property to;
	
	virtual ThemeElement::Property computeValue(double value) = 0;
	virtual ThemeAnimation* clone() const = 0;

	void ensureInitialValue(const ThemeElement::Property& initialValue)
	{
		if (from.type == ThemeElement::Property::PropertyType::Unknown)
			from = initialValue;

		if (to.type == ThemeElement::Property::PropertyType::Unknown)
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
	ThemeElement::Property computeValue(double value) override
	{
		return from.f * (1.0 - value) + to.f * value;
	}	
};

class ThemeColorAnimation : public CopiedAnimation<ThemeColorAnimation>
{
	ThemeElement::Property computeValue(double value) override
	{
		return es_color_mix(from.i, to.i, static_cast<float>(value));   // a part that goes over its limit started again from 0
	}
};

class ThemeVector2Animation : public CopiedAnimation<ThemeVector2Animation>
{
	ThemeElement::Property computeValue(double value) override
	{
		auto ret = Vector2f(
			from.v.x() * (1.0f - value) + to.v.x() * value,
			from.v.y() * (1.0f - value) + to.v.y() * value);		

		return ret;
	}
};

class ThemeVector4Animation : public CopiedAnimation<ThemeVector4Animation>
{
	ThemeElement::Property computeValue(double value) override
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
	ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};

class ThemePathAnimation : public CopiedAnimation<ThemePathAnimation>
{
	ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};

class ThemeBoolAnimation : public CopiedAnimation<ThemeBoolAnimation>
{
	ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.b;

		return from.b;
	}
};

class ThemeSoundAnimation : public CopiedAnimation<ThemeSoundAnimation>
{
	ThemeElement::Property computeValue(double value) override
	{
		if (value >= 0.9999)
			return to.s;

		return from.s;
	}
};

class ThemeStoryboard
{
  public:
	ThemeStoryboard()
	    : repeat(1), repeatAt(0) {}

	ThemeStoryboard(const ThemeStoryboard& src)
	    : eventName(src.eventName), repeat(src.repeat), repeatAt(src.repeatAt)
	{
		for (const ThemeAnimation* animation : src.animations)
			animations.push_back(animation->clone());
	}

	~ThemeStoryboard()
	{
		for (ThemeAnimation* animation : animations)
			delete animation;
	}

	std::string eventName;
	int repeat;   // 0 = forever
	int repeatAt;

	std::vector<ThemeAnimation*> animations;
};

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
		mRules = { animation->duration, animation->repeat, animation->autoReverse, static_cast<OldAnimation::EasingMode>(animation->easingMode) };
		mProgress.animation = &mRules;
		const bool running = mProgress.update(elapsed);
		currentValue = animation->computeValue(mProgress.currentValue);
		return running;
	}

	ThemeElement::Property currentValue;

	ThemeAnimation* animation;

  private:
	OldAnimation::Animation mRules{};
	OldAnimation::StoryAnimation mProgress{};
};

class StoryboardAnimator
{
  public:
	// Drives every animation of a storyboard against one component. The initial
	// property values are saved on first use so reset() can restore the theme
	// state, and disabled properties are skipped for inputs the user is editing.
	StoryboardAnimator(OldActor* comp, ThemeStoryboard* storyboard);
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

	OldActor* mComponent;
	ThemeStoryboard* mStoryBoard;

	int mRepeatCount;
	int mCurrentTime;

	bool mPaused;

	std::vector<StoryAnimation*> _currentStories;
	std::vector<StoryAnimation*> _finishedStories;
	std::map<std::string, ThemeElement::Property> mInitialProperties;
	std::set<std::string> mDisabledProperties;

	bool mHasInitialProperties;
};

inline StoryboardAnimator::StoryboardAnimator(OldActor* comp, ThemeStoryboard* storyboard)
{
	mHasInitialProperties = false;
	mPaused = true;
	mComponent = comp;

	mStoryBoard = new ThemeStoryboard(*storyboard);
	mRepeatCount = 0;
	mCurrentTime = 0;
}

inline StoryboardAnimator::~StoryboardAnimator()
{
	delete mStoryBoard;

	pause();

	for (auto story : _currentStories)
		delete story;

	_currentStories.clear();
}

inline void StoryboardAnimator::clearStories()
{
	for (auto story : _finishedStories)
		delete story;

	for (auto story : _currentStories)
		delete story;

	_finishedStories.clear();
	_currentStories.clear();
}

inline void StoryboardAnimator::reset(int atTime, bool resetInitialProperties)
{
	if (mPaused)
	{
		++mComponent->awake;
		mPaused = false;
	}

	mCurrentTime = atTime;

	clearStories();

	if (atTime > 0)
	{
		for (auto anim : mStoryBoard->animations)
			if (anim->enabled && (anim->begin + anim->duration <= atTime))
				_finishedStories.push_back(new StoryAnimation(anim));

		addNewAnimations();
	}
	else
	{
		mComponent->setProperty("sound", std::string()); // Make sure sound is always reset

		if (mHasInitialProperties && resetInitialProperties)
		{
			for (const auto& prop : mInitialProperties)
			{
				if (mDisabledProperties.find(prop.first) != mDisabledProperties.cend())
					continue;

				bool hasAssignationAtZero = false;

				if (atTime == 0)
				{
					for (auto anim : mStoryBoard->animations)
						if (anim->enabled && anim->begin == 0 && anim->propertyName == prop.first)
							hasAssignationAtZero = true;
				}

				if (!hasAssignationAtZero)
					mComponent->setProperty(prop.first, prop.second);
			}
		}

		for (auto anim : mStoryBoard->animations)
			if (anim->enabled && anim->begin == 0)
				_currentStories.push_back(new StoryAnimation(anim));
	}
}

inline void StoryboardAnimator::clearInitialProperties()
{	
	mInitialProperties.clear();
}

inline void StoryboardAnimator::stop()
{
	pause();

	for (const auto& prop : mInitialProperties)
		if (mDisabledProperties.find(prop.first) == mDisabledProperties.cend())
			mComponent->setProperty(prop.first, prop.second);

	clearStories();
}

inline void StoryboardAnimator::pause()
{ 
	if (!mPaused)
	{
		--mComponent->awake;
		mPaused = true;
	}
}

inline void StoryboardAnimator::addNewAnimations()
{
	for (auto anim : mStoryBoard->animations)
	{
		if (!anim->enabled)
			continue;

		bool exists = false;

		for (auto story : _currentStories)
			if (story->animation == anim) { exists = true; break; }

		if (!exists && _finishedStories.size())
		{
			for (auto story : _finishedStories)
				if (story->animation == anim) { exists = true; break; }
		}

		if (exists)
			continue;

		if (mCurrentTime >= anim->begin)
		{
			anim->ensureInitialValue(mComponent->getProperty(anim->propertyName));
			_currentStories.push_back(new StoryAnimation(anim));
		}
	}
}

inline bool StoryboardAnimator::update(int elapsed)
{
	if (mPaused || elapsed > 500)
		return true;

	if (!mHasInitialProperties)
	{
		mHasInitialProperties = true;

		for (auto anim : mStoryBoard->animations)
			if (anim->enabled && anim->propertyName != "sound") // Sound is always initially empty
				mInitialProperties[anim->propertyName] = mComponent->getProperty(anim->propertyName);

		for (auto anim : mStoryBoard->animations)
		{
			if (anim->begin == 0 && anim->enabled)
			{
				if (anim->to.type == ThemeElement::Property::Unknown)
					anim->to = anim->propertyName == "sound" ? std::string() : mComponent->getProperty(anim->propertyName);
				if (anim->from.type == ThemeElement::Property::Unknown)
					anim->from = anim->propertyName == "sound" ? std::string() : mComponent->getProperty(anim->propertyName);
				else if (mDisabledProperties.find(anim->propertyName) == mDisabledProperties.cend())
					mComponent->setProperty(anim->propertyName, anim->from);
			}
		}
	}

	mCurrentTime += elapsed;

	addNewAnimations();

	for (int i = _currentStories.size() - 1; i >= 0; i--)
	{
		auto story = _currentStories[i];
		bool ended = !story->update(elapsed);

		if (mDisabledProperties.find(story->animation->propertyName) == mDisabledProperties.cend())
			mComponent->setProperty(story->animation->propertyName, story->currentValue);

		if (ended)
		{
			if (story->animation->propertyName == "sound")
				mComponent->setProperty("sound", std::string());

			_finishedStories.push_back(story);

			auto it = _currentStories.begin();
			std::advance(it, i);
			_currentStories.erase(it);
			continue;
		}
	}

	const auto enabled = std::count_if(mStoryBoard->animations.cbegin(), mStoryBoard->animations.cend(), [](const ThemeAnimation* anim)
	    { return anim->enabled; });
	if (enabled != 0 && _finishedStories.size() < static_cast<size_t>(enabled))
		return true;

	if (enabled != 0 && mStoryBoard->repeat > 1)
		mRepeatCount++;

	if (enabled == 0 || mStoryBoard->repeat == 1 || (mStoryBoard->repeat > 1 && mRepeatCount >= mStoryBoard->repeat))
	{
		clearStories();
		pause();
		return false;
	}

	reset(mStoryBoard->repeatAt, mStoryBoard->repeatAt == 0);   // it's a repeat
	return true;
}

inline const std::string StoryboardAnimator::getName()
{
	if (mStoryBoard != nullptr)
		return mStoryBoard->eventName;

	return "";
}

inline void StoryboardAnimator::enableProperty(const std::string& name, bool enable)
{
	mDisabledProperties.erase(name);

	if (!enable)
		mDisabledProperties.insert(name);
}

inline bool StoryboardAnimator::hasPendingAnimations() const
{
	if (mPaused || mStoryBoard->repeat <= 0)
		return false;

	// an endless animation does not keep a transition from finishing
	for (const auto* story : _currentStories)
		if (story->animation->repeat > 0 || story->animation->duration == 0)
			return true;

	// delayed animations are not in _currentStories until their start time
	for (const auto* animation : mStoryBoard->animations)
		if (animation->enabled && animation->begin > mCurrentTime && (animation->repeat > 0 || animation->duration == 0))
			return true;

	return false;
}
