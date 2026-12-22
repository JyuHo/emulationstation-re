// Storyboards that keep playing on a component the camera no longer shows
#include "anim/StoryboardAnimator.h"
#include "GuiComponent.h"

bool StoryboardAnimator::hasPendingAnimations() const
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

bool GuiComponent::updatePendingStoryboards(int deltaTime, bool alreadyUpdated)
{
	bool running = false;
	if (mStoryboardAnimator && mStoryboardAnimator->hasPendingAnimations())
		running = alreadyUpdated || mStoryboardAnimator->update(deltaTime);

	for (auto child : mChildren)
		running |= child->updatePendingStoryboards(deltaTime, alreadyUpdated);

	return running;
}
