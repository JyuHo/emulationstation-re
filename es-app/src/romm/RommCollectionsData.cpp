#include "romm/RommCollectionsData.h"

#include "es_rust.h"
#include "utils/RustText.h"

// The rules are in Rust: rust/es-utils/src/romm_collections.rs.

namespace Romm
{
	using namespace Utils::RustText;

	namespace
	{
		bool isNameTaken(const void* context, EsText name) noexcept
		{
			return (*static_cast<const std::function<bool(const std::string&)>*>(context))(text(name));
		}
	}   // namespace

	std::string collectionDisplayName(const RommCollection& collection)
	{
		std::string name;
		es_romm_collection_label(view(collection.name), view(collection.owner), collection.mine, &name, append);
		return name;
	}

	std::string sanitizeCollectionName(const std::string& name)
	{
		std::string file;
		es_romm_collection_file(view(name), &file, append);
		return file;
	}

	std::string freeCollectionName(const RommCollection& collection, const std::function<bool(const std::string& name)>& isTaken)
	{
		const std::string wanted = sanitizeCollectionName(collectionDisplayName(collection));
		std::string name;
		es_romm_collection_free_name(view(wanted), &isTaken, isNameTaken, &name, append);
		return name;
	}
}   // namespace Romm
