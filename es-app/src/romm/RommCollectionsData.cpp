#include "romm/RommCollectionsData.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>

// The rules are in Rust: rust/es-utils/src/romm_collections.rs.

namespace Romm
{
	using namespace Utils::RustText;

	namespace
	{
		struct Reading
		{
			bool smart;
			const CollectionGames& games;
			std::vector<RommCollection>& collections;
		};

		void addCollection(void* out, const EsRommCollection* from) noexcept
		{
			const Reading& reading = *static_cast<const Reading*>(out);
			RommCollection& collection = reading.collections.emplace_back();
			collection.key = text(from->key);
			collection.smart = reading.smart;
			collection.favorite = from->isFavorite;
			collection.mine = from->isMine;
			collection.owner = text(from->owner);
			collection.name = text(from->name);
			collection.updatedAt = text(from->updated);
			for (size_t i = 0; i < from->games.count; ++i)
			{
				const auto game = reading.games.find(from->games.items[i]);
				if (game != reading.games.cend())   // only games ES can show
					collection.games.push_back(game->second);
			}

			std::sort(collection.games.begin(), collection.games.end());
		}

		bool isNameTaken(const void* context, EsText name) noexcept
		{
			return (*static_cast<const std::function<bool(const std::string&)>*>(context))(text(name));
		}
	}   // namespace

	void readCollections(const Utils::Json::Value& list, bool smart, long long user, const CollectionGames& games, std::vector<RommCollection>& collections)
	{
		if (!list.exists())
			return;

		Reading reading{ smart, games, collections };
		es_romm_collections(list.document(), list.index(), smart, user, &reading, addCollection);
	}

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
