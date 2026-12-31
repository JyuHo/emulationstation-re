// Game pages of the web server: the games of a system, the download and the import of a media,
// and one game as JSON or from a JSON body. A successful import asks the view to redraw the entry.
#include "services/HttpServerThreadInternal.h"

#include "FileData.h"
#include "HttpApi.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "SystemData.h"
#include "Window.h"
#include "views/ViewController.h"

namespace
{
	FileData* findGame(const WebRequest& request)
	{
		SystemData* system = SystemData::getSystem(request.system);
		return system != nullptr ? HttpApi::findFileData(system, request.game) : nullptr;
	}

	// Only the medias of a game: another field, or another name, gives nothing
	bool isMedia(const FileData* game, const std::string& name)
	{
		if (game == nullptr)
			return false;
		const int field = es_metadata_find(Utils::RustText::view(name));
		return field >= 0 && es_metadata_is_path(static_cast<size_t>(field));
	}

	// An import is announced to the view only once the file was written
	void showChange(FileData* game, Window* window)
	{
		if (ViewController::hasInstance())
			window->postToUiThread([game]()
			    { ViewController::get()->onFileChanged(game, FileChangeType::FILE_METADATA_CHANGED); });
	}

	void giveGames(const WebRequest& request, WebAnswer& answer)
	{
		SystemData* system = SystemData::getSystem(request.system);
		if (system != nullptr)
			answer.json(HttpApi::getSystemGames(system));
		else
			answer.html(404, "404 system not found");
	}

	void giveMedia(const WebRequest& request, WebAnswer& answer)
	{
		const FileData* game = findGame(request);
		const std::string path = isMedia(game, request.media) ? game->getMetadata().get(request.media) : "";
		if (path.empty())
			answer.html(404, "404 media not found");
		else
			answer.file(path);   // a file that is no longer there gives an empty answer
	}
}   // namespace

bool answerGamePage(const WebRequest& request, WebAnswer& answer, Window* window)
{
	switch (request.page)
	{
	case EsWebPage::Games:
		giveGames(request, answer);
		return true;

	case EsWebPage::Media:
		giveMedia(request, answer);
		return true;

	case EsWebPage::SaveMedia:
	{
		FileData* game = findGame(request);
		if (isMedia(game, request.media) && HttpApi::ImportMedia(game, request.media, request.contentType, request.body))
			showChange(game, window);
		else
			answer.html(404, "404 media not found");
		return true;
	}

	case EsWebPage::SaveGame:
	{
		FileData* game = findGame(request);
		if (game != nullptr && HttpApi::ImportFromJson(game, request.body))
			showChange(game, window);
		else
			answer.html(404, "404 game not found");
		return true;
	}

	case EsWebPage::Game:
	{
		FileData* game = findGame(request);
		if (game != nullptr)
			answer.json(HttpApi::ToJson(game, request.wantsPaths));
		else
			answer.html(404, "404 game not found");
		return true;
	}

	default:
		return false;
	}
}
