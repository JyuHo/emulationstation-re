// IList scrolling and input handling. Included by IList.h.

template <typename EntryData, typename UserData>
bool IList<EntryData, UserData>::listInput(int velocity)   // a velocity of 0 = stop scrolling
{
	PowerSaver::lock(velocity == 0);

	bool sendCursorChanged = false;

	// generate an onCursorChanged event in the stopped state when the user lets go of the key
	if (velocity == 0 && mScroll.velocity != 0)
		sendCursorChanged = true;   // onCursorChanged(CURSOR_STOPPED);

	es_list_start(&mScroll, velocity);

	int prevCursor = mCursor;

	if (sendCursorChanged)
		onCursorChanged(CURSOR_STOPPED);
	else
		scroll(mScroll.velocity);

	return (prevCursor != mCursor);
}

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::listUpdate(int deltaTime)
{
	// the speed is updated before the moves, so that isScrolling() is right during the onCursorChanged callbacks
	const int moves = es_list_update(&mScroll, deltaTime, size(), mStyle);
	for (int i = 0; i < moves; i++)
		scroll(mScroll.velocity);
}

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::scroll(int amt)
{
	if (mScroll.velocity == 0 || size() < 2)
		return;

	int cursor = es_list_go(&mScroll, mCursor, amt, size(), mEnds);

	if (amt != 0)
		cursor = onBeforeScroll(cursor, amt > 0 ? 1 : -1);

	if (cursor != mCursor)
		onScroll(std::abs(amt));

	mCursor = cursor;

	LOG(LogDebug) << "onCursorChanged >> " << mScroll.tier;

	if (Settings::ScrollLoadMedias())
		onCursorChanged(CURSOR_STOPPED);
	else
		onCursorChanged((mScroll.tier > 0) ? CURSOR_SCROLLING : CURSOR_STOPPED);
}
