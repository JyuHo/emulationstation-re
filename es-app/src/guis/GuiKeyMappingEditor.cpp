#include "guis/GuiKeyMappingEditor.h"
#include "Window.h"
#include "views/UIModeController.h"

GuiKeyMappingEditor::GuiKeyMappingEditor(Window* window, IKeyboardMapContainer* mapping, bool editable)
    : GuiComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 4)), mMapping(mapping->getKeyboardMapping()), mPlayer(0), mDirty(false)
{
	mEditable = editable && UIModeController::getInstance()->isUIModeFull();

	initMappingNames();
	setupUI();
	loadList(false);   // centers the window too
}

GuiKeyMappingEditor::~GuiKeyMappingEditor()
{
	mWindow->unregisterPostedFunctions(this);   // see addMouseMappingRow
}
