#pragma once

#include "romm/RommConfig.h"

#include <string>

// Account label shared by the server section and the account section. The texts are in Rust
// (rust/es-utils/src/romm_pages.rs)
std::string rommAccountText(const Romm::RommConfig& config);
