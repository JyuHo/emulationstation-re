#include "views/SystemViewDrawnExtras.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

// Tells Rust which extras are the same for two systems, so that only those that change fade.

namespace
{
	bool isWall(GuiComponent* extra)
	{
		auto image = dynamic_cast<ImageComponent*>(extra);
		return image != nullptr && image->isTiled() && image->getPosition() == Vector3f::Zero() &&
		    image->getSize() == Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	}

	bool isBackground(const std::string& tag)
	{
		return tag == "background" || tag.starts_with("bg-") || tag.starts_with("bg_");
	}

	EsExtraKind kindOf(GuiComponent* extra)
	{
		if (extra->isKindOf<VideoComponent>() || extra->isKindOf<ImageComponent>())
			return EsExtraKind::Picture;
		return extra->isKindOf<TextComponent>() ? EsExtraKind::Text : EsExtraKind::Other;
	}
}   // namespace

DrawnExtras::DrawnExtras(const std::vector<GuiComponent*>& extras, bool isFade)
{
	mValues.reserve(extras.size());
	mItems.reserve(extras.size());
	for (GuiComponent* extra : extras)
	{
		EsExtra seen = {};
		seen.layer = extra->getZIndex();
		seen.isStatic = extra->isStaticExtra();
		if (isFade)
		{
			mValues.push_back(extra->getValue());
			seen.value = Utils::RustText::view(mValues.back());
			seen.kind = kindOf(extra);
			seen.isBackground = isBackground(extra->getTag());
			seen.isWall = isWall(extra);
		}
		mItems.push_back(seen);
	}
}
