#include "guis/GuiMsgBox.h"

#include "components/ButtonComponent.h"
#include "components/MenuComponent.h"
#include "components/ImageComponent.h"
#include "components/MenuScreen.h"
#include "resources/ResourceManager.h"
#include "LocaleES.h"
#include "TextToSpeech.h"
#include "utils/RustText.h"

// The sizes, the choice of the picture and the button to go back are in Rust: rust/es-utils/src/msg_box.rs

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
    GuiMsgBoxIcon icon)
    : RustComponent(window),
      mBackground(window, ":/frame.png"), mGrid(window, Vector2i(2, 2))

{
	auto theme = ThemeData::getMenuTheme();

	mBackground.setImagePath(theme->Background.path);
	mBackground.setEdgeColor(theme->Background.color);
	mBackground.setCenterColor(theme->Background.centerColor);
	mBackground.setCornerSize(theme->Background.cornerSize);
	mBackground.setPostProcessShader(theme->Background.menuShader);

	mImage = nullptr;

	const EsMessageHints hints = es_message_hints(Utils::RustText::view(text), Utils::RustText::view(name1), Utils::RustText::view(_("YES")),
	    Utils::RustText::view(_("OK")), !name2.empty());
	const std::string imageFile = Utils::RustText::text(es_message_picture(static_cast<EsMessageIcon>(icon), hints));

	const bool hasImage = !imageFile.empty() && ResourceManager::getInstance()->fileExists(imageFile) && !Renderer::isSmallScreen();
	const bool isSmall = Renderer::isSmallScreen();
	const bool isRtl = EsLocale::isRTL();
	const EsMessageLayout layout = es_message_layout(hasImage, isSmall, isRtl);
	if (hasImage)
	{
		mImage = std::make_shared<ImageComponent>(window);
		mImage->setImage(imageFile);
		mImage->setIsLinear(true);
		mImage->setColorShift(theme->Text.color);
		mImage->setOrigin(0.5f, 0.5f);
		const float pictureSize = es_message_picture_size(theme->Text.font->getLetterHeight());
		mImage->setMaxSize(pictureSize, pictureSize);
		mGrid.setEntry(mImage, Vector2i(layout.pictureColumn, 0), false, false);
	}

	mMsg = std::make_shared<TextComponent>(mWindow, text, ThemeData::getMenuTheme()->Text.font, ThemeData::getMenuTheme()->Text.color, static_cast<Alignment>(layout.textAlignment));
	const float margin = es_message_text_margin(Renderer::getScreenWidth());
	mMsg->setPadding(Vector4f(margin, 0, margin, 0));
	mGrid.setEntry(mMsg, Vector2i(layout.textColumn, 0), false, false, Vector2i(layout.textColumns, 1));

	// create the buttons
	mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name1, name1, std::bind(&GuiMsgBox::deleteMeAndCall, this, func1)));
	if(!name2.empty())
		mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name2, name2, std::bind(&GuiMsgBox::deleteMeAndCall, this, func2)));
	if(!name3.empty())
		mButtons.push_back(std::make_shared<ButtonComponent>(mWindow, name3, name3, std::bind(&GuiMsgBox::deleteMeAndCall, this, func3)));

	// the button that is pressed by BUTTON_BACK
	bool refuses[3] = {};
	for (size_t i = 0; i < mButtons.size(); ++i)
	{
		const std::string name = Utils::String::toUpper(mButtons[i]->getText());
		refuses[i] = es_message_is_refusing(Utils::RustText::view(name), Utils::RustText::view(_("OK")), Utils::RustText::view(_("NO")));
	}
	es_message_init(state(), { refuses, mButtons.size() });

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
	const EsMessagePress press = {
		config->getDeviceId() == DEVICE_KEYBOARD,
		config->isConfigured(),
		input.value != 0,
		input.id == SDLK_RETURN || input.id == SDLK_ESCAPE || input.id == SDLK_SPACE,
		config->isMappedTo(BUTTON_BACK, input),
		input.type == TYPE_BUTTON,
	};
	const int button = es_message_button(state(), press);
	if (button >= 0)
	{
		const auto func = mButtons[button]->getPressedFunc();   // it deletes this window
		func();
		return true;
	}

	return RustComponent::input(config, input);
}

void GuiMsgBox::onSizeChanged()
{
	RustComponent::onSizeChanged();

	mGrid.setSize(mSize);

	if (mImage != nullptr)
	{
		const float part = es_message_picture_part(menuScreen(), mImage->getSize().x(), mSize.x(), Renderer::isSmallScreen());
		mGrid.setColWidthPerc(es_message_picture_column(EsLocale::isRTL()), part, true);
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
