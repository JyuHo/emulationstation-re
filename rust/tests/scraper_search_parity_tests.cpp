// Compares the scraper search logic, now in Rust, with the C++ ScraperSearchComponent it replaced
// (reference/OldScraperSearch.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldScraperSearch.h"

#include "es_rust_scraper_search.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	namespace Old = OldScraperSearch;

	int failures = 0;
	std::mt19937 generator(20261229);

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			printf("FAILED %s\n", what.c_str());
	}

	std::string escape(const std::string& text)
	{
		std::string out;
		for (unsigned char byte : text)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				out += static_cast<char>(byte);
			else
			{
				char buffer[8];
				snprintf(buffer, sizeof(buffer), "\\x%02X", byte);
				out += buffer;
			}
		}
		return out;
	}

	Old::Result randomResult();

	std::string randomText(int maxLength = 10)
	{
		static const std::string chars = "abcXYZ 0123:._-\xC3\xA9\x80\xFF";
		std::string text;
		const int length = below(maxLength + 1);
		for (int i = 0; i < length; ++i)
			text += chars[static_cast<size_t>(below(static_cast<int>(chars.size())))];
		return text;
	}

	std::string canonical(const std::vector<Old::Piece>& pieces)
	{
		std::string out;
		for (const Old::Piece& piece : pieces)
		{
			if (piece.isTranslated)
			{
				out += "\x01";
				out += piece.text;
				out += "\x02";
			}
			else
				out += piece.text;
		}
		return out;
	}

	struct PieceCollector
	{
		std::vector<Old::Piece> pieces;
	};

	void collectPiece(PieceCollector* collector, EsRowLabel piece)
	{
		collector->pieces.push_back({ Utils::RustText::text(piece.text), piece.isTranslated });
	}

	std::vector<Old::Piece> busyText(EsScraperSearch* state)
	{
		PieceCollector collector;
		es_scraper_search_busy_text(state, &collector, [](void* context, EsRowLabel piece)
		    { collectPiece(static_cast<PieceCollector*>(context), piece); });
		return collector.pieces;
	}

	std::vector<Old::Piece> errorText(const std::string& error)
	{
		PieceCollector collector;
		es_scraper_search_error_text(Utils::RustText::view(error), &collector, [](void* context, EsRowLabel piece)
		    { collectPiece(static_cast<PieceCollector*>(context), piece); });
		return collector.pieces;
	}

	struct FfiResult
	{
		std::string fields[8];
		std::vector<EsScraperSearchUrl> urls;
		EsScraperSearchResult view = {};

		void prepare(const Old::Result& result)
		{
			fields[0] = result.name;
			fields[1] = result.desc;
			fields[2] = result.rating;
			fields[3] = result.releaseDate;
			fields[4] = result.developer;
			fields[5] = result.publisher;
			fields[6] = result.genre;
			fields[7] = result.players;
			urls.clear();
			for (const auto& [id, url] : result.urls)
				urls.push_back({ id, Utils::RustText::view(url) });
			view = { Utils::RustText::view(fields[0]), Utils::RustText::view(fields[1]), Utils::RustText::view(fields[2]),
				Utils::RustText::view(fields[3]), Utils::RustText::view(fields[4]), Utils::RustText::view(fields[5]),
				Utils::RustText::view(fields[6]), Utils::RustText::view(fields[7]), urls.data(), urls.size() };
		}
	};

	struct HandleBlueprint
	{
		bool builder = false;
		Old::Status state = Old::Status::Done;
		std::vector<Old::Status> script;
		std::vector<Old::Result> results;
		std::string errorText;
		std::shared_ptr<HandleBlueprint> inner;
	};

	struct ResolveBlueprint
	{
		Old::Status state = Old::Status::Done;
		std::vector<Old::Status> script;
		std::string currentItem;
		std::string errorText;
		Old::Result result;
	};

	struct Queues
	{
		std::vector<HandleBlueprint> handles;
		size_t nextHandle = 0;
		std::vector<ResolveBlueprint> resolves;
		size_t nextResolve = 0;

		const HandleBlueprint& takeHandle()
		{
			static const HandleBlueprint fallback = { false, Old::Status::Done, {}, {}, "", nullptr };
			if (nextHandle < handles.size())
				return handles[nextHandle++];
			return fallback;
		}

		const ResolveBlueprint& takeResolve()
		{
			static const ResolveBlueprint fallback = { Old::Status::Done, {}, "", "", {} };
			if (nextResolve < resolves.size())
				return resolves[nextResolve++];
			return fallback;
		}
	};

	std::string statusName(Old::Status status)
	{
		switch (status)
		{
		case Old::Status::InProgress:
			return "in progress";
		case Old::Status::Error:
			return "error";
		case Old::Status::Done:
			return "done";
		}
		return "?";
	}

	class ScriptedHandle : public Old::Handle
	{
	  public:
		ScriptedHandle(const HandleBlueprint& blueprint, std::vector<std::string>* log)
		    : mBuilder(blueprint.builder), mState(blueprint.state), mScript(blueprint.script),
		      mResults(blueprint.builder ? std::vector<Old::Result>{} : blueprint.results),
		      mErrorText(blueprint.errorText), mLog(log)
		{
			if (blueprint.builder && blueprint.inner)
				mInner = std::make_unique<ScriptedHandle>(*blueprint.inner, log);
		}

		Old::Status status() override
		{
			mLog->push_back("status");
			if (!mScript.empty())
			{
				mState = mScript.front();
				mScript.erase(mScript.begin());
			}
			return mState;
		}

		const std::vector<Old::Result>& getResults() const override
		{
			mLog->push_back("results");
			return mResults;
		}

		std::string getStatusString() const override
		{
			mLog->push_back("statusString");
			if (mState == Old::Status::Error)
				return mErrorText;
			return mState == Old::Status::Done ? "done" : "in progress";
		}

		bool isAsyncBuilder() const override
		{
			return mBuilder;
		}

		std::unique_ptr<Old::Handle> extract() override
		{
			mLog->push_back("extract");
			if (mInner)
				return std::move(mInner);
			return nullptr;
		}

		std::string describe() const override
		{
			std::string text = mBuilder ? "builder " : "plain ";
			text += statusName(mState) + " script=" + std::to_string(mScript.size());
			text += " results=" + std::to_string(mResults.size());
			text += " error=" + escape(mErrorText);
			if (mInner)
				text += " inner=[" + mInner->describe() + "]";
			return text;
		}

	  private:
		bool mBuilder;
		Old::Status mState;
		std::vector<Old::Status> mScript;
		std::vector<Old::Result> mResults;
		std::string mErrorText;
		std::unique_ptr<ScriptedHandle> mInner;
		std::vector<std::string>* mLog;
	};

	class ScriptedResolve : public Old::ResolveHandle
	{
	  public:
		ScriptedResolve(const ResolveBlueprint& blueprint, std::vector<std::string>* log)
		    : mState(blueprint.state), mScript(blueprint.script), mItem(blueprint.currentItem),
		      mErrorText(blueprint.errorText), mResult(blueprint.result), mLog(log)
		{
		}

		Old::Status status() override
		{
			mLog->push_back("resolveStatus");
			if (!mScript.empty())
			{
				mState = mScript.front();
				mScript.erase(mScript.begin());
			}
			return mState;
		}

		std::string currentItem() const override
		{
			mLog->push_back("resolveItem");
			return mItem;
		}

		std::string statusString() const override
		{
			mLog->push_back("resolveString");
			if (mState == Old::Status::Error)
				return mErrorText;
			return mState == Old::Status::Done ? "done" : "in progress";
		}

		Old::Result result() const override
		{
			mLog->push_back("resolveResult");
			return mResult;
		}

		std::string describe() const override
		{
			return statusName(mState) + " item=" + escape(mItem) + " error=" + escape(mErrorText) +
			    " result=" + escape(mResult.name);
		}

	  private:
		Old::Status mState;
		std::vector<Old::Status> mScript;
		std::string mItem;
		std::string mErrorText;
		Old::Result mResult;
		std::vector<std::string>* mLog;
	};

	std::unique_ptr<Old::Handle> makeHandle(const HandleBlueprint& blueprint, std::vector<std::string>* log)
	{
		return std::make_unique<ScriptedHandle>(blueprint, log);
	}

	std::unique_ptr<Old::ResolveHandle> makeResolve(const ResolveBlueprint& blueprint, std::vector<std::string>* log)
	{
		return std::make_unique<ScriptedResolve>(blueprint, log);
	}

	struct OldWorld : Old::World
	{
		Queues queues;
		std::vector<std::string> log;
		std::vector<std::string> registry;
		bool validConfigured = true;

		std::unique_ptr<Old::Handle> createHandle(const std::string& name, bool asyncBuilder, bool queryIsManualScrape) override
		{
			log.push_back("create " + name + (asyncBuilder ? " async" : " sync") + (queryIsManualScrape ? " manual" : " auto"));
			return makeHandle(queues.takeHandle(), &log);
		}

		std::unique_ptr<Old::Handle> searchAgain(const std::string& name, const Old::Params& params) override
		{
			log.push_back("again " + name + " " + params.nameOverride);
			return makeHandle(queues.takeHandle(), &log);
		}

		std::unique_ptr<Old::ResolveHandle> createResolve(const Old::Result&) override
		{
			log.push_back("resolve");
			return makeResolve(queues.takeResolve(), &log);
		}

		std::vector<std::string> scraperList() override
		{
			return registry;
		}

		bool isValidConfiguredScraper() override
		{
			return validConfigured;
		}
	};

	struct NewEngine
	{
		std::string name;
		Old::Params params;
		std::unique_ptr<Old::Handle> handle;
		std::vector<Old::Result> results;
		std::string error;
	};

	struct NewWorld
	{
		Queues queues;
		std::vector<std::string> log;
		std::vector<std::string> registry;
		bool validConfigured = true;
		std::vector<NewEngine> engines;
		std::unique_ptr<Old::ResolveHandle> resolve;
		std::vector<Old::Result> cachedResults;
		Old::Params initialParams;

		std::unique_ptr<Old::Handle> createHandle(const std::string& name, bool asyncBuilder, bool queryIsManualScrape)
		{
			log.push_back("create " + name + (asyncBuilder ? " async" : " sync") + (queryIsManualScrape ? " manual" : " auto"));
			return makeHandle(queues.takeHandle(), &log);
		}

		std::unique_ptr<Old::Handle> searchAgain(const std::string& name, const Old::Params& params)
		{
			log.push_back("again " + name + " " + params.nameOverride);
			return makeHandle(queues.takeHandle(), &log);
		}

		std::unique_ptr<Old::ResolveHandle> createResolve(const Old::Result&)
		{
			log.push_back("resolve");
			return makeResolve(queues.takeResolve(), &log);
		}
	};

	bool sameResult(const Old::Result& a, const Old::Result& b)
	{
		return a.name == b.name && a.desc == b.desc && a.rating == b.rating && a.releaseDate == b.releaseDate &&
		    a.developer == b.developer && a.publisher == b.publisher && a.genre == b.genre && a.players == b.players &&
		    a.urls == b.urls;
	}

	bool sameResults(const std::vector<Old::Result>& a, const std::vector<Old::Result>& b)
	{
		if (a.size() != b.size())
			return false;
		for (size_t i = 0; i < a.size(); ++i)
			if (!sameResult(a[i], b[i]))
				return false;
		return true;
	}

	std::string describeHandle(const std::unique_ptr<Old::Handle>& handle)
	{
		return handle ? handle->describe() : "none";
	}

	std::string describeResolve(const std::unique_ptr<Old::ResolveHandle>& handle)
	{
		return handle ? handle->describe() : "none";
	}

	void compareEngines(const std::vector<std::unique_ptr<Old::Engine>>& oldEngines, const std::vector<NewEngine>& newEngines)
	{
		check(oldEngines.size() == newEngines.size(), "engine count");
		const size_t count = std::min(oldEngines.size(), newEngines.size());
		for (size_t i = 0; i < count; ++i)
		{
			const Old::Engine& old = *oldEngines[i];
			const NewEngine& now = newEngines[i];
			const std::string where = "engine " + std::to_string(i);
			check(old.name == now.name, where + " name");
			check(old.params.isManualScrape == now.params.isManualScrape, where + " manual");
			check(old.params.nameOverride == now.params.nameOverride, where + " override");
			check(old.params.gameName == now.params.gameName, where + " game name");
			check(old.error == now.error, where + " error");
			check(sameResults(old.results, now.results), where + " results");
			const std::string oldHandle = describeHandle(old.searchHandle);
			const std::string newHandle = describeHandle(now.handle);
			check(oldHandle == newHandle, where + " handle old=" + oldHandle + " new=" + newHandle);
		}
	}

	void compareLogs(const std::vector<std::string>& oldLog, const std::vector<std::string>& newLog)
	{
		if (oldLog == newLog)
			return;
		check(false, "logs differ");
		for (size_t i = 0; i < std::min(oldLog.size(), newLog.size()) && i < 6; ++i)
			if (oldLog[i] != newLog[i])
				printf("  log %zu: old=%s new=%s\n", i, oldLog[i].c_str(), newLog[i].c_str());
		printf("  old log size=%zu new log size=%zu\n", oldLog.size(), newLog.size());
	}

	void compareState(Old::Component& oldComponent, OldWorld& oldWorld, EsScraperSearch* state, NewWorld& newWorld)
	{
		compareLogs(oldWorld.log, newWorld.log);
		compareEngines(oldComponent.scrapEngines, newWorld.engines);
		check(describeResolve(oldComponent.mdResolveHandle) == describeResolve(newWorld.resolve), "resolve handle");
		check(canonical(oldComponent.busyText()) == canonical(busyText(state)), "busy text");
		check(oldComponent.blockAccept == es_scraper_search_is_blocked(state), "blocked");
		oldWorld.log.clear();
		newWorld.log.clear();
	}

	void fillFfiSources(
	    const Old::Sources& sources, bool isManualScrape, const std::vector<EsText>& registryViews,
	    const std::vector<uint8_t>& supported, std::vector<EsText>& texts, EsScraperSearchSources& ffi,
	    const std::string& excluded, const std::string& configured, const std::string& nameOverride)
	{
		texts = { Utils::RustText::view(excluded), Utils::RustText::view(configured), Utils::RustText::view(nameOverride) };
		ffi = { { registryViews.data(), registryViews.size() }, supported.data(), texts[0], texts[1],
			sources.configuredExists, sources.configuredSupported, texts[2], isManualScrape };
	}

	void performSearch(Old::Component& oldComponent, OldWorld& oldWorld, EsScraperSearch* state, NewWorld& newWorld,
	    const Old::Params& params, const Old::Sources& sources)
	{
		oldWorld.registry = sources.registry;
		newWorld.registry = sources.registry;
		oldComponent.search(params, sources, oldWorld);

		newWorld.engines.clear();
		newWorld.resolve.reset();
		newWorld.cachedResults.clear();
		newWorld.initialParams = params;
		es_scraper_search_begin(state);

		struct Ignored
		{
			bool hasResult = false;
		} ignored;
		es_scraper_search_update_info_pane(state, 0, false, Utils::RustText::view(std::string()), &ignored,
		    [](void* context, const EsScraperSearchInfoPane* pane)
		    { static_cast<Ignored*>(context)->hasResult = pane->hasResult; });

		const std::vector<std::string>& registry = sources.registry;
		const std::vector<EsText> registryViews = Utils::RustText::views(registry);
		std::vector<uint8_t> supported;
		supported.reserve(registry.size());
		for (size_t i = 0; i < registry.size(); ++i)
			supported.push_back(i < sources.supported.size() && sources.supported[i] ? 1 : 0);

		std::vector<EsText> texts;
		EsScraperSearchSources ffiSources = {};
		fillFfiSources(sources, params.isManualScrape, registryViews, supported, texts, ffiSources, sources.excluded, sources.configured, params.nameOverride);

		es_scraper_search_choose(state, &ffiSources, &newWorld, [](void* context, const EsScraperSearchStart* engine)
		    {
			NewWorld* world = static_cast<NewWorld*>(context);
			const std::string name = Utils::RustText::text(engine->name);
			const bool asyncBuilder = engine->kind == EsScraperSearchStartKind::AsyncBuilder;
			NewEngine next;
			next.name = name;
			next.params = world->initialParams;
			next.params.isManualScrape = true;
			next.handle = world->createHandle(name, asyncBuilder, engine->queryIsManualScrape);
			const bool made = next.handle != nullptr;
			world->engines.push_back(std::move(next));
			return made; });

		compareState(oldComponent, oldWorld, state, newWorld);
	}

	struct UpdateCompiled
	{
		bool updateBusyAnim = false;
		bool hasMessage = false;
		struct Event
		{
			Old::EventKind kind;
			std::string text;
			bool flag;
		};
		std::vector<Event> events;
	};

	Old::EventKind ffiKind(EsScraperSearchEvent kind)
	{
		switch (kind)
		{
		case EsScraperSearchEvent::SearchError:
			return Old::EventKind::SearchError;
		case EsScraperSearchEvent::SearchDone:
			return Old::EventKind::SearchDone;
		case EsScraperSearchEvent::UpdateBusyAnim:
			return Old::EventKind::UpdateBusyAnim;
		case EsScraperSearchEvent::ResolveDone:
			return Old::EventKind::ResolveDone;
		case EsScraperSearchEvent::ResolveError:
			return Old::EventKind::ResolveError;
		}
		return Old::EventKind::UpdateBusyAnim;
	}

	EsScraperSearchHost makeHost(NewWorld* world)
	{
		return {
			world,
			[](void* context) -> EsScraperSearchStatus
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (!world->resolve)
				    return EsScraperSearchStatus::InProgress;
			    return static_cast<EsScraperSearchStatus>(world->resolve->status());
			},
			[](void* context, void* out, EsAppend append)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (world->resolve)
			    {
				    const std::string item = world->resolve->currentItem();
				    append(out, reinterpret_cast<const uint8_t*>(item.data()), item.size());
			    }
			},
			[](void* context, void* out, EsAppend append)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (world->resolve)
			    {
				    const std::string text = world->resolve->statusString();
				    append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
			    }
			},
			[](void* context, size_t engine) -> EsScraperSearchStatus
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (engine >= world->engines.size() || !world->engines[engine].handle)
				    return EsScraperSearchStatus::InProgress;
			    return static_cast<EsScraperSearchStatus>(world->engines[engine].handle->status());
			},
			[](void* context, size_t engine, void* out, void (*add)(void*, const EsScraperSearchResult*))
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    world->cachedResults = world->engines[engine].handle->getResults();
			    for (const Old::Result& result : world->cachedResults)
			    {
				    FfiResult view;
				    view.prepare(result);
				    add(out, &view.view);
			    }
			},
			[](void* context, size_t engine, void* out, EsAppend append)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (engine < world->engines.size() && world->engines[engine].handle)
			    {
				    const std::string text = world->engines[engine].handle->getStatusString();
				    append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
			    }
			},
			[](void* context, size_t engine) -> EsScraperSearchExtract
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (engine >= world->engines.size() || !world->engines[engine].handle)
				    return EsScraperSearchExtract::NotBuilder;
			    Old::Handle* handle = world->engines[engine].handle.get();
			    if (!handle->isAsyncBuilder())
				    return EsScraperSearchExtract::NotBuilder;
			    std::unique_ptr<Old::Handle> extracted = handle->extract();
			    if (!extracted)
				    return EsScraperSearchExtract::NoHandle;
			    world->engines[engine].handle = std::move(extracted);
			    return EsScraperSearchExtract::Extracted;
			},
			[](void* context, size_t engine) -> bool
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    NewEngine& entry = world->engines[engine];
			    entry.handle = world->searchAgain(entry.name, entry.params);
			    return entry.handle != nullptr;
			},
			[](void* context, size_t engine, EsText nameOverride) -> bool
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    NewEngine& entry = world->engines[engine];
			    entry.params.nameOverride = Utils::RustText::text(nameOverride);
			    entry.handle = world->searchAgain(entry.name, entry.params);
			    return entry.handle != nullptr;
			},
			[](void* context, size_t engine, void* out, EsAppend append)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (engine < world->engines.size())
			    {
				    const std::string& name = world->engines[engine].params.gameName;
				    append(out, reinterpret_cast<const uint8_t*>(name.data()), name.size());
			    }
			},
			[](void* context, size_t engine)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    if (engine < world->engines.size())
				    world->engines[engine].handle.reset();
			},
			[](void* context, size_t engine)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    world->engines[engine].results = world->cachedResults;
			},
			[](void* context, size_t engine, EsText error)
			{
			    NewWorld* world = static_cast<NewWorld*>(context);
			    world->engines[engine].error = Utils::RustText::text(error);
			}
		};
	}

	void compareDonePlans(const Old::DonePlan& oldPlan, const Old::DonePlan& newPlan)
	{
		check(oldPlan.resetCursor == newPlan.resetCursor, "done reset cursor");
		check(oldPlan.items.size() == newPlan.items.size(), "done item count");
		const size_t count = std::min(oldPlan.items.size(), newPlan.items.size());
		for (size_t i = 0; i < count; ++i)
		{
			const Old::DoneItem& a = oldPlan.items[i];
			const Old::DoneItem& b = newPlan.items[i];
			const std::string where = "done item " + std::to_string(i);
			check(a.kind == b.kind, where + " kind");
			check(canonical({ a.text }) == canonical({ b.text }), where + " text");
			check(a.userData == b.userData, where + " user data");
			check(a.engine == b.engine, where + " engine");
			check(a.result == b.result, where + " result");
		}
	}

	struct DoneCollector
	{
		Old::DonePlan plan;
	};

	void performDonePlan(EsScraperSearch* state, NewWorld& world, bool isReallyFinished, bool validConfigured, DoneCollector& collector)
	{
		const std::vector<EsText> registryViews = Utils::RustText::views(world.registry);
		collector.plan.items.clear();
		collector.plan.resetCursor = es_scraper_search_plan_done(state, isReallyFinished, validConfigured,
		    { registryViews.data(), registryViews.size() }, &collector,
		    [](void* context, const EsScraperSearchDoneItem* item)
		    {
			DoneCollector* collector = static_cast<DoneCollector*>(context);
			Old::DoneItem converted;
			switch (item->kind)
			{
			case EsScraperSearchDoneKind::InvalidConfigured:
				converted.kind = Old::DoneKind::InvalidConfigured;
				break;
			case EsScraperSearchDoneKind::SkipRow:
				converted.kind = Old::DoneKind::SkipRow;
				break;
			case EsScraperSearchDoneKind::Group:
				converted.kind = Old::DoneKind::Group;
				break;
			case EsScraperSearchDoneKind::Row:
				converted.kind = Old::DoneKind::Row;
				break;
			}
			converted.text = { Utils::RustText::text(item->text.text), item->text.isTranslated };
			converted.userData = Utils::RustText::text(item->userData);
			converted.engine = item->engine;
			converted.result = item->result;
			collector->plan.items.push_back(std::move(converted)); });
	}

	std::vector<Old::Piece> ffiReturnResult(EsScraperSearch* state, const Old::Result& result, bool& hasMedia)
	{
		FfiResult view;
		view.prepare(result);
		PieceCollector collector;
		hasMedia = es_scraper_search_return_result(state, &view.view, &collector, [](void* context, EsRowLabel piece)
		    { collectPiece(static_cast<PieceCollector*>(context), piece); });
		return collector.pieces;
	}

	void performUpdate(Old::Component& oldComponent, OldWorld& oldWorld, EsScraperSearch* state, NewWorld& newWorld)
	{
		const Old::UpdateOutcome expected = oldComponent.update(oldWorld);

		UpdateCompiled actual;
		PieceCollector messageCollector;
		EsScraperSearchHost host = makeHost(&newWorld);
		EsScraperSearchUpdate info = {};
		es_scraper_search_update(state, &host, &messageCollector, [](void* context, EsRowLabel piece)
		    { collectPiece(static_cast<PieceCollector*>(context), piece); }, &actual, [](void* context, EsScraperSearchEvent kind, EsText text, bool flag)
		    {
				UpdateCompiled* compiled = static_cast<UpdateCompiled*>(context);
				compiled->events.push_back({ ffiKind(kind), Utils::RustText::text(text), flag }); }, &info);

		check(expected.updateBusyAnim == info.updateBusyAnim, "update busy anim");
		check(expected.hasBusyText == info.hasMessage, "update message presence");
		if (expected.hasBusyText && info.hasMessage)
			check(canonical(expected.busyText) == canonical(messageCollector.pieces), "update message text");

		check(expected.events.size() == actual.events.size(), "event count");
		const size_t eventCount = std::min(expected.events.size(), actual.events.size());
		for (size_t i = 0; i < eventCount; ++i)
		{
			const Old::Event& want = expected.events[i];
			const UpdateCompiled::Event& got = actual.events[i];
			check(want.kind == got.kind, "event kind");
			check(want.text == got.text, "event text");
			check(want.flag == got.flag, "event flag");
			if (want.kind == Old::EventKind::SearchError || want.kind == Old::EventKind::ResolveError)
				check(canonical(Old::errorMessage(want.text)) == canonical(errorText(want.text)), "error message");
		}

		bool sawDone = false;
		bool sawBusy = false;
		bool sawResolve = false;
		for (const UpdateCompiled::Event& event : actual.events)
		{
			if (event.kind == Old::EventKind::SearchDone)
			{
				sawDone = true;
				check(expected.hasDonePlan, "done plan presence");
				DoneCollector collector;
				performDonePlan(state, newWorld, event.flag, newWorld.validConfigured, collector);
				compareDonePlans(expected.donePlan, collector.plan);
				if (event.flag)
					es_scraper_search_finish_done(state);
			}
			else if (event.kind == Old::EventKind::UpdateBusyAnim)
			{
				sawBusy = true;
				check(expected.updateBusyText, "busy anim text presence");
				check(canonical(expected.postBusyText) == canonical(busyText(state)), "busy anim text");
			}
			else if (event.kind == Old::EventKind::ResolveDone)
			{
				sawResolve = true;
				check(expected.hasResolveReturn, "resolve return presence");
				check(newWorld.resolve != nullptr, "resolve handle present");
				if (newWorld.resolve)
				{
					const Old::Result result = newWorld.resolve->result();
					newWorld.resolve.reset();
					bool hasMedia = false;
					const std::vector<Old::Piece> pieces = ffiReturnResult(state, result, hasMedia);
					check(hasMedia == expected.resolveReturn.hasMedia, "resolve return media");
					check(!hasMedia == expected.resolveReturn.accepted, "resolve return accepted");
					check(canonical(pieces) == canonical(expected.resolveReturn.busyText), "resolve return busy text");
					if (hasMedia)
						newWorld.resolve = newWorld.createResolve(result);
				}
			}
			else if (event.kind == Old::EventKind::ResolveError)
			{
				newWorld.resolve.reset();
			}
		}
		check(expected.hasDonePlan == sawDone, "expected done plan event");
		check(expected.updateBusyText == sawBusy, "expected busy text event");
		check(expected.hasResolveReturn == sawResolve, "expected resolve event");

		compareState(oldComponent, oldWorld, state, newWorld);
	}

	void performReturn(Old::Component& oldComponent, OldWorld& oldWorld, EsScraperSearch* state, NewWorld& newWorld)
	{
		Old::Result result = randomResult();
		if (oldComponent.mdResolveHandle && !result.hasMedia())
			result.urls[Old::Image] = randomText(20) + "x";
		const Old::ReturnOutcome expected = oldComponent.returnResult(result, oldWorld);
		bool hasMedia = false;
		const std::vector<Old::Piece> pieces = ffiReturnResult(state, result, hasMedia);
		if (hasMedia)
			newWorld.resolve = newWorld.createResolve(result);

		check(hasMedia == expected.hasMedia, "return has media");
		check(!hasMedia == expected.accepted, "return accepted");
		check(canonical(pieces) == canonical(expected.busyText), "return busy text");
		compareState(oldComponent, oldWorld, state, newWorld);
	}

	void performStop(Old::Component& oldComponent, OldWorld& oldWorld, EsScraperSearch* state, NewWorld& newWorld)
	{
		oldComponent.stop();
		for (NewEngine& engine : newWorld.engines)
			engine.handle.reset();
		newWorld.resolve.reset();
		es_scraper_search_stop(state);
		compareState(oldComponent, oldWorld, state, newWorld);
	}

	std::string oldInputName(Old::InputAction action)
	{
		switch (action)
		{
		case Old::InputAction::None:
			return "None";
		case Old::InputAction::Consume:
			return "Consume";
		case Old::InputAction::StopAndDone:
			return "StopAndDone";
		}
		return "?";
	}

	std::string newInputName(EsScraperSearchInputAction action)
	{
		switch (action)
		{
		case EsScraperSearchInputAction::None:
			return "None";
		case EsScraperSearchInputAction::Consume:
			return "Consume";
		case EsScraperSearchInputAction::StopAndDone:
			return "StopAndDone";
		}
		return "?";
	}

	void performInput(Old::Component& oldComponent, EsScraperSearch* state)
	{
		const bool isBackDown = yes();
		const bool isOkDown = yes();
		const Old::InputAction expected = oldComponent.input(isBackDown, isOkDown);
		const EsScraperSearchInputAction actual = es_scraper_search_input(state, isBackDown, isOkDown);
		check(oldInputName(expected) == newInputName(actual), "input action");
	}

	struct InfoCollector
	{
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

	void performInfoPane(Old::Component& oldComponent, EsScraperSearch* state)
	{
		static const char* const USER_DATA[] = { "", "0", "1", "2", "10", "x", "-1", " 1" };
		const int cursor = below(5) - 1;
		const bool isListSelected = yes();
		const std::string userData = USER_DATA[below(static_cast<int>(sizeof(USER_DATA) / sizeof(USER_DATA[0])))];
		check(oldComponent.selectedIndex(isListSelected, userData) ==
		        es_scraper_search_selected_index(state, isListSelected, Utils::RustText::view(userData)),
		    "selected index");
		const Old::InfoPane expected = oldComponent.updateInfoPane(cursor, isListSelected, userData);
		InfoCollector actual;
		const bool updated = es_scraper_search_update_info_pane(state, cursor, isListSelected, Utils::RustText::view(userData), &actual,
		    [](void* context, const EsScraperSearchInfoPane* pane)
		    {
			    InfoCollector* collector = static_cast<InfoCollector*>(context);
			    collector->hasResult = pane->hasResult;
			    collector->ratingVisible = pane->ratingVisible;
			    collector->name = Utils::RustText::text(pane->name);
			    collector->desc = Utils::RustText::text(pane->desc);
			    collector->thumbnail = Utils::RustText::text(pane->thumbnail);
			    collector->rating = Utils::RustText::text(pane->rating);
			    collector->releaseDate = Utils::RustText::text(pane->releaseDate);
			    collector->developer = Utils::RustText::text(pane->developer);
			    collector->publisher = Utils::RustText::text(pane->publisher);
			    collector->genre = Utils::RustText::text(pane->genre);
			    collector->players = Utils::RustText::text(pane->players);
		    });
		check(expected.updated == updated, "info pane updated");
		if (!updated)
			return;
		check(expected.hasResult == actual.hasResult, "info pane has result");
		check(expected.ratingVisible == actual.ratingVisible, "info pane rating visible");
		check(expected.name == actual.name, "info pane name");
		check(expected.desc == actual.desc, "info pane desc");
		check(expected.thumbnail == actual.thumbnail, "info pane thumbnail");
		check(expected.rating == actual.rating, "info pane rating");
		check(expected.releaseDate == actual.releaseDate, "info pane release date");
		check(expected.developer == actual.developer, "info pane developer");
		check(expected.publisher == actual.publisher, "info pane publisher");
		check(expected.genre == actual.genre, "info pane genre");
		check(expected.players == actual.players, "info pane players");
	}

	Old::Result randomResult()
	{
		Old::Result result;
		result.name = randomText(12);
		result.desc = randomText(30);
		static const char* const RATINGS[] = { "", "0.5", "-1", "abc", "1", "0.75", "-0.5", " 2", "1.5" };
		result.rating = RATINGS[below(static_cast<int>(sizeof(RATINGS) / sizeof(RATINGS[0])))];
		result.releaseDate = randomText(12);
		result.developer = randomText(12);
		result.publisher = randomText(12);
		result.genre = randomText(12);
		result.players = randomText(8);

		static const uint8_t URL_IDS[] = { Old::Image, Old::Video, Old::Marquee, Old::Manual, Old::Map, Old::Bezel,
			Old::Thumbnail, 26, 32 };
		for (uint8_t id : URL_IDS)
		{
			if (yes() && (yes() || id == Old::Image || id == Old::Thumbnail))
				result.urls[id] = yes() ? randomText(25) : "";
		}
		return result;
	}

	HandleBlueprint randomPlain()
	{
		HandleBlueprint blueprint;
		blueprint.builder = false;
		const int kind = below(10);
		blueprint.state = kind < 5 ? Old::Status::Done : (kind < 7 ? Old::Status::Error : Old::Status::InProgress);
		if (yes())
			blueprint.results.push_back(randomResult());
		if (yes() && blueprint.results.size() < 3)
			blueprint.results.push_back(randomResult());
		if (blueprint.state == Old::Status::Error || yes())
			blueprint.errorText = randomText(12);
		if (below(4) == 0)
		{
			blueprint.script.push_back(yes() ? Old::Status::InProgress : Old::Status::Done);
			if (yes())
				blueprint.script.push_back(yes() ? Old::Status::Error : Old::Status::Done);
		}
		return blueprint;
	}

	HandleBlueprint randomHandle()
	{
		HandleBlueprint blueprint;
		if (yes())
		{
			blueprint.builder = true;
			blueprint.state = yes() ? Old::Status::Done : (yes() ? Old::Status::Error : Old::Status::InProgress);
			if (blueprint.state == Old::Status::Done && yes())
				blueprint.inner = std::make_shared<HandleBlueprint>(randomPlain());
			if (yes())
				blueprint.errorText = randomText(12);
			if (below(4) == 0)
			{
				blueprint.script.push_back(Old::Status::InProgress);
				if (yes())
					blueprint.script.push_back(Old::Status::Done);
			}
			return blueprint;
		}
		return randomPlain();
	}

	ResolveBlueprint randomResolve()
	{
		ResolveBlueprint blueprint;
		const int kind = below(10);
		blueprint.state = kind < 5 ? Old::Status::Done : (kind < 7 ? Old::Status::Error : Old::Status::InProgress);
		blueprint.currentItem = randomText(12);
		blueprint.errorText = randomText(12);
		Old::Result result;
		result.name = randomText(12);
		result.desc = randomText(15);
		result.rating = yes() ? "0.5" : randomText(5);
		result.releaseDate = randomText(10);
		result.developer = randomText(10);
		result.publisher = randomText(10);
		result.genre = randomText(10);
		result.players = randomText(6);
		blueprint.result = result;
		if (below(3) == 0)
		{
			blueprint.script.push_back(Old::Status::InProgress);
			if (yes())
				blueprint.script.push_back(yes() ? Old::Status::Error : Old::Status::Done);
		}
		return blueprint;
	}

	Queues randomQueues()
	{
		Queues queues;
		const int handleCount = 10 + below(20);
		for (int i = 0; i < handleCount; ++i)
			queues.handles.push_back(randomHandle());
		const int resolveCount = 5 + below(8);
		for (int i = 0; i < resolveCount; ++i)
			queues.resolves.push_back(randomResolve());
		return queues;
	}

	Old::Sources randomSources()
	{
		static const char* const NAMES[] = { "ScreenScraper", "TheGamesDB", "IGDB", "ArcadeDB", "Steam", "SteamGridDB", "HfsDB" };
		const int candidateCount = below(6) + 1;
		std::vector<std::string> compiled;
		for (int i = 0; i < candidateCount; ++i)
		{
			const std::string name = NAMES[below(static_cast<int>(sizeof(NAMES) / sizeof(NAMES[0])))];
			if (std::find(compiled.cbegin(), compiled.cend(), name) == compiled.cend())
				compiled.push_back(name);
		}

		std::vector<bool> supportedByName;
		for (size_t i = 0; i < compiled.size(); ++i)
			supportedByName.push_back(below(4) != 0);

		Old::Sources sources;
		for (size_t i = 0; i < compiled.size(); ++i)
		{
			sources.registry.push_back(compiled[i]);
			sources.supported.push_back(supportedByName[i]);
		}
		if (compiled.size() > 1 && below(10) == 0)
		{
			const size_t duplicate = static_cast<size_t>(below(static_cast<int>(compiled.size())));
			sources.registry.push_back(compiled[duplicate]);
			bool supported = false;
			for (size_t i = 0; i < compiled.size(); ++i)
				if (compiled[i] == compiled[duplicate])
					supported = supportedByName[i];
			sources.supported.push_back(supported);
		}

		const int excludedCount = below(3);
		for (int i = 0; i < excludedCount; ++i)
		{
			if (i > 0 || (yes() && below(4) == 0))
				sources.excluded += ";";
			if (yes())
				sources.excluded += compiled[static_cast<size_t>(below(static_cast<int>(compiled.size())))];
		}
		if (yes() && below(4) == 0)
			sources.excluded += ";";

		if (yes())
			sources.configured = compiled[static_cast<size_t>(below(static_cast<int>(compiled.size())))];
		else
			sources.configured = randomText(12);
		sources.configuredExists = std::find(compiled.cbegin(), compiled.cend(), sources.configured) != compiled.cend();
		sources.configuredSupported = false;
		if (sources.configuredExists)
		{
			for (size_t i = 0; i < compiled.size(); ++i)
				if (compiled[i] == sources.configured)
					sources.configuredSupported = supportedByName[i];
		}

		sources.nameOverride = yes() ? randomText(12) : "";

		const auto excluded = Old::split(sources.excluded, ';');
		bool hasNormal = false;
		for (size_t i = 0; i < sources.registry.size(); ++i)
			if (sources.supported[i] && std::find(excluded.cbegin(), excluded.cend(), sources.registry[i]) == excluded.cend())
				hasNormal = true;
		if (!hasNormal && !sources.configuredExists)
		{
			sources.configured = compiled[0];
			sources.configuredExists = true;
			sources.configuredSupported = supportedByName[0];
		}
		return sources;
	}

	void oneScenario()
	{
		Old::Component oldComponent;
		OldWorld oldWorld;
		NewWorld newWorld;
		EsScraperSearch* state = es_scraper_search_new();

		Old::Params params;
		params.isManualScrape = yes();
		params.nameOverride = yes() ? "" : randomText(12);
		params.gameName = randomText(15);

		Old::Sources sources = randomSources();
		Queues queues = randomQueues();
		oldWorld.queues = queues;
		newWorld.queues = queues;
		oldWorld.validConfigured = newWorld.validConfigured = yes();
		performSearch(oldComponent, oldWorld, state, newWorld, params, sources);

		for (int step = 0, steps = 3 + below(14); step < steps; ++step)
		{
			const int action = below(20);
			if (action < 12)
			{
				if (below(5) == 0)
					oldWorld.validConfigured = newWorld.validConfigured = yes();
				performUpdate(oldComponent, oldWorld, state, newWorld);
			}
			else if (action < 15)
				performReturn(oldComponent, oldWorld, state, newWorld);
			else if (action < 17)
				performInput(oldComponent, state);
			else if (action < 18)
				performInfoPane(oldComponent, state);
			else if (action == 18)
				performStop(oldComponent, oldWorld, state, newWorld);
			else
			{
				params.isManualScrape = yes();
				params.nameOverride = yes() ? "" : randomText(12);
				params.gameName = randomText(15);
				sources = randomSources();
				queues = randomQueues();
				oldWorld.queues = queues;
				newWorld.queues = queues;
				oldWorld.validConfigured = newWorld.validConfigured = yes();
				performSearch(oldComponent, oldWorld, state, newWorld, params, sources);
			}
		}

		es_scraper_search_free(state);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 600; ++i)
		oneScenario();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
