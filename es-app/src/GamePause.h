#pragma once
#ifndef ES_APP_GAME_PAUSE_H
#define ES_APP_GAME_PAUSE_H

// When the game under the control center is stopped.
//
// A stopped game does not read its pads, and the kernel only keeps the last events of each: the sticks of a pad at rest
// fill that in a second. A button held at that time would stay held for the emulator, and RetroArch refuses every other
// button while it believes that the hotkey is held. So the game stops once it has seen all the buttons released.
class GamePause
{
  public:
	enum class Order
	{
		Nothing,
		Stop,
		Resume
	};

	// isHeld: a button of a pad is held now. elapsed: the milliseconds since the last call.
	Order follow(bool isWanted, bool isHeld, int elapsed)
	{
		if (!isWanted)
		{
			const bool wasStopped = mIsStopped;
			*this = GamePause();
			return wasStopped ? Order::Resume : Order::Nothing;
		}
		if (mIsStopped)
			return Order::Nothing;

		mWaited += elapsed;
		mReleased = mIsFree && !isHeld ? mReleased + elapsed : 0;
		mIsFree = !isHeld;
		if (mReleased < SEEN && mWaited < TOO_LONG)
			return Order::Nothing;
		mIsStopped = true;
		return Order::Stop;
	}

  private:
	static constexpr int SEEN = 50;         // the game reads its pads at each of its frames: this is more than two
	static constexpr int TOO_LONG = 2000;   // a switch of a wheel or of a stick can stay on: the game stops anyway

	bool mIsStopped = false;
	bool mIsFree = false;
	int mReleased = 0;
	int mWaited = 0;
};

#endif   // ES_APP_GAME_PAUSE_H
