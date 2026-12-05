#pragma once

#include "KeyMappingEditorTypes.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "KeyboardMapping.h"

// One mapping row: action icon(s), action label, current targets and an
// optional description. The grid uses five columns for a single action and six
// for a combination.
class GuiKeyMappingEditorEntry : public ComponentGrid
{
  public:
	GuiKeyMappingEditorEntry(Window* window, const MappingInfo& trigger, const KeyMappingFile::KeyMapping& target);
	void setColor(unsigned int color) override;

  private:
	void layoutColumns();

	std::shared_ptr<ImageComponent> mImage;
	std::shared_ptr<ImageComponent> mImageCombi;
	std::shared_ptr<TextComponent> mText;
	std::shared_ptr<TextComponent> mTargetText;
	std::shared_ptr<TextComponent> mDescription;

	MappingInfo mMappingInfo;
	KeyMappingFile::KeyMapping mTarget;
};
