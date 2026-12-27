#include "updates/ReleaseList.h"

// Rust reads the tags of the list and keeps the newest one: rust/es-utils/src/release.rs. Those that
// are not versions are left out: the tag becomes a part of the address of the download.

#include "es_rust.h"
#include "utils/RustText.h"

namespace selfupdate
{
	std::string newestTag(const std::string& json)
	{
		std::string tag;
		es_release_newest(Utils::RustText::view(json), &tag, Utils::RustText::append);
		return tag;
	}
}   // namespace selfupdate
