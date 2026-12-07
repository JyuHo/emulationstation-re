// IList scrolling and input handling. Included by IList.h.

template <typename EntryData, typename UserData>
bool IList<EntryData, UserData>::listInput(int velocity)   // a velocity of 0 = stop scrolling
{
	PowerSaver::lock(velocity == 0);

	bool sendCursorChanged = false;

	// generate an onCursorChanged event in the stopped state when the user lets go of the key
	if (velocity == 0 && mScrollVelocity != 0)
		sendCursorChanged = true;   // onCursorChanged(CURSOR_STOPPED);

	mScrollVelocity = velocity;
	mScrollTier = 0;
	mScrollTierAccumulator = 0;
	mScrollCursorAccumulator = 0;

	int prevCursor = mCursor;

	if (sendCursorChanged)
		onCursorChanged(CURSOR_STOPPED);
	else
		scroll(mScrollVelocity);

	return (prevCursor != mCursor);
}

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::listUpdate(int deltaTime)
{
	// update the title overlay opacity
	const int dir = (mScrollTier >= mTierList.count - 1) ? 1 : -1;   // fade in if scroll tier is >= 1, otherwise fade out
	int op = mTitleOverlayOpacity + deltaTime * dir;                 // we just do a 1-to-1 time -> opacity, no scaling
	if (op >= 255)
		mTitleOverlayOpacity = 255;
	else if (op <= 0)
		mTitleOverlayOpacity = 0;
	else
		mTitleOverlayOpacity = (unsigned char)op;

	if (mScrollVelocity == 0 || size() < 2)
		return;

	mScrollCursorAccumulator += deltaTime;
	mScrollTierAccumulator += deltaTime;

	// we delay scrolling until after scroll tier has updated so isScrolling() returns accurately during onCursorChanged callbacks
	// we don't just do scroll tier first because it would not catch the scrollDelay == tier length case
	int scrollCount = 0;
	while (mScrollCursorAccumulator >= mTierList.tiers[mScrollTier].scrollDelay)
	{
		mScrollCursorAccumulator -= mTierList.tiers[mScrollTier].scrollDelay;
		scrollCount++;
	}

	// are we ready to go even FASTER?
	while (mScrollTier < mTierList.count - 1 && mScrollTierAccumulator >= mTierList.tiers[mScrollTier].length)
	{
		mScrollTierAccumulator -= mTierList.tiers[mScrollTier].length;
		mScrollTier++;
	}

	// actually perform the scrolling
	for (int i = 0; i < scrollCount; i++)
		scroll(mScrollVelocity);
}

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::scroll(int amt)
{
	if (mScrollVelocity == 0 || size() < 2)
		return;

	int cursor = mCursor + amt;
	int absAmt = amt < 0 ? -amt : amt;

	// stop at the end if we've been holding down the button for a long time or
	// we're scrolling faster than one item at a time (e.g. page up/down)
	// otherwise, loop around
	if ((mLoopType == LIST_PAUSE_AT_END && (mScrollTier > 0 || absAmt > 1)) ||
	    mLoopType == LIST_NEVER_LOOP)
	{
		if (cursor < 0)
		{
			cursor = 0;
			mScrollVelocity = 0;
			mScrollTier = 0;
		}
		else if (cursor >= size())
		{
			cursor = size() - 1;
			mScrollVelocity = 0;
			mScrollTier = 0;
		}
	}
	else
	{
		while (cursor < 0)
			cursor += size();
		while (cursor >= size())
			cursor -= size();
	}

	if (amt != 0)
		cursor = onBeforeScroll(cursor, amt > 0 ? 1 : -1);

	if (cursor != mCursor)
		onScroll(absAmt);

	mCursor = cursor;

	LOG(LogDebug) << "onCursorChanged >> " << mScrollTier;

	if (Settings::ScrollLoadMedias())
		onCursorChanged(CURSOR_STOPPED);
	else
		onCursorChanged((mScrollTier > 0) ? CURSOR_SCROLLING : CURSOR_STOPPED);
}
