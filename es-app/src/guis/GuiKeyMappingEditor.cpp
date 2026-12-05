#include "guis/GuiKeyMappingEditor.h"
#include "views/UIModeController.h"

GuiKeyMappingEditor::GuiKeyMappingEditor(Window* window, IKeyboardMapContainer* mapping, bool editable)
    : GuiComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 4))
{
	initMappingNames();

	mEditable = editable;
	if (!UIModeController::getInstance()->isUIModeFull())
		mEditable = false;

	mPlayer = 0;
	mMapping = mapping->getKeyboardMapping();
	mDirty = false;

	setupUI();

	loadList(false);
	centerWindow();
}
