#include "guis/GuiMsgBox.h"

#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "components/ImageComponent.h"
#include "components/MenuScreen.h"
#include "resources/ResourceManager.h"
#include "LocaleES.h"
#include "TextToSpeech.h"
#include "utils/RustText.h"

// The sizes and the choice of the picture are in Rust: rust/es-utils/src/msg_box.rs

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text, const std::string& name1, const std::function<void()>& func1, GuiMsgBoxIcon icon) 
	: GuiMsgBox(window, text, name1, func1, "", nullptr, "", nullptr, icon) { }

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text,
	const std::string& name1, const std::function<void()>& func1,
	const std::string& name2, const std::function<void()>& func2,
	GuiMsgBoxIcon icon)
	: GuiMsgBox(window, text, name1, func1, name2, func2, "", nullptr, icon) { }

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text, 
	const std::string& name1, const std::function<void()>& func1,
	const std::string& name2, const std::function<void()>& func2, 
	const std::string& name3, const std::function<void()>& func3,
	GuiMsgBoxIcon icon) : GuiComponent(window),
	mBackground(window, ":/frame.png"), mGrid(window, Vector2i(2, 2))
	
{
	auto theme = ThemeData::getMenuTheme();

	TextToSpeech::getInstance()->say(text);

	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mImage = nullptr;

	const EsMessageHints hints = { text.find('?') != std::string::npos, name1 == _("YES"), name1 == _("OK"), !name2.empty() };
	const std::string imageFile = Utils::RustText::text(es_message_picture(static_cast<EsMessageIcon>(icon), hints));

	if (!imageFile.empty() && ResourceManager::getInstance()->fileExists(imageFile) && !Renderer::isSmallScreen())
	{
		mImage = std::make_shared<ImageComponent>(window);
		mImage->setImage(imageFile);
		mImage->setIsLinear(true);
		mImage->setColorShift(theme->Text.color);
		mImage->setOrigin(0.5f, 0.5f);
		mImage->setMaxSize(theme->Text.font->getLetterHeight() * 2.0f, theme->Text.font->getLetterHeight() * 2.0f);

		if (EsLocale::isRTL())
		  mGrid.setEntry(mImage, Vector2i(1, 0), false, false);
		else
		  mGrid.setEntry(mImage, Vector2i(0, 0), false, false);
	}

	mMsg = std::make_shared<TextComponent>(mWindow, text, ThemeData::getMenuTheme()->Text.font, ThemeData::getMenuTheme()->Text.color, mImage == nullptr || Renderer::isSmallScreen() ? ALIGN_CENTER : (EsLocale::isRTL() ? ALIGN_RIGHT : ALIGN_LEFT)); // CENTER
	mMsg->setPadding(Vector4f(Renderer::getScreenWidth()*0.015f, 0, Renderer::getScreenWidth()*0.015f, 0));
	if (EsLocale::isRTL())
	  mMsg->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	mGrid.setEntry(mMsg, Vector2i((mImage == nullptr || EsLocale::isRTL()) ? 0 : 1, 0), false, false, Vector2i(mImage == nullptr ? 2 : 1, 1));

	// create the buttons
	mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name1, name1, std::bind(&GuiMsgBox::deleteMeAndCall, this, func1)));
	if(!name2.empty())
		mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name2, name2, std::bind(&GuiMsgBox::deleteMeAndCall, this, func2)));
	if(!name3.empty())
		mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name3, name3, std::bind(&GuiMsgBox::deleteMeAndCall, this, func3)));

	// set accelerator automatically (button to press when BUTTON_BACK is pressed)
	if(mButtons.size() == 1)
	{
		mAcceleratorFunc = mButtons.front()->getPressedFunc();
	}
	else if (mButtons.size() > 0)
	{
		for(auto it = mButtons.cbegin(); it != mButtons.cend(); it++)
		{
			if(Utils::String::toUpper((*it)->getText()) == _("OK") || Utils::String::toUpper((*it)->getText()) == _("NO"))
			{
				mAcceleratorFunc = (*it)->getPressedFunc();
				break;
			}
		}

		if (mAcceleratorFunc == nullptr)
			mAcceleratorFunc = mButtons.back()->getPressedFunc();
	}

	// put the buttons into a ComponentGrid
	float buttonsWidth = 0;
	for (auto& button : mButtons)
		buttonsWidth += button->getSize().x();

	// a row that does not fit on screen is stacked instead
	if (es_message_is_stacked(menuScreen(), buttonsWidth))
		mButtonGrid = makeVerticalButtonGrid(mWindow, mButtons);
	else
		mButtonGrid = makeButtonGrid(mWindow, mButtons);

	mGrid.setEntry(mButtonGrid, Vector2i(0, 1), true, false, Vector2i(2, 1), GridFlags::BORDER_TOP);

	const float imageWidth = mImage == nullptr ? 0.0f : mImage->getSize().x();   // its column is taken from the text
	const auto partsNow = [&]() -> EsMessageParts
	{ return { { mMsg->getSize().x(), mMsg->getSize().y() }, { mButtonGrid->getSize().x(), mButtonGrid->getSize().y() }, imageWidth }; };
	EsMessageParts parts = partsNow();
	const float width = es_message_width(menuScreen(), &parts, mImage != nullptr);

	// now that we know width, we can find height
	mMsg->setSize(width - imageWidth, 0);   // mMsg->getSize.y() now returns the proper length
	parts = partsNow();
	float size[2];
	const bool fits = es_message_size(menuScreen(), &parts, width, Font::get(FONT_SIZE_LARGE)->getHeight(), &size);
	setSize(size[0], size[1]);
	if (!fits && mImage != nullptr)
		mMsg->setSize(es_message_whole_text(menuScreen(), imageWidth), 0);

	// center for good measure
	setPosition((Renderer::getScreenWidth() - mSize.x()) / 2.0f, (Renderer::getScreenHeight() - mSize.y()) / 2.0f);

	addChild(&mBackground);
	addChild(&mGrid);

	TextToSpeech::getInstance()->say(text);

	for (const auto& btn : mButtons)
	{
		if (btn->hasFocus())
		{
			TextToSpeech::getInstance()->say(btn->getText(), true);
			break;
		}
	}
}

