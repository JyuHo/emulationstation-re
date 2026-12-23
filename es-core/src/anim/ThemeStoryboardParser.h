#pragma once
#ifndef ES_CORE_ANIM_THEME_STORYBOARD_PARSER_H
#define ES_CORE_ANIM_THEME_STORYBOARD_PARSER_H

#include "anim/ThemeStoryboard.h"

// Parsing helpers for ThemeStoryboard::fromXmlNode. They live in separate
// units so the storyboard dispatcher stays small; each one keeps the exact
// semantics of the original property switch.
ThemeAnimation* cloneStoryboardAnimation(const ThemeAnimation* source);

ThemeAnimation* createStoryboardAnimation(ThemeData::ElementPropertyType type, const Utils::Xml::Node& node,
    const std::string& relativePath, const ThemeVariables& variables);

void applyStoryboardAttributes(ThemeAnimation* animation, const Utils::Xml::Node& node);

ThemeAnimation* createStoryboardSound(const Utils::Xml::Node& node, const ThemeVariables& variables,
    const std::string& relativePath);

// Parses the storyboard-level repeat/repeatAt attributes.
void parseStoryboardRepeat(const Utils::Xml::Node& root, const ThemeVariables& variables, int& repeat, int& repeatAt);

#endif
