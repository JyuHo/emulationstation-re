#include "romm/RommSaves.h"

#include "FileData.h"
#include "es_rust_romm_saves.h"
#include "romm/RommHost.h"
#include "romm/RommSaveGames.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

// The message that was there stays when there is nothing to say
static void setMessage(std::string& message, const std::string& told)
{
	if (!told.empty())
		message = told;
}

namespace Romm
{
	bool RommSaves::isEnabled()
	{
		return es_romm_saves_enabled(host());
	}

	SaveCheck RommSaves::beforeLaunch(FileData* game, SaveConflict& conflict, std::string& message)
	{
		struct Found
		{
			SaveConflict conflict;
			std::string message;
		} found;
		const auto set = [](void* out, const EsRommSaveOutcome* outcome) noexcept
		{
			auto& [conflict, message] = *static_cast<Found*>(out);
			conflict.localDate = text(outcome->localDate);
			conflict.remoteDate = text(outcome->serverDate);
			conflict.count = outcome->conflicts;
			message = text(outcome->message);
		};

		SaveCheck check = SaveCheck::Ready;
		withSaveGame(game, [&](const EsRommSaveGame& data)
		    {
			check = static_cast<SaveCheck>(es_romm_saves_before_launch(host(), &data, &found, set));
			if (!found.conflict.empty())
			{
				conflict = found.conflict;
				conflict.gamePath = text(data.path);
				conflict.gameName = text(data.name);
			} });
		setMessage(message, found.message);
		return check;
	}

	bool RommSaves::resolve(FileData* game, bool useServer, std::string& message)
	{
		bool isDone = false;
		std::string told;
		withSaveGame(game, [&](const EsRommSaveGame& data)
		    { isDone = es_romm_saves_resolve(host(), &data, useServer, &told, append); });
		setMessage(message, told);
		return isDone;
	}

	bool RommSaves::syncAll(std::string& message)
	{
		std::string told;
		const bool isDone = es_romm_saves_sync_all(host(), &told, append);
		setMessage(message, told);
		return isDone;
	}

	void RommSaves::afterGameAsync(FileData* game)
	{
		withSaveGame(game, [](const EsRommSaveGame& data)
		    { es_romm_saves_after_game(host(), &data); });
	}

	void RommSaves::syncAllAsync()
	{
		es_romm_saves_sync_all_in_background(host());
	}

	void RommSaves::stop()
	{
		es_romm_saves_stop();
	}

	std::string RommSaves::getStatus()
	{
		std::string status;
		es_romm_saves_status(&status, append);
		return status;
	}

	void RommSaves::markChecked(const std::string& path)
	{
		es_romm_saves_mark_checked(view(path));
	}

	bool RommSaves::consumeChecked(const std::string& path)
	{
		return es_romm_saves_take_checked(view(path));
	}
}   // namespace Romm
