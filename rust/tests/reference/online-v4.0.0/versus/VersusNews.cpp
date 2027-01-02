#include "versus/VersusNews.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/VersusHttp.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

using namespace Utils;

namespace
{
	using Clock = std::chrono::steady_clock;

	struct News
	{
		std::string results;
		EsVersusStage stage = EsVersusStage::Idle;
		bool hasLeft = false;

		bool operator==(const News&) const = default;
	};

	class Reporter
	{
	  public:
		Reporter(Window* window, std::string ticket, const EsVersusWatch* watch)
		    : mWindow(window), mTicket(std::move(ticket)), mWatch(watch), mThread([this]
		                                                                      { work(); })
		{
		}

		~Reporter()
		{
			mIsCancelled = true;
			mThread.join();
		}

		Reporter(const Reporter&) = delete;
		Reporter& operator=(const Reporter&) = delete;

		void leave()
		{
			read();
			const std::scoped_lock lock(mMutex);
			mWatch = nullptr;
			mNews.hasLeft = true;
		}

	  private:
		News read()
		{
			const std::scoped_lock lock(mMutex);
			if (mWatch != nullptr)
			{
				mNews.results.clear();
				mNews.stage = es_versus_progress(mWatch, &mNews.results, RustText::append);
			}
			return mNews;
		}

		// What the server knows then. Wrong when it does not answer
		EsVersusStanding send(const News& news) const
		{
			std::string request, error;
			es_versus_news(RustText::view(mTicket), RustText::view(news.results), news.stage, news.hasLeft, &request, RustText::append);
			const std::string answer = VersusHttp::ask("/v1/news", request, [this]
			    { return mIsCancelled.load(); }, error);
			return es_versus_standing(RustText::view(answer));
		}

		void work();
		void tell(const EsVersusStanding& standing) const;

		Window* mWindow;
		const std::string mTicket;
		std::mutex mMutex;
		const EsVersusWatch* mWatch;
		News mNews;
		std::atomic<bool> mIsCancelled = false;
		std::thread mThread;   // the last one: it uses the others
	};
	std::unique_ptr<Reporter> current;

	// Something new at once, and otherwise from time to time: a player who says nothing for a minute has left
	void Reporter::work()
	{
		constexpr auto pause = std::chrono::seconds(20);
		constexpr auto retry = std::chrono::seconds(10);
		constexpr int mostFailures = 4;   // the server refuses who insists

		News sent;
		auto next = Clock::now();
		for (int failures = 0; !mIsCancelled && failures < mostFailures;)
		{
			const News news = read();
			const bool isLate = Clock::now() >= next;
			if (!isLate && (news == sent || failures > 0))
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				continue;
			}
			const auto standing = send(news);
			if (standing.state == EsVersusStandingState::Over)
				return tell(standing);
			if (standing.state == EsVersusStandingState::Unknown)
				return;
			const bool isWrong = standing.state == EsVersusStandingState::Wrong;
			failures = isWrong ? failures + 1 : 0;
			sent = news;
			// once the player has left, the server makes its answer wait
			next = Clock::now() + (isWrong ? retry : (news.hasLeft ? std::chrono::seconds(1) : pause));
		}
	}

	void Reporter::tell(const EsVersusStanding& standing) const
	{
		if (standing.counted == 0 || mIsCancelled)
			return;
		const std::string change = (standing.change < 0 ? "" : "+") + std::to_string(standing.change);
		mWindow->displayNotificationMessage(_("RANKING") + ": " + String::format(_("%i points").c_str(), standing.rating) + " (" + change + ")");
	}
}   // namespace

void VersusNews::start(Window* window, const std::string& ticket, const EsVersusWatch* watch)
{
	stop();
	current = std::make_unique<Reporter>(window, ticket, watch);
}

void VersusNews::leave()
{
	if (current != nullptr)
		current->leave();
}

void VersusNews::stop()
{
	current.reset();
}
