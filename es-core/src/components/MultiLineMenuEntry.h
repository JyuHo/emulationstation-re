#pragma once

#include <string>
#include "components/ComponentGrid.h"

struct EsMultiLine;
class TextComponent;
class Window;

class MultiLineMenuEntry : public ComponentGrid
{
public:
	MultiLineMenuEntry(Window* window, const std::string& text, const std::string& substring, bool multiLine = false);
	~MultiLineMenuEntry() override;

	void setColor(unsigned int color) override;
	void onSizeChanged() override;
	void onFocusGained() override;
	void onFocusLost() override;

	std::string getDescription();
	void setDescription(const std::string& description);

protected:
  EsMultiLine* mState;
  std::shared_ptr<TextComponent> mText;
  std::shared_ptr<TextComponent> mSubstring;
};
