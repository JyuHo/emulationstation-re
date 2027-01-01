#include "animations/AnimationController.h"

#include <utility>

#include "animations/Animation.h"
#include "es_rust_core_grid_image.h"

AnimationController::AnimationController(Animation* anim, int delay, std::function<void()> finishedCallback, bool reverse)
    : mAnimation(anim), mFinishedCallback(std::move(finishedCallback)), mReverse(reverse), mTime(-delay), mDelay(delay)
{
}

AnimationController::~AnimationController()
{
	if(mFinishedCallback)
		mFinishedCallback();

	delete mAnimation;
}

bool AnimationController::update(int deltaTime)
{
	const EsAnimationDelay delay = es_animation_controller_delay(mTime, deltaTime);
	mTime = delay.time;
	if (delay.isWaiting)   // are we still in delay?
		return false;

	const EsAnimationProgress progress = es_animation_controller_progress(mTime, mAnimation->getDuration(), mReverse);
	mAnimation->apply(progress.value);
	return progress.isFinished;
}