bool GuiMsgBox::input(InputConfig* config, Input input)
{
	// special case for when GuiMsgBox comes up to report errors before anything has been configured
	if(config->getDeviceId() == DEVICE_KEYBOARD && !config->isConfigured() && input.value && 
		(input.id == SDLK_RETURN || input.id == SDLK_ESCAPE || input.id == SDLK_SPACE))
	{
		mAcceleratorFunc();
		return true;
	}

	/* when it's not configured, allow to remove the message box too to allow the configdevice window a chance */
	if(mAcceleratorFunc && ((config->isMappedTo(BUTTON_BACK, input) && input.value != 0) || (config->isConfigured() == false && input.type == TYPE_BUTTON))) 
	{
		mAcceleratorFunc();
		return true;
	}

	return GuiComponent::input(config, input);
}

void GuiMsgBox::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mGrid.setSize(mSize);

	if (mImage != nullptr)
	{
		const float part = es_message_picture_part(menuScreen(), mImage->getSize().x(), mSize.x(), Renderer::isSmallScreen());
		mGrid.setColWidthPerc(EsLocale::isRTL() ? 1 : 0, part, true);
	}

	mGrid.setRowHeightPerc(1, mButtonGrid->getSize().y() / mSize.y());

	mMsg->setSize(es_message_text_width(menuScreen(), mSize.x()), mGrid.getRowHeight(0));
	mGrid.onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));
}

void GuiMsgBox::deleteMeAndCall(const std::function<void()>& func)
{
	auto funcCopy = func;
	delete this;

	if(funcCopy)
		funcCopy();

}

std::vector<HelpPrompt> GuiMsgBox::getHelpPrompts()
{
	return mGrid.getHelpPrompts();
}
