#pragma once

// Keyboard mapping files group, for each player, the triggers (buttons, axes, hotkeys) bound to
// their targets. The model is shared by the input configuration screens and the P2K import and
// export used to keep the emulator launchers in sync with ES.

#include <string>
#include <vector>
#include <set>

class KeyMappingFile
{
public:
	static KeyMappingFile load(const std::string& fileName);
	static KeyMappingFile fromP2k(const std::string& fileName);

	// The buttons are those of a row of the menu: "hotkey + start". False if nothing is different
	bool setKeys(size_t player, const std::string& buttons, const std::set<std::string>& keys);   // no keys: removes the mapping
	bool setDescription(size_t player, const std::string& buttons, const std::string& description);

	// The stick that moves the mouse: "joystick1", "joystick2" or nothing
	std::string getMouseMapping(size_t player) const;
	bool setMouseMapping(size_t player, const std::string& stick);

	bool isValid();
	void save(const std::string& fileName = "");
	void deleteFile();

	struct KeyMapping
	{
		std::string toTargetString() const;

		std::set<std::string> triggers;
		std::string			  type;
		std::string			  mode;
		std::set<std::string> targets;		

		std::string			  description;
	};

	struct PlayerMapping
	{
		std::vector<KeyMapping> mappings;
	};

	std::vector<PlayerMapping> players;
	std::string path;

	PlayerMapping getPlayer(size_t player) const;   // empty if the file has nothing for this one

  private:
	template <typename Call>
	bool change(size_t player, const Call& call);
};

class IKeyboardMapContainer
{
public:
	virtual bool hasKeyboardMapping() = 0;
	virtual KeyMappingFile getKeyboardMapping() = 0;
};
