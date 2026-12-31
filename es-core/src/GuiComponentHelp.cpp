#include "GuiComponent.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

void GuiComponent::updateHelpPrompts()
{
	if (getParent())
	{
		getParent()->updateHelpPrompts();
		return;
	}

	if (es_components_help_updates_current(mWindow->peekGui() == this, Utils::RustText::view(getTag())))
	{
		std::vector<HelpPrompt> prompts = getHelpPrompts();
		mWindow->setHelpPrompts(prompts, getHelpStyle());
	}
}

HelpStyle GuiComponent::getHelpStyle()
{
	HelpStyle style = HelpStyle();

	if (ThemeData::getDefaultTheme() != nullptr)
	{
		std::shared_ptr<ThemeData> theme = std::shared_ptr<ThemeData>(ThemeData::getDefaultTheme(), [](ThemeData*) {});
		style.applyTheme(theme, "system");
	}

	return style;
}
