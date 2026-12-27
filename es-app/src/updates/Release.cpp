#include "updates/Release.h"

// Rust reads the description of the release and compares the versions: rust/es-utils/src/release.rs. It only keeps the
// packages that have a safe file name and a sha256 checksum.

#include "es_rust.h"
#include "utils/RustText.h"

namespace selfupdate
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	namespace
	{
		// The release or the reason why there is none, as Rust gives them
		struct Reading
		{
			Release release;
			std::string error;
		};

		void setRelease(void* out, const EsRelease* release) noexcept
		{
			static_cast<Reading*>(out)->release = { text(release->version), text(release->tag), text(release->date), text(release->page), {} };
		}

		void addPackage(void* out, const EsPackage* package) noexcept
		{
			static_cast<Reading*>(out)->release.packages[text(package->platform)] = { text(package->file), text(package->sha256), package->size };
		}

		void setError(void* out, EsText error) noexcept
		{
			static_cast<Reading*>(out)->error = text(error);
		}
	}   // namespace

	int compareVersions(const std::string& a, const std::string& b)
	{
		return es_version_compare(view(a), view(b));
	}

	std::optional<Release> parseRelease(const std::string& json, std::string* error)
	{
		Reading reading;
		const EsReleaseReader reader{ &reading, setRelease, addPackage, setError };
		if (es_release_read(view(json), &reader))
			return reading.release;
		if (error)
			*error = reading.error;
		return std::nullopt;
	}
}
