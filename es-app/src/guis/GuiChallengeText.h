#pragma once
#ifndef ES_APP_GUIS_GUI_CHALLENGE_TEXT_H
#define ES_APP_GUIS_GUI_CHALLENGE_TEXT_H

#include "challenges/Challenge.h"

#include <memory>
#include <optional>
#include <string>

class TextComponent;
class Window;

// What the list of the challenges and the page of a challenge both show
namespace GuiChallengeText
{
	std::shared_ptr<TextComponent> makeText(Window* window, const std::string& text);
	std::string rules(const Challenge& challenge);      // what to do, in the language of the player when it comes with ES
	std::string describe(const Challenge& challenge);   // its system and its dates
	std::string systemName(const Challenge& challenge);
	std::optional<ChallengeRun> bestRun(const Challenge& challenge);
}   // namespace GuiChallengeText

#endif   // ES_APP_GUIS_GUI_CHALLENGE_TEXT_H
