#pragma once
#ifndef ES_CORE_MAMENAMES_H
#define ES_CORE_MAMENAMES_H

#include <atomic>
#include <string>

struct EsArcade;

// Names of the arcade games, and controls of the games of all systems: arcaderoms.xml and gamesdb.xml, read in Rust
// (rust/es-utils/src/arcade.rs)
class MameNames
{
  public:
	static void init();
	static void deinit();
	static MameNames* getInstance();

	std::string getRealName(const std::string& _mameName);
	std::string getCloneOf(const std::string& _romName);   // empty for a parent set
	bool isBiosOrDevice(const std::string& _biosName);
	bool isVertical(const std::string& _nameName);

	// An unknown arcade rom (triforce, teknoparrot...) is searched as the game of any system: by its name without
	// spaces and what is in parentheses, then by a part of it
	bool isLightgun(const std::string& _nameName, const std::string& systemName, bool isArcade);
	bool isWheel(const std::string& _nameName, const std::string& systemName, bool isArcade);
	bool isTrackball(const std::string& _nameName, const std::string& systemName, bool isArcade);
	bool isSpinner(const std::string& _nameName, const std::string& systemName, bool isArcade);

  private:
	MameNames();
	~MameNames();

	static std::atomic<MameNames*> sInstance;

	EsArcade* mArcade;
};

#endif   // ES_CORE_MAMENAMES_H
