#pragma once

// The choices of DetailedContainer (handleStoryBoard, hasActivationStoryboard and updateAppearance) and of
// DetailedContainerHost (updateControls and update) before the Rust port, for details_motion_parity_tests.cpp. What
// they did is given back in a text.

#include <set>
#include <string>

namespace OldDetailsMotion
{
	struct Component
	{
		std::set<std::string> storyboards;
		bool isUnnamedChosen;

		bool storyBoardExists(const std::string& name) const
		{
			return storyboards.contains(name);
		}
	};

	inline std::string handleStoryBoard(const Component& comp, bool activate, int moveBy)
	{
		const auto play = [](const std::string& name, bool restore)
		{ return "deselect " + std::to_string(restore) + " play " + name; };

		if (moveBy > 0 && comp.storyBoardExists(activate ? "activateNext" : "deactivateNext"))
			return play(activate ? "activateNext" : "deactivateNext", activate);
		else if (moveBy < 0 && comp.storyBoardExists(activate ? "activatePrev" : "deactivatePrev"))
			return play(activate ? "activatePrev" : "deactivatePrev", activate);
		else if (moveBy != 0 && comp.storyBoardExists(activate ? "activate" : "deactivate"))
			return play(activate ? "activate" : "deactivate", activate);
		else if (activate && moveBy == 0 && comp.storyBoardExists("open"))
			return play("open", true);
		else if (activate && moveBy == 0 && comp.storyBoardExists("") && !comp.isUnnamedChosen)
			return play("", true);
		else if (activate && moveBy == 0 && comp.storyBoardExists("activate"))
			return play("activate", activate);
		return "";
	}

	inline bool hasActivationStoryboard(const Component& comp, bool checkActivate = true, bool checkDeactivate = false)
	{
		if (checkDeactivate && (comp.storyBoardExists("deactivate") || comp.storyBoardExists("deactivateNext") || comp.storyBoardExists("deactivatePrev")))
			return true;

		if (checkActivate && (comp.storyBoardExists("activate") || comp.storyBoardExists("activateNext") || comp.storyBoardExists("activatePrev")))
			return true;

		return false;
	}

	inline std::string updateAppearance(bool& mState, const Component& comp, bool state, bool isClearing, bool isDeactivating, bool mediaOnly)
	{
		std::string done;
		if (state && !isClearing && !mediaOnly)
			done += "start ";

		// We're clearing / populating : don't setup fade animations
		if (!state && isClearing)
			return done + "clear";

		if (state == mState)
			return done;

		mState = state;

		const bool fadeOut = !state;
		if (fadeOut && isDeactivating && hasActivationStoryboard(comp, false, true))
			return done + "story";
		else if (fadeOut && isDeactivating && !hasActivationStoryboard(comp))
			return done + "hide";
		return done + "fade " + std::to_string(fadeOut && isDeactivating ? 500 : 250);
	}

	// The game was not always kept in mActiveFile. With a list that scrolled, then went back to the game where the
	// scrolling started, the details stayed those of another game. "isSame" is now about the last game that was shown.
	inline std::string updateControls(bool anyComponentHasStoryBoard, bool hasFile, bool isClearing, int moveBy, bool isSame)
	{
		if (!anyComponentHasStoryBoard || !hasFile || isClearing || moveBy == 0)
			return "update";
		if (isSame)
			return "keep";
		return "replace";
	}

	inline bool isOver(bool anyComponentHasStoryBoardRunning, int index)
	{
		return !anyComponentHasStoryBoardRunning || index > 4;
	}
}   // namespace OldDetailsMotion
