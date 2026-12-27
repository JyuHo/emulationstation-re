#pragma once
#ifndef ES_CORE_COMPONENTS_COMPONENT_TAB_H
#define ES_CORE_COMPONENTS_COMPONENT_TAB_H

#include "IList.h"
#include "LocaleES.h"
#include "es_rust_strip.h"

struct ComponentTabElement
{
	ComponentTabElement(const std::shared_ptr<GuiComponent>& cmp = nullptr, bool resize_h = true, bool inv = true)
		: component(cmp), resize_height(resize_h), invert_when_selected(inv) { };

	std::shared_ptr<GuiComponent> component;
	bool resize_height;
	bool invert_when_selected;
};

struct ComponentTabItem
{
	std::vector<ComponentTabElement> elements;

	inline void addElement(const std::shared_ptr<GuiComponent>& component, bool resize_width, bool invert_when_selected = true)
	{
		if (EsLocale::isRTL())
			elements.insert(elements.begin(), ComponentTabElement(component, resize_width, invert_when_selected));
		else
			elements.push_back(ComponentTabElement(component, resize_width, invert_when_selected));
	}
};

// The place of the tabs, the mouse and what is drawn around them are written in Rust: rust/es-utils/src/menu_strip.rs
class ComponentTab : public IList<ComponentTabItem, std::string>
{
public:
	ComponentTab(Window* window);

	void addTab(const std::string& label, const std::string& value = "", bool setCursorHere = false);
	void addTab(const ComponentTabItem& row, const std::string& value = "", bool setCursorHere = false);

	void textInput(const char* text) override;
	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	void onSizeChanged() override;
	void onFocusGained() override;
	void onFocusLost() override;

	bool moveCursor(int amt);
	inline int getCursorId() const
	{
		return mCursor;
	}

	inline void setCursorChangedCallback(const std::function<void(CursorState state)>& callback) { mCursorChangedCallback = callback; };
	inline const std::function<void(CursorState state)>& getCursorChangedCallback() const { return mCursorChangedCallback; };

	bool onMouseClick(int button, bool pressed, int x, int y) override;
	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;

protected:
	void onCursorChanged(const CursorState& state) override;

private:
  void updateTabs();   // tells them to Rust
  void updateElementPosition(const ComponentTabItem& row);
  void updateElementSize(const ComponentTabItem& row);

  float getTabWidth(const ComponentTabItem& row) const;

  std::function<void(CursorState state)> mCursorChangedCallback;
};

#endif // ES_CORE_COMPONENTS_COMPONENT_LIST_H
