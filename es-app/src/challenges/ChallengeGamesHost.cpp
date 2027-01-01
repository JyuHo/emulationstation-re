#include "challenges/ChallengeGamesHost.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "SystemData.h"
#include "challenges/Challenge.h"
#include "es_rust.h"
#include "es_rust_challenge_app.h"
#include "utils/RustText.h"
#include "versus/Versus.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"

#include <memory>
#include <vector>

namespace
{
	void appendText(void* out, const std::string& text, EsAppend append) noexcept
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void noText(void*, const uint8_t*, size_t) noexcept
	{
	}

	struct LoadedVersus
	{
		bool loaded = false;
		std::vector<std::shared_ptr<const Versus>> games;
		std::vector<const EsVersus*> views;

		const EsVersus* const* load(size_t* count)
		{
			if (!loaded)
			{
				games = VersusGames::load();
				views.reserve(games.size());
				for (const auto& game : games)
					views.push_back(game->get());
				loaded = true;
			}
			if (count != nullptr)
				*count = views.size();
			return views.data();
		}

		const Versus* find(const EsVersus* raw) const
		{
			for (const auto& game : games)
				if (game->get() == raw)
					return game.get();
			return nullptr;
		}
	};

	struct FindContext
	{
		LoadedVersus versus;
		std::vector<FileData*> files;
	};

	struct VersionContext
	{
		LoadedVersus versus;
		FileData* game = nullptr;
	};

	const EsVersus* const* versusList(void* out, size_t* count)
	{
		auto* context = static_cast<FindContext*>(out);
		return context->versus.load(count);
	}

	const EsVersus* const* versionList(void* out, size_t* count)
	{
		auto* context = static_cast<VersionContext*>(out);
		return context->versus.load(count);
	}

	void* findVersusGame(void* out, const EsVersus* raw)
	{
		auto* context = static_cast<FindContext*>(out);
		const Versus* versus = context->versus.find(raw);
		return versus != nullptr ? VersusGames::findGame(*versus) : nullptr;
	}

	bool listFiles(void* out, EsText system)
	{
		auto* context = static_cast<FindContext*>(out);
		SystemData* data = SystemData::getSystem(Utils::RustText::text(system));
		if (data == nullptr || data->getRootFolder() == nullptr)
			return false;
		context->files = data->getRootFolder()->getFilesRecursive(GAME);
		return true;
	}

	size_t fileCount(void* out)
	{
		return static_cast<FindContext*>(out)->files.size();
	}

	void* fileAt(void* out, size_t index)
	{
		const auto& files = static_cast<FindContext*>(out)->files;
		return index < files.size() ? files[index] : nullptr;
	}

	bool isRemote(void*, void* file)
	{
		return static_cast<FileData*>(file)->isRemote();
	}

	void filePath(void*, void* file, void* out, EsAppend append)
	{
		appendText(out, static_cast<FileData*>(file)->getPath(), append);
	}

	bool filesRight(void* out, const EsVersus* raw)
	{
		auto* context = static_cast<VersionContext*>(out);
		const Versus* versus = context->versus.find(raw);
		return versus != nullptr && VersusFiles::check(*versus, context->game).isRight();
	}

	void md5(void* out, bool inArchive, void* textOut, EsAppend append)
	{
		auto* context = static_cast<VersionContext*>(out);
		appendText(textOut, ApiSystem::getInstance()->getMD5(context->game->getPath(), inArchive), append);
	}
}   // namespace

FileData* findChallengeGame(const Challenge& challenge)
{
	FindContext context;
	EsChallengesFindHost host{};
	host.context = &context;
	host.versusList = versusList;
	host.findVersusGame = findVersusGame;
	host.listFiles = listFiles;
	host.fileCount = fileCount;
	host.fileAt = fileAt;
	host.isRemote = isRemote;
	host.filePath = filePath;
	return static_cast<FileData*>(es_challenges_find_game(challenge.get(), &host));
}

bool isChallengeRightVersion(const Challenge& challenge, FileData* game)
{
	VersionContext context;
	context.game = game;
	EsChallengesVersionHost host{};
	host.context = &context;
	host.versusList = versionList;
	host.versusFilesRight = filesRight;
	host.md5 = md5;
	return es_challenges_is_right_version(challenge.get(), &host);
}
