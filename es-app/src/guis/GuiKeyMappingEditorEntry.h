#pragma once

#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "KeyboardMapping.h"

// The buttons of a row: their pictures, and their names
struct KeyMappingEditorSigns
{
	std::vector<std::string> pictures;
	std::string label;
};

// One mapping row: action icon(s), action label, current targets and an
// optional description. The grid uses five columns for a single action and six
// for a combination.
class GuiKeyMappingEditorEntry : public ComponentGrid
{
  public:
	GuiKeyMappingEditorEntry(Window* window, const KeyMappingEditorSigns& signs, const KeyMappingFile::KeyMapping& mapping);
	void setColor(unsigned int color) override;

  private:
	void layoutColumns();

	std::shared_ptr<ImageComponent> mImage;
	std::shared_ptr<ImageComponent> mImageCombi;
	std::shared_ptr<TextComponent> mText;
	std::shared_ptr<TextComponent> mTargetText;
	std::shared_ptr<TextComponent> mDescription;
};
