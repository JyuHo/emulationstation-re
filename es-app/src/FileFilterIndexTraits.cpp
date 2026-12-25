// What the filters ask about a game that is not in its fields.
#include "FileFilterIndex.h"

#include "FileData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

bool FileFilterIndex::hasTrait(const void* context, EsGameTrait what)
{
	auto* game = static_cast<FileData*>(const_cast<void*>(context));
	switch (what)
	{
	case EsGameTrait::Achievements:
		return game->hasCheevos();
	case EsGameTrait::Remote:
		return game->isRemote();
	case EsGameTrait::Vertical:
		return game->isVerticalArcadeGame();
	case EsGameTrait::LightGun:
		return game->isLightGunGame();
	case EsGameTrait::Wheel:
		return game->isWheelGame();
	case EsGameTrait::Trackball:
		return game->isTrackballGame();
	case EsGameTrait::Spinner:
		return game->isSpinnerGame();
	case EsGameTrait::AnyMedia:
		return game->hasAnyMedia();
	}
	return false;
}

bool FileFilterIndex::hasMedia(const void* context, EsText key)
{
	const std::string path = static_cast<const FileData*>(context)->getMetadata().get(Utils::RustText::text(key));
	return !path.empty() && Utils::FileSystem::exists(path);
}
