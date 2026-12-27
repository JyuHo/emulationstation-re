#include "guis/GuiMetaDataEd.h"

#include "LocaleES.h"

bool GuiMetaDataEd::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	const bool isStart = config->isMappedTo("start", input);
	if (input.value != 0 && (config->isMappedTo(BUTTON_BACK, input) || isStart))
	{
		close(isStart);
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiMetaDataEd::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mGrid.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}

bool GuiMetaDataEd::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult)
		pResult->push_back(this);   // Always return this as it's a fake fullscreen, so we always have click events
	GuiComponent::hitTest(x, y, parentTransform, pResult);
	return true;
}

bool GuiMetaDataEd::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mBackground.isMouseOver())
	{
		close(false);
		return true;
	}

	return (button == 1);
}
