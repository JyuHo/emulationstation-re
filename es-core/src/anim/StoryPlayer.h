#pragma once
#ifndef ES_CORE_ANIM_STORY_PLAYER_H
#define ES_CORE_ANIM_STORY_PLAYER_H

#include <memory>
#include <string>

class GuiComponent;
struct EsStoryboards;
struct EsStoryPlayer;

// The storyboards of an element of a theme. Its components share them
using Storyboards = std::shared_ptr<const EsStoryboards>;

// Plays a storyboard on a component, in Rust: es-utils/src/story_player.rs
struct CloseStoryPlayer
{
	void operator()(const EsStoryPlayer* player) const;
};
using StoryPlayer = std::unique_ptr<const EsStoryPlayer, CloseStoryPlayer>;

Storyboards takeStoryboards(EsStoryboards* storyboards);   // that Rust gives
Storyboards copyStoryboards(const Storyboards& storyboards);
StoryPlayer makeStoryPlayer(const Storyboards& storyboards, const std::string& event, GuiComponent* component);

#endif   // ES_CORE_ANIM_STORY_PLAYER_H
