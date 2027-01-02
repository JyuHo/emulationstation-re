#pragma once
#ifndef ES_APP_VERSUS_VERSUS_H
#define ES_APP_VERSUS_VERSUS_H

#include "es_rust.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct VersusRoom;

// A game for two players: against each other, and then its winner is in the memory, or on the same side. The definitions are in
// resources/versus, and the work is done in Rust: rust/es-utils/src/versus*.rs.
class Versus
{
  public:
	// Null when the definition is wrong, and "error" says why
	static std::shared_ptr<const Versus> read(std::string_view json, std::string& error);

	explicit Versus(EsVersus* versus);

	// One that belongs to Rust, for the time of a call
	static Versus borrow(const EsVersus* versus);

	const std::string id;
	const std::string name;
	const std::string genre;   // fight, race, action, or nothing
	const std::string system;
	const std::string core;
	const std::string cartridge;   // the file of the game of a console, that ES knows by its content, or nothing
	const bool isCoop;             // both players are on the same side: nobody wins
	const bool isFlycast;          // and not a core of RetroArch

	std::vector<std::string> games() const;   // names of files, without extension

	bool isCartridgeOf(const VersusRoom& room) const;   // the host has this game of a console

	const EsVersus* get() const
	{
		return mVersus.get();
	}

  private:
	Versus(std::shared_ptr<const EsVersus> versus, const EsVersusInfo& info);

	std::shared_ptr<const EsVersus> mVersus;
};

// What a player gives to their friend
struct VersusCode
{
	std::string text;   // 7K3F-9QMT
	std::string password;

	static std::optional<VersusCode> create();
	static std::optional<VersusCode> read(const std::string& typed);
};

#endif   // ES_APP_VERSUS_VERSUS_H
