#pragma once
#ifndef ES_CORE_CHOSEN_FOLDERS_H
#define ES_CORE_CHOSEN_FOLDERS_H

// The folders of the games, the BIOS, the saves and the screenshots that the player chose in the menu. They are in the
// settings, and take the place of the usual ones in Paths.
namespace ChosenFolders
{
	void use();            // once the settings are read
	void forgetAbsent();   // the usual ones are back when ES starts again
}   // namespace ChosenFolders

#endif   // ES_CORE_CHOSEN_FOLDERS_H
