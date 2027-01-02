#include "versus/OnlinePlayHost.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_online_play.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"
#include "utils/Sockets.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"
#include "versus/VersusProgram.h"

#include <array>
#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

// Any thread can call them, and Rust copies the texts that they give
namespace
{
	void give(const std::string& value, void* out, EsAppend append)
	{
		const EsText piece = view(value);
		append(out, piece.data, piece.length);
	}

	void log(uint8_t level, EsText line) noexcept
	{
		LOG(static_cast<LogLevel>(level)) << text(line);
	}

	void translate(EsText message, void* out, EsAppend append) noexcept
	{
		give(_(text(message).c_str()), out, append);
	}

	void setting(EsText name, void* out, EsAppend append) noexcept
	{
		give(SystemConf::getInstance()->get(text(name)), out, append);
	}

	void changeSetting(EsText name, EsText value) noexcept
	{
		SystemConf::getInstance()->set(text(name), text(value));
	}

	bool usesFileCache() noexcept
	{
		return Settings::UseFileCache();
	}

	bool wait(int32_t socket, bool sends, int32_t other, int32_t milliseconds) noexcept
	{
		std::array<pollfd, 2> ways = { sends ? Sockets::toWrite(socket) : Sockets::toRead(socket), Sockets::toRead(other) };
		return Sockets::wait(ways.data(), ways.size(), milliseconds) > 0;
	}

	void definitions(void* out, EsAppend append) noexcept
	{
		give(ResourceManager::getInstance()->getResourcePath(":/versus"), out, append);
	}

	void program(const EsVersus* versus, void* out, EsAppend append) noexcept
	{
		give(VersusProgram::find(Versus::borrow(versus)), out, append);
	}

	void* findGame(const EsVersus* versus, void* out, EsAppend append) noexcept
	{
		FileData* game = VersusGames::findGame(Versus::borrow(versus));
		if (game != nullptr)
			give(game->getPath(), out, append);
		return game;
	}

	EsVersusFilesState checkFiles(const EsVersus* versus, void* game, void* out, EsAppend append) noexcept
	{
		const VersusFiles files = VersusFiles::check(Versus::borrow(versus), static_cast<FileData*>(game));
		give(files.advice(), out, append);
		return { files.isRight(), files.isDifferent() };
	}
}   // namespace

const EsOnlinePlayHost* OnlinePlayHost::get()
{
	static const EsOnlinePlayHost host{ log, translate, setting, changeSetting, usesFileCache, wait, definitions, program, findGame, checkFiles };
	return &host;
}
