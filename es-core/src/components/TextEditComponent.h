#pragma once
#ifndef ES_CORE_COMPONENTS_TEXT_EDIT_COMPONENT_H
#define ES_CORE_COMPONENTS_TEXT_EDIT_COMPONENT_H

#include "components/NinePatchComponent.h"
#include "components/RustComponent.h"
#include "es_rust_label.h"
#include "es_rust_typing.h"

class Font;
class TextCache;

// Used to enter text. Rust has the text, its cursor and what the keys do (rust/es-utils/src/text_field.rs), and this
// class the letters and the keyboard of the system.
class TextEditComponent : public RustComponent
{
  public:
	TextEditComponent(Window* window);

	void textInput(const char* text) override;
	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

	void onFocusGained() override;
	void onFocusLost() override;

	void onSizeChanged() override;

	void setValue(const std::string& val) override;
	std::string getValue() const override;

	bool isEditing() const
	{
		return es_field_is_editing(state());
	}
	inline const std::shared_ptr<Font>& getFont() const { return mFont; }

	void setCursor(size_t pos);

	std::vector<HelpPrompt> getHelpPrompts() override;

	void startEditing();
	void stopEditing();

  private:
	static bool hasAnyKeyPressed();
	static const EsTextCanvas TEXT_CANVAS;

	void onTextChanged();
	void placeCursor(bool isFollowed);   // the text moves to show it if it is followed

	NinePatchComponent mBox;

	std::shared_ptr<Font> mFont;
	std::unique_ptr<TextCache> mTextCache;
};

#endif   // ES_CORE_COMPONENTS_TEXT_EDIT_COMPONENT_H
