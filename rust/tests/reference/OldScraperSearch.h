#pragma once

// What ScraperSearchComponent did before its logic was written in Rust, for the parity test.
// The result list, the information pane and the handles are simulated here.

#include "es_rust_text.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace OldScraperSearch
{
	struct Piece
	{
		std::string text;
		bool isTranslated = false;
	};

	inline Piece raw(const std::string& text)
	{
		return { text, false };
	}

	inline Piece translated(const char* text)
	{
		return { text, true };
	}

	inline std::string upper(std::string text)
	{
		text.resize(es_text_upper(reinterpret_cast<uint8_t*>(text.data()), text.size()));
		return text;
	}

	inline float toFloat(const std::string& text)
	{
		return es_text_to_float(Utils::RustText::view(text));
	}

	inline int toInteger(const std::string& text)
	{
		return es_text_to_integer(Utils::RustText::view(text));
	}

	// Utils::String::split of the old code
	inline std::vector<std::string> split(const std::string& text, char separator)
	{
		std::vector<std::string> output;
		if (text.empty())
			return output;
		const char* source = text.c_str();
		while (true)
		{
			const char* next = strchr(source, separator);
			const size_t length = next ? size_t(next - source) : strlen(source);
			output.emplace_back(source, length);
			if (!next)
				break;
			source += length + 1;
		}
		return output;
	}

	enum Id : uint8_t
	{
		Name = 0,
		Desc = 2,
		Image = 5,
		Video = 6,
		Marquee = 7,
		Thumbnail = 8,
		Rating = 9,
		ReleaseDate = 10,
		Developer = 11,
		Publisher = 12,
		Genre = 13,
		Players = 15,
		Map = 29,
		Manual = 30,
		Bezel = 41,
	};

	struct Result
	{
		std::string name;
		std::string desc;
		std::string rating;
		std::string releaseDate;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
		std::map<uint8_t, std::string> urls;

		bool hasMedia() const
		{
			for (const auto& url : urls)
				if (!url.second.empty())
					return true;
			return false;
		}
	};

	struct Params
	{
		bool isManualScrape = false;
		std::string nameOverride;
		std::string gameName;
	};

	struct Sources
	{
		std::vector<std::string> registry;
		std::vector<bool> supported;
		std::string excluded;
		std::string configured;
		bool configuredExists = false;
		bool configuredSupported = false;
		std::string nameOverride;
	};

	enum class Status
	{
		InProgress = 0,
		Error = 1,
		Done = 2,
	};

	struct Handle
	{
		virtual ~Handle() = default;
		virtual Status status() = 0;
		virtual const std::vector<Result>& getResults() const = 0;
		virtual std::string getStatusString() const = 0;
		virtual bool isAsyncBuilder() const
		{
			return false;
		}
		virtual std::unique_ptr<Handle> extract()
		{
			return nullptr;
		}
		virtual std::string describe() const
		{
			return "";
		}
	};

	struct ResolveHandle
	{
		virtual ~ResolveHandle() = default;
		virtual Status status() = 0;
		virtual std::string currentItem() const = 0;
		virtual std::string statusString() const = 0;
		virtual Result result() const = 0;
		virtual std::string describe() const
		{
			return "";
		}
	};

	struct World
	{
		virtual ~World() = default;
		virtual std::unique_ptr<Handle> createHandle(const std::string& name, bool asyncBuilder, bool queryIsManualScrape) = 0;
		virtual std::unique_ptr<Handle> searchAgain(const std::string& name, const Params& params) = 0;
		virtual std::unique_ptr<ResolveHandle> createResolve(const Result& result) = 0;
		virtual std::vector<std::string> scraperList() = 0;
		virtual bool isValidConfiguredScraper() = 0;
	};

	struct Engine
	{
		std::string name;
		std::unique_ptr<Handle> searchHandle;
		Params params;
		std::vector<Result> results;
		std::string error;
	};

	enum class InputAction
	{
		None,
		Consume,
		StopAndDone,
	};

	enum class DoneKind
	{
		InvalidConfigured,
		SkipRow,
		Group,
		Row,
	};

	struct DoneItem
	{
		DoneKind kind = DoneKind::Group;
		Piece text;
		std::string userData;
		size_t engine = 0;
		size_t result = 0;
	};

	struct DonePlan
	{
		std::vector<DoneItem> items;
		bool resetCursor = false;
	};

	struct InfoPane
	{
		bool updated = false;
		bool hasResult = false;
		bool ratingVisible = false;
		std::string name;
		std::string desc;
		std::string thumbnail;
		std::string rating;
		std::string releaseDate;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
	};

	enum class EventKind
	{
		SearchError,
		SearchDone,
		UpdateBusyAnim,
		ResolveDone,
		ResolveError,
	};

	struct Event
	{
		EventKind kind = EventKind::UpdateBusyAnim;
		std::string text;
		bool flag = false;
	};

	struct ReturnOutcome
	{
		bool hasMedia = false;
		std::vector<Piece> busyText;
		bool accepted = false;
	};

	struct UpdateOutcome
	{
		bool updateBusyAnim = false;
		bool hasBusyText = false;
		std::vector<Piece> busyText;
		std::vector<Event> events;
		bool updateBusyText = false;
		std::vector<Piece> postBusyText;
		bool hasDonePlan = false;
		DonePlan donePlan;
		bool hasResolveReturn = false;
		ReturnOutcome resolveReturn;
	};

	inline std::vector<Piece> errorMessage(const std::string& error)
	{
		return { translated("AN ERROR OCCURRED"), raw(":\n"), raw(upper(error)) };
	}

	inline std::vector<Piece> busyAnim(const std::vector<std::unique_ptr<Engine>>& engines)
	{
		std::vector<Piece> pieces;
		pieces.push_back(translated("Searching"));
		pieces.push_back(raw("\r\n"));
		std::string engineNames;
		for (const auto& engine : engines)
		{
			if (!engineNames.empty())
				engineNames += "\r\n";

			if (engine->searchHandle != nullptr)
				engineNames += std::string("\uF096 ") + engine->name;
			else if (engine->error.empty())
				engineNames += std::string("\uF046 ") + engine->name;
			else
				engineNames += std::string("\uF071 ") + engine->name + " : " + engine->error;
		}
		pieces.push_back(raw(engineNames));
		return pieces;
	}

	inline std::vector<Piece> messageDownloading()
	{
		return { translated("Downloading") };
	}

	inline std::vector<Piece> messageDownloadingItem(const std::string& item)
	{
		return { translated("Downloading"), raw(" "), raw(upper(item)) };
	}

	inline std::vector<Piece> messageSearching()
	{
		return { translated("Searching") };
	}

	class Component
	{
	  public:
		bool blockAccept = false;
		int infoPaneCursor = -1;
		std::vector<std::unique_ptr<Engine>> scrapEngines;
		std::unique_ptr<ResolveHandle> mdResolveHandle;

		Params initialSearch;

		void search(const Params& params, const Sources& sources, World& world)
		{
			infoPaneCursor = -1;
			initialSearch = params;
			blockAccept = true;
			scrapEngines.clear();
			mdResolveHandle.reset();
			updateInfoPane(0, false, "");

			const auto excludedScrapers = split(sources.excluded, ';');
			for (size_t index = 0; index < sources.registry.size(); ++index)
			{
				const std::string& scraperName = sources.registry[index];
				const bool supported = index < sources.supported.size() && sources.supported[index];
				if (!supported)
					continue;
				if (std::find(excludedScrapers.cbegin(), excludedScrapers.cend(), scraperName) != excludedScrapers.cend())
					continue;

				auto ss = std::make_unique<Engine>();
				ss->name = scraperName;
				ss->params = params;
				ss->params.isManualScrape = true;
				if (params.nameOverride.empty())
					ss->searchHandle = world.createHandle(scraperName, true, true);
				else
					ss->searchHandle = world.createHandle(scraperName, false, true);
				scrapEngines.push_back(std::move(ss));
			}

			if (scrapEngines.empty())
			{
				const std::string scraperName = sources.configured;
				auto ss = std::make_unique<Engine>();
				ss->name = scraperName;
				ss->params = params;
				ss->params.isManualScrape = true;
				if (params.nameOverride.empty() && sources.configuredExists && sources.configuredSupported)
					ss->searchHandle = world.createHandle(scraperName, true, true);
				else
					ss->searchHandle = world.createHandle(scraperName, false, params.isManualScrape);
				scrapEngines.push_back(std::move(ss));
			}
		}

		void stop()
		{
			for (auto& engine : scrapEngines)
				engine->searchHandle.reset();
			mdResolveHandle.reset();
			blockAccept = false;
		}

		InputAction input(bool isBackDown, bool isOkDown) const
		{
			if (isBackDown && blockAccept && !mdResolveHandle)
				return InputAction::StopAndDone;
			if (isOkDown && blockAccept)
				return InputAction::Consume;
			return InputAction::None;
		}

		std::vector<Piece> busyText() const
		{
			return busyAnim(scrapEngines);
		}

		int selectedIndex(bool isListSelected, const std::string& userData) const
		{
			if (!std::any_of(scrapEngines.cbegin(), scrapEngines.cend(), [](const std::unique_ptr<Engine>& engine)
			        { return !engine->results.empty(); }))
				return -1;
			if (!isListSelected)
				return -1;
			return toInteger(userData);
		}

		ReturnOutcome returnResult(Result result, World& world)
		{
			blockAccept = true;
			ReturnOutcome outcome;
			outcome.busyText = messageDownloading();
			if (result.hasMedia())
			{
				mdResolveHandle = world.createResolve(result);
				outcome.hasMedia = true;
				return outcome;
			}
			outcome.accepted = true;
			return outcome;
		}

		DonePlan planDone(bool isReallyFinished, bool validConfigured, const std::vector<std::string>& registry) const
		{
			DonePlan plan;
			bool hasResults = false;
			for (const auto& engine : scrapEngines)
				hasResults |= !engine->results.empty();

			if (isReallyFinished && !hasResults)
			{
				if (!validConfigured)
					plan.items.push_back({ DoneKind::InvalidConfigured,
					    raw(upper("Configured scraper is no longer available.\nPlease change the scraping source in the settings.")), "", 0, 0 });
				else
				{
					plan.items.push_back({ DoneKind::SkipRow, translated("NO GAMES FOUND - SKIP"), "", 0, 0 });
					plan.resetCursor = true;
				}
				return plan;
			}

			int i = 0;
			for (const std::string& scraperName : registry)
			{
				auto pEngine = std::find_if(scrapEngines.cbegin(), scrapEngines.cend(), [&scraperName](const std::unique_ptr<Engine>& ss)
				    { return ss->name == scraperName; });
				if (pEngine == scrapEngines.cend())
					continue;
				const Engine& engine = **pEngine;
				if (engine.results.empty())
					continue;

				if (!scrapEngines.empty())
					plan.items.push_back({ DoneKind::Group, raw(upper(engine.name)), "", 0, 0 });

				for (size_t resultIndex = 0; resultIndex < engine.results.size(); ++resultIndex)
				{
					const Result& result = engine.results[resultIndex];
					std::string icons;
					if (result.urls.find(Image) != result.urls.cend())
						icons = " \uF03E";
					if (result.urls.find(Video) != result.urls.cend())
						icons += " \uF03D";
					if (result.urls.find(Marquee) != result.urls.cend())
						icons += " \uF031";
					if (result.urls.find(Manual) != result.urls.cend())
						icons += " \uF02D";
					if (result.urls.find(Map) != result.urls.cend())
						icons += " \uF0AC";
					if (result.urls.find(Bezel) != result.urls.cend())
						icons += " \uF07E";

					plan.items.push_back({ DoneKind::Row, raw(result.name + " " + icons), std::to_string(i),
					    static_cast<size_t>(pEngine - scrapEngines.cbegin()), resultIndex });
					i++;
				}
			}
			plan.resetCursor = true;
			return plan;
		}

		InfoPane updateInfoPane(int cursorIndex, bool isListSelected, const std::string& userData)
		{
			InfoPane pane;
			if (cursorIndex == infoPaneCursor)
				return pane;
			infoPaneCursor = cursorIndex;
			pane.updated = true;

			const int i = selectedIndex(isListSelected, userData);
			std::vector<std::pair<std::string, const Result*>> allResults;
			for (const auto& engine : scrapEngines)
				for (const Result& result : engine->results)
					allResults.emplace_back(engine->name, &result);

			if (i != -1 && static_cast<int>(allResults.size()) > i)
			{
				const std::string& engineName = allResults.at(i).first;
				const Result& res = *allResults.at(i).second;
				pane.hasResult = true;
				pane.name = res.name;
				pane.desc = res.desc;

				auto url = res.urls.find(Thumbnail);
				if (url == res.urls.cend() || url->second.empty())
					url = res.urls.find(Image);
				if (url != res.urls.cend() && !url->second.empty())
				{
					if (engineName == "ScreenScraper")
						pane.thumbnail = url->second + "&maxheight=250";
					else
						pane.thumbnail = url->second;
				}

				pane.ratingVisible = toFloat(res.rating) >= 0;
				pane.rating = upper(res.rating);
				pane.releaseDate = upper(res.releaseDate);
				pane.developer = res.developer;
				pane.publisher = res.publisher;
				pane.genre = res.genre;
				pane.players = res.players;
			}
			return pane;
		}

		void onSearchError(const std::string& error, UpdateOutcome& outcome) const
		{
			outcome.events.push_back({ EventKind::SearchError, error, false });
		}

		void onSearchDone(bool isReallyFinished, World& world, UpdateOutcome& outcome)
		{
			outcome.hasDonePlan = true;
			outcome.donePlan = planDone(isReallyFinished, world.isValidConfiguredScraper(), world.scraperList());
			outcome.events.push_back({ EventKind::SearchDone, "", isReallyFinished });
			if (isReallyFinished)
				blockAccept = false;
		}

		UpdateOutcome update(World& world)
		{
			UpdateOutcome outcome;
			if (blockAccept)
			{
				outcome.updateBusyAnim = true;
				if (mdResolveHandle && mdResolveHandle->status() == Status::InProgress)
				{
					outcome.hasBusyText = true;
					outcome.busyText = messageDownloadingItem(mdResolveHandle->currentItem());
				}
				else
				{
					for (auto& engine : scrapEngines)
					{
						if (engine->searchHandle && engine->searchHandle->status() == Status::InProgress)
						{
							outcome.hasBusyText = true;
							outcome.busyText = messageSearching();
							break;
						}
					}
				}
			}

			bool checkDone = false;
			for (auto& engine : scrapEngines)
			{
				if (engine->searchHandle == nullptr || engine->searchHandle->status() == Status::InProgress)
					continue;

				auto status = engine->searchHandle->status();
				auto results = engine->searchHandle->getResults();
				auto statusString = engine->searchHandle->getStatusString();

				if (status == Status::Done && results.empty() && engine->params.nameOverride.empty())
				{
					if (engine->searchHandle->isAsyncBuilder())
					{
						std::unique_ptr<Handle> newHandle = engine->searchHandle->extract();
						if (newHandle)
							engine->searchHandle = std::move(newHandle);
						else
							engine->searchHandle = world.searchAgain(engine->name, engine->params);
					}
					else
					{
						engine->params.nameOverride = engine->params.gameName;
						engine->searchHandle = world.searchAgain(engine->name, engine->params);
					}
				}
				else
				{
					engine->searchHandle.reset();
					if (status == Status::Done)
					{
						engine->results = results;
						checkDone = true;
					}
					else if (status == Status::Error)
					{
						engine->error = statusString;
						if (scrapEngines.size() > 1)
							checkDone = true;
						else
							onSearchError(statusString, outcome);
					}
				}
			}

			if (checkDone && std::none_of(scrapEngines.cbegin(), scrapEngines.cend(), [](const std::unique_ptr<Engine>& engine)
			                     { return engine->searchHandle != nullptr; }))
				onSearchDone(true, world, outcome);
			else if (blockAccept && mdResolveHandle == nullptr)
			{
				if (checkDone)
					onSearchDone(false, world, outcome);
				outcome.updateBusyText = true;
				outcome.postBusyText = busyText();
				outcome.events.push_back({ EventKind::UpdateBusyAnim, "", false });
			}

			if (mdResolveHandle && mdResolveHandle->status() != Status::InProgress)
			{
				if (mdResolveHandle->status() == Status::Done)
				{
					Result result = mdResolveHandle->result();
					mdResolveHandle.reset();
					outcome.events.push_back({ EventKind::ResolveDone, "", false });
					outcome.hasResolveReturn = true;
					outcome.resolveReturn = returnResult(result, world);
				}
				else if (mdResolveHandle->status() == Status::Error)
				{
					outcome.events.push_back({ EventKind::ResolveError, mdResolveHandle->statusString(), false });
					mdResolveHandle.reset();
				}
			}

			return outcome;
		}
	};
}   // namespace OldScraperSearch
