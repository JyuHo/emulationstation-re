// Extras rendering.
//
// Extras fade and slide between systems using the offsets computed by the
// cursor animation. Only the visible window is rendered so a large library
// does not submit every system background in one frame. Which extras fade, and
// the part of the screen where they are drawn, are decided in Rust: see
// es_rust_extras.h.
#include "views/SystemView.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace
{
	bool isWall(GuiComponent* extra)
	{
		auto image = dynamic_cast<ImageComponent*>(extra);
		return image != nullptr && image->isTiled() && image->getPosition() == Vector3f::Zero() &&
		    image->getSize() == Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	}

	// The extras of a system, as Rust sees them. What they show only matters during a fade
	class SeenExtras
	{
	  public:
		SeenExtras(const std::vector<GuiComponent*>& extras, float lower, float upper, bool isFade)
		    : mShow(extras.size(), EsExtraShow::Yes)
		{
			mValues.reserve(extras.size());
			for (GuiComponent* extra : extras)
			{
				EsExtra seen = {};
				seen.isOut = extra->getZIndex() < lower || extra->getZIndex() >= upper;
				if (!isFade)
				{
					mItems.push_back(seen);
					continue;
				}

				const std::string tag = extra->getTag();
				seen.isStatic = extra->isStaticExtra();
				seen.isBackground = tag == "background" || tag.starts_with("bg-") || tag.starts_with("bg_");
				seen.isWall = isWall(extra);
				if (extra->isKindOf<VideoComponent>() || extra->isKindOf<ImageComponent>())
					seen.kind = EsExtraKind::Picture;
				else if (extra->isKindOf<TextComponent>())
					seen.kind = EsExtraKind::Text;

				mValues.push_back(extra->getValue());
				seen.value = Utils::RustText::view(mValues.back());
				mItems.push_back(seen);
			}
		}

		SeenExtras(const SeenExtras&) = delete;
		SeenExtras& operator=(const SeenExtras&) = delete;

		// How they are drawn when the other ones go
		void replace(SeenExtras& old)
		{
			es_extras_fade(old.view(), view(), old.mShow.data(), mShow.data());
		}

		EsExtraShow show(size_t extra) const
		{
			return mItems[extra].isOut ? EsExtraShow::No : mShow[extra];
		}

	  private:
		EsExtras view() const
		{
			return { mItems.data(), mItems.size() };
		}

		std::vector<std::string> mValues;
		std::vector<EsExtra> mItems;
		std::vector<EsExtraShow> mShow;
	};

	void renderFaded(GuiComponent* extra, const Transform4x4f& trans, float fade)
	{
		const auto opacity = extra->getOpacity();
		extra->setOpacity(fade * opacity);
		extra->render(trans);
		extra->setOpacity(opacity);
	}

	void pushArea(const int32_t* area)
	{
		Renderer::pushClipRect(area[0], area[1], area[2], area[3]);
	}

	// An extra that stays at its place while its system, drawn in "area", moves
	void renderStatic(GuiComponent* extra, const Transform4x4f& trans, const Transform4x4f& systemTrans, const int32_t* area)
	{
		const int32_t screen[] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
		int32_t part[] = { area[0], area[1], area[2], area[3] };
		bool isPart = false;
		if (!es_extras_seen(&systemTrans.translation()[0], screen, part, &isPart))
			return;

		if (isPart)
			pushArea(part);

		extra->render(trans);

		if (isPart)
			Renderer::popClipRect();
	}
}   // namespace

void SystemView::renderExtras(const Transform4x4f& trans, float lower, float upper)
{
	const int cursor = mCarousel.getCursorIndex();
	const int count = static_cast<int>(mEntries.size());
	const auto isSystem = [count](int system)
	{ return system >= 0 && system < count; };
	const auto shift = [this](float systems)
	{ return mExtraTransitionHorizontal ? Vector3f(systems * mSize.x(), 0, 0) : Vector3f(0, systems * mSize.y(), 0); };
	const std::vector<GuiComponent*> none;

	Renderer::pushClipRect(Vector2i::Zero(), Vector2i((int)mSize.x(), (int)mSize.y()));

	SeenExtras selected(isSystem(cursor) ? mEntries.at(cursor).backgroundExtras : none, lower, upper, mExtrasFadeOpacity != 0.0f);
	if (mExtrasFadeOpacity && isSystem(mExtrasFadeOldCursor) && mExtrasFadeOldCursor != cursor)
	{
		const auto& extras = mEntries.at(mExtrasFadeOldCursor).backgroundExtras;
		SeenExtras old(extras, lower, upper, true);
		selected.replace(old);

		Renderer::pushClipRect(Vector2i((int)trans.translation()[0], (int)trans.translation()[1]), Vector2i((int)mSize.x(), (int)mSize.y()));
		for (size_t i = 0; i < extras.size(); ++i)
		{
			if (old.show(i) == EsExtraShow::Fade)
				renderFaded(extras[i], trans, mExtrasFadeOpacity);
			else if (old.show(i) == EsExtraShow::Yes)
				extras[i]->render(trans);
		}
		Renderer::popClipRect();
	}
	else if (mExtrasFadeOpacity)
		selected.replace(selected);   // nothing goes

	for (int i = (int)mExtrasCamOffset; i <= (int)(mExtrasCamOffset + 0.99999f); i++)
	{
		const int index = (i % count + count) % count;
		if (mExtrasFadeOpacity && (index == mExtrasFadeOldCursor || index != cursor))
			continue;

		// Only render selected system when not showing
		if (!isShowing() && index != cursor)
			continue;

		Transform4x4f systemTrans = trans;
		systemTrans.translate(shift(i - mExtrasCamOffset));
		if (!Renderer::isVisibleOnScreen(Renderer::getScreenRect(systemTrans, mSize)))
			continue;

		const int32_t screen[] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
		int32_t area[4];
		es_extras_area(&systemTrans.translation()[0], &mSize[0], screen, mExtraTransitionHorizontal, area);
		pushArea(area);

		const auto& extras = mEntries.at(index).backgroundExtras;
		const SeenExtras other(index == cursor ? none : extras, lower, upper, false);
		const SeenExtras& seen = index == cursor ? selected : other;
		for (size_t j = 0; j < extras.size(); ++j)
		{
			const EsExtraShow show = seen.show(j);
			if (show == EsExtraShow::No)
				continue;

			Transform4x4f extraTrans = systemTrans;
			if (show == EsExtraShow::FadeAndMove && mExtrasFadeMove)
				extraTrans.translate(shift(es_systems_shift(mExtrasFadeOldCursor, cursor, count, mExtrasFadeMove)));

			if (extras[j]->isStaticExtra())
				renderStatic(extras[j], trans, systemTrans, area);
			else if (show == EsExtraShow::Yes)
				extras[j]->render(extraTrans);
			else
				renderFaded(extras[j], extraTrans, 1.0f - mExtrasFadeOpacity);
		}

		Renderer::popClipRect();
	}

	Renderer::popClipRect();
}
