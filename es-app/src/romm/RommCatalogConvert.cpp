#include "romm/RommCatalogConvert.h"

#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>

namespace Romm
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	namespace detail
	{
		EsRommRemoteGame nativeRemote(const RemoteGame& game, NativeBacking& backing)
		{
			backing.parts.reserve(game.parts.size());
			for (const auto& part : game.parts)
				backing.parts.push_back({ part.id, view(part.path), part.size, part.romId });

			backing.medias.reserve((size_t)Media::Count);
			for (size_t i = 0; i < (size_t)Media::Count; i++)
				backing.medias.push_back({ view(game.mediaUrl[i]), view(game.mediaFile[i]), 0 });

			backing.discs.reserve(game.discs.size());
			for (const auto& disc : game.discs)
				backing.discs.push_back(view(disc));

			EsRommRemoteGame native{};
			native.romId = game.romId;
			native.fileId = game.fileId;
			native.size = game.size;
			native.fileName = view(game.fileName);
			native.kind = view(game.kind);
			native.folderName = view(game.folderName);
			native.parts = backing.parts.data();
			native.partsCount = backing.parts.size();
			native.discs = { backing.discs.data(), backing.discs.size() };
			native.medias = backing.medias.data();
			native.mediasCount = backing.medias.size();
			return native;
		}

		void setRemoteGameNative(void* out, const EsRommRemoteGame* from) noexcept
		{
			RemoteGame& game = *static_cast<RemoteGame*>(out);
			game.romId = from->romId;
			game.fileId = from->fileId;
			game.size = from->size;
			game.fileName = text(from->fileName);
			game.kind = text(from->kind);
			game.folderName = text(from->folderName);
			game.parts.clear();
			for (size_t i = 0; i < from->partsCount; ++i)
			{
				const EsRommCatalogPart& part = from->parts[i];
				game.parts.push_back({ part.id, text(part.path), part.size, part.romId });
			}
			game.discs = Utils::RustText::texts(from->discs);
			const size_t medias = std::min(from->mediasCount, (size_t)Media::Count);
			for (size_t i = 0; i < medias; ++i)
			{
				game.mediaUrl[i] = text(from->medias[i].url);
				game.mediaFile[i] = text(from->medias[i].file);
			}
		}
	}   // namespace detail
}   // namespace Romm
