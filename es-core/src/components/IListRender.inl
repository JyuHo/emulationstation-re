// IList title-overlay rendering. Included by IList.h.

template <typename EntryData, typename UserData>
void IList<EntryData, UserData>::listRenderTitleOverlay(const Transform4x4f& /*trans*/)
{
	if (size() == 0 || !mTitleOverlayFont || mScroll.letters == 0)
		return;

	// we don't bother caching this because it's only two letters and will change pretty much every frame if we're scrolling
	std::string text;
	es_list_letters(Utils::RustText::view(getSelectedName()), &text, Utils::RustText::append);

	Vector2f off = mTitleOverlayFont->sizeText(text);
	off[0] = (Renderer::getScreenWidth() - off.x()) * 0.5f;
	off[1] = (Renderer::getScreenHeight() - off.y()) * 0.5f;

	Transform4x4f identTrans = Transform4x4f::Identity();

	mGradient.setOpacity(mScroll.letters);
	mGradient.render(identTrans);

	TextCache* cache = mTitleOverlayFont->buildTextCache(text, off.x(), off.y(), 0xFFFFFF00 | mScroll.letters);
	mTitleOverlayFont->renderTextCache(cache);   // relies on mGradient's render for Renderer::setMatrix()
	delete cache;
}
