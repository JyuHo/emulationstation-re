#include "guis/GuiInfoPopup.h"

#include "components/ComponentGrid.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"

// The text is measured before the layout, so that the frame can be capped to the screen and the popup can fade in and
// out without reflowing the message.
// NOLINTNEXTLINE
GuiInfoPopup::GuiInfoPopup(Window* window, std::string message, int duration, Align align)
    : RustComponent(window), mAlign(align), mMessage(message)
{
	auto theme = ThemeData::getMenuTheme();

	TextToSpeech::getInstance()->say(message, true);

	std::shared_ptr<TextComponent> s = std::make_shared<TextComponent>(mWindow,
	    "",
	    Font::get(FONT_SIZE_MINI),
	    theme->Text.color,
	    ALIGN_CENTER);

	// we do this to force the text container to resize and return an actual expected popup size
	s->setSize(0, 0);
	s->setText(message);

	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	float text[2] = { s->getSize().x(), s->getSize().y() };
	float box[2];
	es_popup_init(state(), &screen, duration, &text, &box);
	mSize = Vector2f(box[0], box[1]);
	if (text[0] != s->getSize().x() || text[1] != s->getSize().y())
		s->setSize(text[0], text[1]);

	float place[2];
	es_popup_place(state(), align == Align::RIGHT, &place);
	setPosition(place[0], place[1], 0);

	mFrame = new NinePatchComponent(window);
	mFrame->setImagePath(theme->Background.path);
	mFrame->setEdgeColor(theme->Background.color);
	mFrame->setCenterColor(theme->Background.centerColor);
	mFrame->setCornerSize(theme->Background.cornerSize);
	mFrame->setPostProcessShader(theme->Background.menuShader, false);
	mFrame->fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
	addChild(mFrame);

	mGrid = new ComponentGrid(window, Vector2i(1, 3));
	mGrid->setSize(mSize);
	mGrid->setEntry(s, Vector2i(0, 1), false, true);
	addChild(mGrid);
}

void GuiInfoPopup::render(const Transform4x4f& /*parentTrans*/)
{
	// it has its place on the window, not on the view
	RustComponent::render(Transform4x4f::Identity());
}

void GuiInfoPopup::update(int deltaTime)
{
	RustComponent::update(deltaTime);

	const EsNotificationLook now = es_popup_wait(state(), (int)SDL_GetTicks());
	if (!now.isRunning)
		return;

	setOpacity(now.opacity);
	setScale(now.opacity / 255.0f);
}
