#include "guis/GuiInfoPopup.h"

#include "components/ComponentGrid.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"

// Short-lived toast shown at the top of the screen. The text is measured before
// layout so the frame can be capped to the screen and the popup can fade in and
// out without reflowing the message.
// NOLINTNEXTLINE
GuiInfoPopup::GuiInfoPopup(Window* window, std::string message, int duration, Align align)
    : GuiComponent(window), mAlign(align), mMessage(message), mDuration(duration)
{
	auto theme = ThemeData::getMenuTheme();

	TextToSpeech::getInstance()->say(message, true);

	mFrame = new NinePatchComponent(window);
	float maxWidth = Renderer::getScreenWidth() * 0.9f;
	float maxHeight = Renderer::getScreenHeight() * 0.2f;

	std::shared_ptr<TextComponent> s = std::make_shared<TextComponent>(mWindow,
	    "",
	    Font::get(FONT_SIZE_MINI),
	    theme->Text.color,
	    ALIGN_CENTER);

	// we do this to force the text container to resize and return an actual expected popup size
	s->setSize(0, 0);
	s->setText(message);
	mSize = s->getSize();

	// confirm the size isn't larger than the screen width, otherwise cap it
	if (mSize.x() > maxWidth)
	{
		s->setSize(maxWidth, mSize[1]);
		mSize[0] = maxWidth;
	}
	if (mSize.y() > maxHeight)
	{
		s->setSize(mSize[0], maxHeight);
		mSize[1] = maxHeight;
	}

	// add a padding to the box
	int paddingX = (int)(Renderer::getScreenWidth() * 0.03f);
	int paddingY = (int)(Renderer::getScreenHeight() * 0.02f);
	mSize[0] = mSize.x() + paddingX;
	mSize[1] = mSize.y() + paddingY;

	float posX = align == Align::RIGHT
	    ? Renderer::getScreenWidth() * 0.98f - mSize.x()
	    : Renderer::getScreenWidth() * 0.5f - mSize.x() * 0.5f;
	float posY = Renderer::getScreenHeight() * 0.02f;

	setPosition(posX, posY, 0);

	mFrame->setImagePath(theme->Background.path);
	mFrame->setEdgeColor(theme->Background.color);
	mFrame->setCenterColor(theme->Background.centerColor);
	mFrame->setCornerSize(theme->Background.cornerSize);
	mFrame->setPostProcessShader(theme->Background.menuShader, false);
	mFrame->fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
	addChild(mFrame);

	// we only init the actual time when we first start to render
	mStartTime = 0;

	mGrid = new ComponentGrid(window, Vector2i(1, 3));
	mGrid->setSize(mSize);
	mGrid->setEntry(s, Vector2i(0, 1), false, true);
	addChild(mGrid);
}

void GuiInfoPopup::render(const Transform4x4f& /*parentTrans*/)
{
	if (!mLook.isRunning)
		return;

	// we use identity as we want to render on a specific window position, not on the view
	Transform4x4f trans = getTransform() * Transform4x4f::Identity();

	Renderer::setMatrix(trans);
	renderChildren(trans);
}

void GuiInfoPopup::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	int curTime = SDL_GetTicks();

	// we only init the actual time when we first start to render
	if (mStartTime == 0)
		mStartTime = curTime;

	mLook = es_message_look(curTime - mStartTime, mDuration);
	if (!mLook.isRunning)
		return;

	setOpacity(mLook.opacity);
	setScale(mLook.opacity / 255.0f);
}
