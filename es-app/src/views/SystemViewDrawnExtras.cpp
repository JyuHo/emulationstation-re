#include "views/SystemViewDrawnExtras.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/VideoComponent.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"

// Tells Rust which extras are the same for two systems, so that only those that change fade.

namespace
{
	bool isWall(GuiComponent* extra)
	{
		auto image = dynamic_cast<ImageComponent*>(extra);
		if (image == nullptr)
			return false;

		const auto position = image->getPosition();
		const auto size = image->getSize();
		return es_final_is_wall_extra(image->isTiled(), position.x(), position.y(), position.z(), size.x(), size.y(),
		    (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	}

	bool isBackground(const std::string& tag)
	{
		return es_final_is_background_extra(Utils::RustText::view(tag));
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
