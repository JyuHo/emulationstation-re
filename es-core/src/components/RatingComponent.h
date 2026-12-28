#pragma once
#ifndef ES_APP_COMPONENTS_RATING_COMPONENT_H
#define ES_APP_COMPONENTS_RATING_COMPONENT_H

#include "components/RustThemeComponent.h"

class TextureResource;

// The stars of a game, for the classes that are still in C++. They are written in Rust: rust/es-utils/src/rating.rs
// A side of its size that is 0 follows the other one.
class RatingComponent : public RustThemeComponent
{
  public:
	explicit RatingComponent(Window* window);

	std::string getThemeTypeName() override { return "rating"; }

	std::string getValue() const override;
	void setValue(const std::string& value) override;   // from 0 to 1

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;
	bool bindTexture(int number) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	std::shared_ptr<TextureResource> mTextures[2];   // the stars that are filled, then the other ones
};

#endif   // ES_APP_COMPONENTS_RATING_COMPONENT_H
