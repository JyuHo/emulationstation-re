#pragma once
#ifndef ES_APP_WINDOWS_LAYOUT_HOST_H
#define ES_APP_WINDOWS_LAYOUT_HOST_H

// The bridge between the Windows layout migration and the rules of Rust (windows_layout.rs).

#include "es_rust_windows_layout.h"

#include <optional>
#include <string>
#include <vector>

struct WindowsLayoutFixedMove
{
	std::string shown;
	std::string source;
	std::string destination;
};

struct WindowsLayoutEmulatorMove
{
	std::string shown;
	std::string destination;
};

bool windowsLayoutIsPortable(const std::string& home, const std::string& data, const std::string& media);
std::vector<WindowsLayoutFixedMove> windowsLayoutFixedMoves(const std::string& home, const std::string& library, const std::string& media, const std::string& cores);
std::optional<WindowsLayoutEmulatorMove> windowsLayoutEmulatorMove(const std::string& name, const std::string& standalone);
std::optional<std::string> windowsLayoutMoveLog(const std::string& home, const std::string& shown, const std::string& destination, const EsMoveCounts& counts);
std::vector<std::string> windowsLayoutForgetDefaults(const std::string& home);

#endif   // ES_APP_WINDOWS_LAYOUT_HOST_H
