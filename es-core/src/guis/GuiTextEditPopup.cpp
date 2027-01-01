#include "guis/GuiTextEditPopup.h"

#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "LocaleES.h"
#include "components/TextEditComponent.h"
#include "es_rust_text_popup.h"
#include "renderers/Renderer.h"

GuiTextEditPopup::GuiTextEditPopup(Window* window, const std::string& title, const std::string& initValue,
    const std::function<void(const std::string&)>& okCallback, bool multiLine, const char* acceptBtnText)
    : GuiComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 3))
{
	setTag("popup");

	auto theme = ThemeData::getMenuTheme();
	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	addChild(&mBackground);
	addChild(&mGrid);

	mTitle = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(title), theme->Title.font, theme->Title.color, ALIGN_CENTER);

	mText = std::make_shared<TextEditComponent>(mWindow);
	mText->setValue(initValue);

	if(!multiLine)
		mText->setCursor(initValue.size());

	std::vector< std::shared_ptr<ButtonComponent> > buttons;
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, acceptBtnText, acceptBtnText, [this, okCallback] { okCallback(mText->getValue()); delete this; }));
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("RESET"), _("RESET"), [this, okCallback] { okCallback(""); delete this; }));
	buttons.push_back(std::make_shared<ButtonComponent>(mWindow, _("CANCEL"), _("DISCARD CHANGES"), [this]
	    { delete this; }));

	mButtonGrid = makeButtonGrid(mWindow, buttons);

	mGrid.setEntry(mTitle, Vector2i(0, 0), false, true);
	mGrid.setEntry(mText, Vector2i(0, 1), true, false, Vector2i(1, 1), GridFlags::BORDER_TOP | GridFlags::BORDER_BOTTOM);
	mGrid.setEntry(mButtonGrid, Vector2i(0, 2), true, false);

	const EsMenuScreen screen = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const EsTextPopupLayout layout = es_text_popup_layout(screen, mTitle->getFont()->getHeight(), mText->getFont()->getHeight(), mButtonGrid->getSize().y(), multiLine);
	mText->setSize(0, layout.textHeight);

	setSize(layout.size[0], layout.size[1]);
	setPosition(layout.position[0], layout.position[1]);
}

void GuiTextEditPopup::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	const EsTextPopupResize resize = es_text_popup_resize(mSize.x(), mSize.y(), mTitle->getFont()->getHeight(), mButtonGrid->getSize().y());
	mText->setSize(resize.textWidth, mText->getSize().y());

	// update grid
	mGrid.setRowHeightPerc(0, resize.titleRow);
	mGrid.setRowHeightPerc(2, resize.buttonsRow);
	mGrid.setSize(mSize);
}

bool GuiTextEditPopup::input(InputConfig* config, Input input)
{
	if(GuiComponent::input(config, input))
		return true;

	// pressing back when not text editing closes us
	if (es_text_popup_closes_on_back(config->isMappedTo(BUTTON_BACK, input), input.value))
	{
		delete this;
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiTextEditPopup::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mGrid.getHelpPrompts();
	es_text_popup_help_prompts(false, false, &prompts, [](void* out, EsTextPopupPrompt)
	    { static_cast<std::vector<HelpPrompt>*>(out)->push_back(HelpPrompt(BUTTON_BACK, _("BACK"))); });
	return prompts;
}
