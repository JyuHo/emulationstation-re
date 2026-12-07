// IList title-overlay rendering. Included by IList.h.

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::listRenderTitleOverlay(const Transform4x4f& /*trans*/)
{
	if (size() == 0 || !mTitleOverlayFont || mTitleOverlayOpacity == 0)
		return;

	// we don't bother caching this because it's only two letters and will change pretty much every frame if we're scrolling
	// const std::string text = getSelectedName().size() >= 2 ? getSelectedName().substr(0, 2) : "??";

	const std::string source = getSelectedName();

	std::string text;

	int count = 0;
	size_t i = 0;
	while (i < source.length())
	{
		int unicode = Utils::String::chars2Unicode(source, i);   // advances i
		text += Utils::String::unicode2Chars(unicode);

		//  three+ byte character
		if (unicode >= 0x800)
			break;

		count++;
		if (count == 2)
			break;
	}

	if (text.empty())
		text = "??";

	Vector2f off = mTitleOverlayFont->sizeText(text);
	off[0] = (Renderer::getScreenWidth() - off.x()) * 0.5f;
	off[1] = (Renderer::getScreenHeight() - off.y()) * 0.5f;

	Transform4x4f identTrans = Transform4x4f::Identity();

	mGradient.setOpacity(mTitleOverlayOpacity);
	mGradient.render(identTrans);

	TextCache* cache = mTitleOverlayFont->buildTextCache(text, off.x(), off.y(), 0xFFFFFF00 | mTitleOverlayOpacity);
	mTitleOverlayFont->renderTextCache(cache);   // relies on mGradient's render for Renderer::setMatrix()
	delete cache;
}
