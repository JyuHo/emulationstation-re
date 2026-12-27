#include "components/NinePatchComponent.h"
#include "components/ButtonComponent.h"
#include "components/ComponentGrid.h"
#include "components/RustComponent.h"
#include "components/TextEditComponent.h"
#include "components/TextComponent.h"
#include "es_rust_typing.h"

#include <functional>
#include <string>
#include <vector>

// A window to type a text with a keyboard on the screen. Rust has the keys and what they do:
// rust/es-utils/src/text_keyboard.rs
class GuiTextEditPopupKeyboard : public RustComponent
{
  public:
	GuiTextEditPopupKeyboard(Window* window, const std::string& title, const std::string& initValue,
	    const std::function<void(const std::string&)>& okCallback, bool multiLine, const std::string& acceptBtnText = "OK");

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	void setupLayout(const std::string& title, const std::string& initValue);
	void buildKeyboard();
	void finishLayout();

	std::shared_ptr<ButtonComponent> makeButton(size_t index, const EsTypingKey& key);
	void pressKey(size_t index);
	void updateKeys();   // once shift or alt has changed
	void shiftKeys();

	NinePatchComponent mBackground;
	ComponentGrid mGrid;

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextEditComponent> mText;
	std::shared_ptr<ComponentGrid> mKeyboardGrid;
	std::vector<std::shared_ptr<ButtonComponent>> mKeys;

	std::function<void(const std::string&)> mOkCallback;

	bool mMultiLine;
};
