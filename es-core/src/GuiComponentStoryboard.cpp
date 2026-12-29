// The storyboards of the themes: they are played in Rust (anim/StoryPlayer.h).
#include "GuiComponent.h"

#include "anim/StoryPlayer.h"
#include "es_rust_storyboards.h"
#include "ThemeElement.h"
#include "utils/RustText.h"

using Utils::RustText::view;

bool GuiComponent::storyBoardExists(const std::string& name, const std::string& propertyName)
{
	return es_storyboards_have(mStoryboards.get(), view(name), view(propertyName));
}

bool GuiComponent::hasStoryBoard(const std::string& name, bool compareEmptyName)
{
	if (!mStoryPlayer)
		return false;

	return (name.empty() && !compareEmptyName) || es_story_player_is_for(mStoryPlayer.get(), view(name));
}

bool GuiComponent::currentStoryBoardHasProperty(const std::string& propertyName)
{
	return mStoryPlayer && es_story_player_moves(mStoryPlayer.get(), mStoryboards.get(), view(propertyName));
}

bool GuiComponent::isStoryBoardRunning(const std::string& name)
{
	return hasStoryBoard(name) && es_story_player_is_playing(mStoryPlayer.get());
}

bool GuiComponent::selectStoryboard(const std::string& name)
{
	if (hasStoryBoard(name, true))
		return true;

	if (!GuiComponent::storyBoardExists(name))   // a template also answers for its children
		return false;

	closeStoryPlayer();
	mStoryPlayer = makeStoryPlayer(mStoryboards, name, this);
	return true;
}

bool GuiComponent::applyStoryboard(const ThemeData::ThemeElement* elem, const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	closeStoryPlayer();
	mStoryboards = elem->storyboards;
	return selectStoryboard(name);
}

void GuiComponent::closeStoryPlayer()
{
	startStoryPlayer();
	mStoryPlayer.reset();
}

void GuiComponent::startStoryPlayer()
{
	if (mStoryPlayer)
		es_story_player_start(mStoryPlayer.get());
}

void GuiComponent::startStoryboard()
{
	startStoryPlayer();
}

void GuiComponent::pauseStoryboard()
{
	if (mStoryPlayer)
		es_story_player_pause(mStoryPlayer.get());
}

void GuiComponent::deselectStoryboard(bool restoreinitialProperties)
{
	if (!mStoryPlayer)
		return;

	if (!restoreinitialProperties)
		es_story_player_forget_initial(mStoryPlayer.get());

	es_story_player_stop(mStoryPlayer.get());
	closeStoryPlayer();
}

void GuiComponent::enableStoryboardProperty(const std::string& name, bool enable)
{
	if (mStoryPlayer)
		es_story_player_enable(mStoryPlayer.get(), view(name), enable);
}

bool GuiComponent::updatePendingStoryboards(int deltaTime, bool alreadyUpdated)
{
	bool running = false;
	if (mStoryPlayer && es_story_player_is_ending(mStoryPlayer.get()))
		running = alreadyUpdated || es_story_player_update(mStoryPlayer.get(), deltaTime);

	for (auto child : mChildren)
		running |= child->updatePendingStoryboards(deltaTime, alreadyUpdated);

	return running;
}
