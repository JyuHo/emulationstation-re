#pragma once

// What the screensaver did before its logic was written in Rust, for the parity test: the state
// machine and the media selection of SystemScreenSaver, the labels, decorations, date and time of
// GameScreenSaverBase, and the fade and placement of VideoScreenSaver and ImageScreenSaver. It uses
// a World of fake settings, files, games and side effects, and the JSON reader of Utils::Json.

#include "utils/JsonDocument.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

namespace OldScreensaver
{
	const int FADE_TIME = 500;
	const int DATE_TIME_UPDATE_INTERVAL = 100;
	const int STATIC_SCREENSAVER_POLL_INTERVAL = 100;
	const int SUBTITLE_DURATION = 4000;
	const int SUBTITLE_FADE = 150;

	enum class Level
	{
		Error,
		Debug
	};

	enum class State
	{
		Inactive,
		FadeOutWindow,
		FadeInVideo,
		Active
	};

	enum class MediaKind
	{
		None,
		Video,
		Image
	};

	enum class RenderKind
	{
		None,
		Video,
		Image,
		Static
	};

	enum class Viewing
	{
		Other,
		GameList,
		SystemSelect
	};

	enum class LaunchDecision
	{
		Nothing,
		Launch,
		GoToGameList
	};

	struct SystemInfo
	{
		uint64_t id = 0;
		bool isGameSystem = false;
		bool isCollection = false;
		bool hasImageViewerPlatform = false;
		bool hasIgnorePlatform = false;
	};

	struct DecorationSet
	{
		std::string name;
		std::string path;
		std::string imageUrl;
	};

	struct World
	{
		virtual ~World() = default;

		virtual std::string settingString(const std::string& name) = 0;
		virtual bool settingBool(const std::string& name) = 0;
		virtual int settingInt(const std::string& name) = 0;
		virtual std::string systemConf(const std::string& name) = 0;
		virtual int random(int max) = 0;
		virtual void log(Level level, const std::string& text) = 0;
		virtual int64_t now() = 0;
		virtual std::string formatTime(int64_t timestamp, const std::string& format) = 0;
		virtual std::string language() = 0;
		virtual bool exists(const std::string& path) = 0;
		virtual bool isDirectory(const std::string& path) = 0;
		virtual bool isRegularFile(const std::string& path) = 0;
		virtual std::vector<std::string> dirContent(const std::string& dir, bool recursive) = 0;
		virtual std::string readText(const std::string& path) = 0;
		virtual std::string screenshotPath() = 0;
		virtual std::string menuFontPath() = 0;
		virtual float letterHeight(int size, const std::string& fontPath) = 0;
		virtual std::vector<SystemInfo> systems() = 0;
		virtual std::vector<uint64_t> filesRecursive(uint64_t system) = 0;
		virtual std::string gameVideoPath(uint64_t game) = 0;
		virtual std::string gameImagePath(uint64_t game) = 0;
		virtual std::string gameMarqueePath(uint64_t game) = 0;
		virtual std::string gamePath(uint64_t game) = 0;
		virtual std::string gameName(uint64_t game) = 0;
		virtual std::string gameSystemName(uint64_t game) = 0;
		virtual std::string gameSystemFullName(uint64_t game) = 0;
		virtual std::string gameSourceSystemName(uint64_t game) = 0;
		virtual std::string gameSourceSystemFullName(uint64_t game) = 0;
		virtual bool gameIsRemote(uint64_t game) = 0;
		virtual std::vector<DecorationSet> decorationSets(uint64_t game) = 0;
		virtual void fireEvent(const std::string& name, const std::vector<std::string>& args) = 0;
		virtual Viewing viewing() = 0;
		virtual uint64_t gameListCursor() = 0;
		virtual std::string selectedSystemName() = 0;
		virtual bool suspendSupported() = 0;
		virtual void suspend() = 0;
		virtual int powerMode() = 0;
		virtual void powerSaverRunning(bool running) = 0;
		virtual void audioDeinit() = 0;
		virtual void audioInit() = 0;
		virtual void audioChangePlaylist() = 0;
		virtual void audioPlayRandomMusic() = 0;
	};

	struct StopResult
	{
		bool fadingFromImage = false;
	};

	struct StartResult
	{
		bool cancelScreenSaver = false;
		bool fadingFromImage = false;
		MediaKind media = MediaKind::None;
		std::string path;
	};

	struct Update
	{
		bool hasStart = false;
		StartResult start;
		bool clearFading = false;
	};

	struct RenderPlan
	{
		RenderKind kind = RenderKind::None;
		bool drawVideo = false;
		uint8_t videoOpacity = 0;
		bool drawFadingImage = false;
		bool drawImage = false;
		uint32_t imageRectColor = 0;
		uint8_t imageOpacity = 0;
		uint32_t staticColor = 0;
	};

	inline bool startsWith(const std::string& text, const std::string& start)
	{
		return text.size() >= start.size() && text.compare(0, start.size(), start) == 0;
	}

	inline std::string replaceAll(const std::string& text, const std::string& what, const std::string& with)
	{
		if (what.empty())
			return text;
		std::string out;
		size_t start = 0;
		while (true)
		{
			const size_t found = text.find(what, start);
			if (found == std::string::npos)
				break;
			out.append(text, start, found - start);
			out.append(with);
			start = found + what.size();
		}
		out.append(text, start, std::string::npos);
		return out;
	}

	inline std::string extension(const std::string& path)
	{
		const size_t dot = path.rfind('.');
		return dot == std::string::npos ? std::string() : path.substr(dot);
	}

	inline std::pair<int, int> fitPixels(int width, int height, int limitWidth, int limitHeight)
	{
		if (width == 0 || height == 0)
			return { width, height };
		const double scale = std::max(static_cast<double>(limitWidth) / width, static_cast<double>(limitHeight) / height);
		height = static_cast<int>(static_cast<double>(height) * scale);
		width = static_cast<int>(static_cast<double>(width) * scale);
		if (width > limitWidth)
		{
			height = static_cast<int>(static_cast<double>(height) * limitWidth / width);
			width = limitWidth;
		}
		if (height > limitHeight)
		{
			width = static_cast<int>(static_cast<double>(width) * limitHeight / height);
			height = limitHeight;
		}
		return { width, height };
	}

	struct LabelPlan
	{
		bool present = false;
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
		int fontSize = 0;
		uint32_t color = 0;
		uint32_t glowColor = 0;
		uint32_t glowSize = 0;
		bool useFontObject = false;
		uint8_t horizontal = 0;
	};

	struct GamePlan
	{
		int viewportX = 0;
		int viewportY = 0;
		int viewportWidth = 0;
		int viewportHeight = 0;
		LabelPlan date;
		LabelPlan time;
		LabelPlan gameLabel;
		LabelPlan systemLabel;
		bool hasDecoration = false;
		float decorationX = 0.0f;
		float decorationY = 0.0f;
		float decorationMaxWidth = 0.0f;
		float decorationMaxHeight = 0.0f;
		bool hasMarquee = false;
		float marqueeX = 0.0f;
		float marqueeY = 0.0f;
		float marqueeMaxWidth = 0.0f;
		float marqueeMaxHeight = 0.0f;
		std::string decorationPath;
		std::string marqueePath;
		std::string gameText;
		std::string systemText;
		std::string fontPath;
	};

	struct MediaPlan
	{
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
		bool stretch = false;
	};

	struct GameRenderPlan
	{
		int viewportX = 0;
		int viewportY = 0;
		int viewportWidth = 0;
		int viewportHeight = 0;
		bool showMarquee = false;
		uint8_t marqueeOpacity = 0;
		bool showGameLabel = false;
		uint8_t gameLabelOpacity = 0;
		bool showSystemLabel = false;
		uint8_t systemLabelOpacity = 0;
		bool showDecoration = false;
		uint8_t decorationOpacity = 0;
		bool showDate = false;
		uint8_t dateOpacity = 0;
		bool showTime = false;
		uint8_t timeOpacity = 0;
		bool debugRect = false;
		uint32_t debugColor = 0;
	};

	struct ScreenSaver
	{
		World& world;
		State state = State::Inactive;
		float opacity = 0.0f;
		int timer = 0;
		int videoChangeTime = 30000;
		bool currentGameSet = false;
		uint64_t currentGame = 0;
		std::string gameName;
		std::string systemName;
		bool loadingNext = false;
		bool hasVideo = false;
		bool hasImage = false;
		bool hasFadingImage = false;
		std::vector<uint64_t> gamesWithImages;
		std::vector<uint64_t> gamesWithVideos;
		bool gamesWithVideosLoaded = false;
		bool gamesWithImagesLoaded = false;

		explicit ScreenSaver(World& w) : world(w) {}

		void resetCounts()
		{
			gamesWithVideosLoaded = false;
			gamesWithImagesLoaded = false;
			gamesWithImages.clear();
			gamesWithVideos.clear();
		}

		size_t countGameListNodes(bool video)
		{
			if (video && gamesWithVideosLoaded)
				return gamesWithVideos.size();
			if (!video && gamesWithImagesLoaded)
				return gamesWithImages.size();

			size_t nodeCount = 0;
			if (video)
			{
				gamesWithVideosLoaded = true;
				gamesWithVideos.clear();
			}
			else
			{
				gamesWithImagesLoaded = true;
				gamesWithImages.clear();
			}

			std::unordered_set<uint64_t> seen;
			for (const SystemInfo& system : world.systems())
			{
				if (!system.isGameSystem || system.isCollection || system.hasImageViewerPlatform || system.hasIgnorePlatform)
					continue;
				for (uint64_t game : world.filesRecursive(system.id))
				{
					if (!seen.insert(game).second)
						continue;
					if (video && !world.gameVideoPath(game).empty())
					{
						gamesWithVideos.push_back(game);
						nodeCount++;
					}
					else if (!video && !world.gameImagePath(game).empty())
					{
						gamesWithImages.push_back(game);
						nodeCount++;
					}
				}
			}
			return nodeCount;
		}

		std::string selectGameMedia(uint64_t game, bool video)
		{
			const std::string path = video ? world.gameVideoPath(game) : world.gameImagePath(game);
			if (!world.exists(path))
				return "";
			systemName = world.gameSourceSystemFullName(game);
			gameName = world.gameSourceSystemName(game);
			currentGameSet = true;
			currentGame = game;
			return path;
		}

		std::string pickRandomGameMedia(bool video)
		{
			currentGameSet = false;
			currentGame = 0;
			const int count = static_cast<int>(countGameListNodes(video));
			if (count <= 0)
				return "";
			std::vector<uint64_t>* games = video ? &gamesWithVideos : &gamesWithImages;
			int index = world.random(count) % count;
			while (!games->empty())
			{
				if (index < 0 || static_cast<size_t>(index) >= games->size())
					break;
				const std::string path = selectGameMedia(games->at(index), video);
				games->erase(games->begin() + index);
				if (!path.empty())
				{
					if (games->empty())
					{
						(video ? gamesWithVideosLoaded : gamesWithImagesLoaded) = false;
						world.log(Level::Debug, video
						    ? "VideoScreenSaver::pickRandomGameMedia - All videos used, resetting list."
						    : "ImageScreenSaver::pickRandomGameMedia - All images used, resetting list.");
					}
					return path;
				}
				if (games->empty())
					break;
				index = static_cast<int>((static_cast<size_t>(index) + games->size() - 1) % games->size());
			}
			return "";
		}

		std::string pickRandomCustomImage(bool video)
		{
			std::string path;
			std::string imageDir = world.settingString(video ? "SlideshowScreenSaverVideoDir" : "SlideshowScreenSaverImageDir");
			if (imageDir.empty())
				imageDir = world.screenshotPath();

			if (world.isDirectory(imageDir))
			{
				const std::string imageFilter = world.settingString(video ? "SlideshowScreenSaverVideoFilter" : "SlideshowScreenSaverImageFilter");
				std::vector<std::string> matchingFiles;
				const std::vector<std::string> dirContent = world.dirContent(imageDir, world.settingBool(video ? "SlideshowScreenSaverVideoRecurse" : "SlideshowScreenSaverRecurse"));
				for (const std::string& file : dirContent)
				{
					if (world.isRegularFile(file))
					{
						if (imageFilter.empty() || imageFilter.find(extension(file)) != std::string::npos)
							matchingFiles.push_back(file);
					}
				}
				const int fileCount = static_cast<int>(matchingFiles.size());
				if (fileCount > 0)
				{
					const int randomIndex = world.random(fileCount);
					if (randomIndex >= 0 && randomIndex < fileCount)
						path = matchingFiles[randomIndex];
				}
				else
				{
					world.log(Level::Error, "Slideshow Screensaver - No image files found\n");
				}
			}
			else
			{
				world.log(Level::Error, "Slideshow Screensaver - Image directory does not exist: " + imageDir + "\n");
			}
			return path;
		}

		StopResult stop()
		{
			const bool isExitingScreenSaver = !loadingNext;
			StopResult result;
			hasFadingImage = false;
			if (loadingNext)
			{
				if (hasImage)
				{
					hasFadingImage = true;
					result.fadingFromImage = true;
				}
			}
			loadingNext = false;
			hasVideo = false;
			hasImage = false;

			if (isExitingScreenSaver && state != State::Inactive)
			{
				world.fireEvent("screensaver-stop", {});
				const Viewing viewing = world.viewing();
				if (viewing == Viewing::GameList)
				{
					const uint64_t cursor = world.gameListCursor();
					if (cursor != 0)
						world.fireEvent("game-selected", { world.gameSourceSystemName(cursor), world.gamePath(cursor), world.gameName(cursor) });
				}
				else if (viewing == Viewing::SystemSelect)
				{
					world.fireEvent("system-selected", { world.selectedSystemName() });
				}
			}

			state = State::Inactive;
			world.powerSaverRunning(false);

			if (isExitingScreenSaver && world.settingBool("StopMusicOnScreenSaver"))
			{
				world.audioInit();
				if (world.settingBool("audio.bgmusic"))
				{
					const Viewing viewing = world.viewing();
					if (viewing == Viewing::GameList || viewing == Viewing::SystemSelect)
						world.audioChangePlaylist();
					else
						world.audioPlayRandomMusic();
				}
			}
			return result;
		}

		StartResult start()
		{
			std::string screensaverBehavior = world.settingString("ScreenSaverBehavior");
			const bool loadingNextBefore = loadingNext;

			if (state == State::Inactive)
				world.fireEvent("screensaver-start", { screensaverBehavior });

			const StopResult stopped = stop();

			StartResult result;
			result.fadingFromImage = stopped.fadingFromImage;

			if (screensaverBehavior == "suspend")
			{
				if (world.suspendSupported())
				{
					world.suspend();
					loadingNext = false;
					result.cancelScreenSaver = true;
					return result;
				}
				else
				{
					screensaverBehavior = "black";
				}
			}

			if (!loadingNextBefore && world.settingBool("StopMusicOnScreenSaver"))
				world.audioDeinit();

			if (screensaverBehavior == "random video")
			{
				videoChangeTime = world.settingInt("ScreenSaverSwapVideoTimeout");
				state = world.powerMode() == 200 ? State::Active : State::FadeOutWindow;
				if (state == State::FadeOutWindow)
				{
					state = State::FadeInVideo;
					opacity = 1.0f;
				}
				else
				{
					opacity = 0.0f;
				}

				std::string path;
				if (world.settingBool("SlideshowScreenSaverCustomVideoSource"))
				{
					path = pickRandomCustomImage(true);
					currentGameSet = false;
					currentGame = 0;
				}
				else
				{
					path = pickRandomGameMedia(true);
					int retry = 10;
					while (retry > 0 && !world.exists(path))
					{
						retry--;
						path = pickRandomGameMedia(true);
					}
				}

				if (!path.empty() && world.exists(path))
				{
					world.log(Level::Debug, "VideoScreenSaver::startScreenSaver " + path + " (remaining: " + std::to_string(countGameListNodes(true)) + ")");
					hasVideo = true;
					if (currentGameSet)
						world.fireEvent("game-selected", { world.gameSystemName(currentGame), world.gamePath(currentGame), world.gameName(currentGame) });
					world.powerSaverRunning(true);
					timer = 0;
					result.media = MediaKind::Video;
					result.path = path;
					return result;
				}
			}
			else if (screensaverBehavior == "slideshow")
			{
				videoChangeTime = world.settingInt("ScreenSaverSwapImageTimeout");
				state = world.powerMode() == 200 ? State::Active : State::FadeOutWindow;
				if (state == State::FadeOutWindow)
				{
					state = State::FadeInVideo;
					opacity = 1.0f;
				}
				else
				{
					opacity = 0.0f;
				}

				std::string path;
				if (world.settingBool("SlideshowScreenSaverCustomImageSource"))
				{
					path = pickRandomCustomImage(false);
					currentGameSet = false;
					currentGame = 0;
				}
				else
				{
					path = pickRandomGameMedia(false);
				}

				if (!path.empty() && world.exists(path))
				{
					world.log(Level::Debug, "ImageScreenSaver::startScreenSaver " + path + " (remaining: " + std::to_string(countGameListNodes(false)) + ")");
					hasImage = true;
					if (currentGameSet)
						world.fireEvent("game-selected", { world.gameSystemName(currentGame), world.gamePath(currentGame), world.gameName(currentGame) });
					world.powerSaverRunning(true);
					timer = 0;
					result.media = MediaKind::Image;
					result.path = path;
					return result;
				}
			}

			state = State::Active;
			currentGameSet = false;
			currentGame = 0;
			return result;
		}

		StartResult nextVideo()
		{
			loadingNext = true;
			return start();
		}

		Update update(int deltaTime)
		{
			Update result;
			if (state == State::FadeOutWindow)
			{
				opacity += static_cast<float>(deltaTime) / FADE_TIME;
				if (opacity >= 1.0f)
				{
					opacity = 1.0f;
					state = State::FadeInVideo;
				}
			}
			else if (state == State::FadeInVideo)
			{
				opacity -= static_cast<float>(deltaTime) / FADE_TIME;
				if (opacity <= 0.0f)
				{
					opacity = 0.0f;
					state = State::Active;
					hasFadingImage = false;
					result.clearFading = true;
				}
			}
			else if (state == State::Active)
			{
				timer = static_cast<int>(static_cast<uint32_t>(timer) + static_cast<uint32_t>(deltaTime));
				if (timer >= videoChangeTime)
				{
					result.hasStart = true;
					result.start = nextVideo();
				}
			}
			return result;
		}

		RenderPlan renderPlan(bool imageHasImage)
		{
			RenderPlan plan;
			if (hasVideo)
			{
				plan.kind = RenderKind::Video;
				if (static_cast<int>(state) >= static_cast<int>(State::FadeInVideo))
				{
					const uint32_t faded = 255u - static_cast<uint8_t>(opacity * 255.0f);
					plan.drawVideo = true;
					plan.videoOpacity = static_cast<uint8_t>(faded);
				}
			}
			else if (hasImage)
			{
				plan.kind = RenderKind::Image;
				if (hasFadingImage)
					plan.drawFadingImage = true;
				if (static_cast<int>(state) >= static_cast<int>(State::FadeInVideo) && imageHasImage)
				{
					const uint32_t faded = 255u - static_cast<uint8_t>(opacity * 255.0f);
					plan.drawImage = true;
					plan.imageOpacity = static_cast<uint8_t>(faded);
					plan.imageRectColor = faded;
				}
			}
			else if (state != State::Inactive)
			{
				plan.kind = RenderKind::Static;
				plan.staticColor = world.settingString("ScreenSaverBehavior") == "dim" ? 0x000000A0u : 0x000000FFu;
			}
			return plan;
		}

		bool allowSleep() const
		{
			return !hasVideo && !hasImage;
		}

		int nextUpdateTimeout()
		{
			if (state != State::Active || hasVideo)
				return 0;
			if (!hasImage)
				return STATIC_SCREENSAVER_POLL_INTERVAL;
			int timeout = videoChangeTime - timer;
			if (timeout < 1)
				timeout = 1;
			if (!world.settingBool("ScreenSaverDateTime"))
				return std::min(timeout, STATIC_SCREENSAVER_POLL_INTERVAL);
			return std::min(timeout, DATE_TIME_UPDATE_INTERVAL);
		}

		LaunchDecision launchDecision()
		{
			if (!currentGameSet)
				return LaunchDecision::Nothing;
			if (world.settingBool("ScreenSaverControls") && !world.gameIsRemote(currentGame))
				return LaunchDecision::Launch;
			return LaunchDecision::GoToGameList;
		}
	};

	struct GameSaver
	{
		World& world;
		uint8_t opacity = 255;
		int viewportX = 0;
		int viewportY = 0;
		int viewportWidth = 0;
		int viewportHeight = 0;
		LabelPlan date;
		LabelPlan time;
		LabelPlan gameLabel;
		LabelPlan systemLabel;
		bool hasDecoration = false;
		float decorationX = 0.0f;
		float decorationY = 0.0f;
		float decorationMaxWidth = 0.0f;
		float decorationMaxHeight = 0.0f;
		std::string decorationPath;
		bool hasMarquee = false;
		float marqueeX = 0.0f;
		float marqueeY = 0.0f;
		float marqueeMaxWidth = 0.0f;
		float marqueeMaxHeight = 0.0f;
		std::string marqueePath;
		std::string gameText;
		std::string systemText;
		std::string fontPath;
		int dateTimeAccumulator = 0;
		int64_t dateTimeLastUpdate = 0;
		int videoTime = 0;
		float videoFade = 1.0f;

		GameSaver(World& w, int width, int height) : world(w)
		{
			viewportWidth = width;
			viewportHeight = height;
			if (world.settingBool("ScreenSaverDateTime"))
			{
				const std::string ph = world.menuFontPath();
				fontPath = ph;
				const float sz = viewportHeight / 16.0f;
				const float margin = sz / 2.0f;
				const int fontObjectSize = static_cast<int>(sz);
				const int fh = static_cast<int>(world.letterHeight(fontObjectSize, ph));
				const float dateHeight = static_cast<float>(static_cast<double>(sz) * 0.66);
				const int dateFontSize = static_cast<int>(static_cast<double>(sz) * 0.66);
				date.present = true;
				date.x = viewportX + margin;
				date.y = viewportY + margin;
				date.width = static_cast<float>(viewportWidth);
				date.height = dateHeight;
				date.fontSize = dateFontSize;
				date.color = 0xD0D0D0FFu;
				date.glowColor = 0x00000060u;
				date.glowSize = 2;
				date.useFontObject = false;
				date.horizontal = 0;

				time.present = true;
				time.x = viewportX + margin;
				time.y = viewportY + margin + dateHeight * 1.3f;
				time.width = static_cast<float>(viewportWidth);
				time.height = static_cast<float>(fh);
				time.fontSize = fontObjectSize;
				time.color = 0xFFFFFFFFu;
				time.glowColor = 0x00000040u;
				time.glowSize = 3;
				time.useFontObject = true;
				time.horizontal = 0;
			}
		}

		static int smallInteger(const Utils::Json::Value& value)
		{
			if (!value.isInteger())
				return 0;
			const int64_t number = value.integer();
			return number >= std::numeric_limits<int>::min() && number <= std::numeric_limits<int>::max() ? static_cast<int>(number) : 0;
		}

		void setGame(uint64_t game, int screenWidth, int screenHeight, float proportion, bool isVertical)
		{
			gameLabel = LabelPlan();
			systemLabel = LabelPlan();
			hasDecoration = false;
			decorationPath.clear();
			decorationX = decorationY = decorationMaxWidth = decorationMaxHeight = 0.0f;
			hasMarquee = false;
			marqueePath.clear();
			marqueeX = marqueeY = marqueeMaxWidth = marqueeMaxHeight = 0.0f;
			gameText.clear();
			systemText.clear();

			if (game == 0)
				return;

			viewportX = 0;
			viewportY = 0;
			viewportWidth = screenWidth;
			viewportHeight = screenHeight;

			const std::string decos = world.settingString("ScreenSaverDecorations");
			if (decos != "none")
			{
				const std::vector<DecorationSet> sets = world.decorationSets(game);
				int setId = world.random(static_cast<int>(sets.size()));
				if (decos == "systems")
				{
					const std::string bezel = world.systemConf("global.bezel");
					bool found = false;
					if (bezel != "default" && startsWith(bezel, "default"))
					{
						for (int i = 0; i < static_cast<int>(sets.size()); ++i)
						{
							if (sets[i].name == bezel && world.exists(sets[i].path + "/systems") && !sets[i].imageUrl.empty())
							{
								found = true;
								setId = i;
								break;
							}
						}
					}
					if (!found)
					{
						for (int i = 0; i < static_cast<int>(sets.size()); ++i)
						{
							if (sets[i].name == "default")
							{
								found = true;
								setId = i;
								break;
							}
						}
					}
					if (!found)
					{
						for (int i = 0; i < static_cast<int>(sets.size()); ++i)
						{
							if (sets[i].name == "default_unglazed")
							{
								setId = i;
								break;
							}
						}
					}
				}

				if (setId >= 0 && setId < static_cast<int>(sets.size()) && world.exists(sets[setId].imageUrl))
				{
					const std::string infoFile = replaceAll(sets[setId].imageUrl, ".png", ".info");
					if (world.exists(infoFile))
					{
						Utils::Json::Document doc;
						doc.parse(world.readText(infoFile));
						const Utils::Json::Value info = doc.root();
						const char* const fields[] = { "top", "left", "bottom", "right", "width", "height" };
						const bool isComplete = std::all_of(std::begin(fields), std::end(fields), [&info](const char* field)
						    { return info[field].isInteger(); });
						const int width = smallInteger(info["width"]);
						const int height = smallInteger(info["height"]);
						if (isComplete && width > 0 && height > 0)
						{
							const auto sz = fitPixels(width, height, screenWidth, screenHeight);
							const float px = static_cast<float>(sz.first) / static_cast<float>(width);
							const float py = static_cast<float>(sz.second) / static_cast<float>(height);
							const float dx = (screenWidth - sz.first) / 2.0f;
							const float dy = (screenHeight - sz.second) / 2.0f;
							const int top = smallInteger(info["top"]);
							const int left = smallInteger(info["left"]);
							const int bottom = smallInteger(info["bottom"]);
							const int right = smallInteger(info["right"]);
							viewportX = static_cast<int>(dx + left * px);
							viewportY = static_cast<int>(dy + top * py);
							viewportWidth = static_cast<int>((width - right - left) * px);
							viewportHeight = static_cast<int>((height - bottom - top) * py);
						}
					}

					if (!isVertical)
					{
						hasDecoration = true;
						decorationPath = sets[setId].imageUrl;
						decorationX = screenWidth / 2.0f;
						decorationY = screenHeight / 2.0f;
						decorationMaxWidth = screenWidth * proportion;
						decorationMaxHeight = static_cast<float>(screenHeight);
					}
				}
			}

			if (!world.settingBool("SlideshowScreenSaverGameName"))
				return;

			if (world.settingBool("ScreenSaverMarquee"))
			{
				const std::string path = world.gameMarqueePath(game);
				if (world.exists(path))
				{
					hasMarquee = true;
					marqueePath = path;
					marqueeX = viewportX + viewportWidth * 0.50f;
					marqueeY = viewportY + viewportHeight * 0.16f;
					marqueeMaxWidth = viewportWidth * 0.40f;
					marqueeMaxHeight = viewportHeight * 0.22f;
				}
			}

			const std::string ph = world.menuFontPath();
			const float sz = viewportHeight / 16.0f;
			const float fhFloat = world.letterHeight(static_cast<int>(sz), ph);
			const int h = static_cast<int>(viewportHeight / 4.0f);
			const int fh = static_cast<int>(fhFloat);

			gameLabel.present = true;
			gameLabel.x = static_cast<float>(viewportX);
			gameLabel.y = static_cast<float>(viewportY + viewportHeight - h - fh / 2);
			gameLabel.width = static_cast<float>(viewportWidth);
			gameLabel.height = static_cast<float>(h - fh / 2);
			gameLabel.fontSize = static_cast<int>(sz);
			gameLabel.color = 0xFFFFFFFFu;
			gameLabel.glowColor = 0x00000040u;
			gameLabel.glowSize = 3;
			gameLabel.useFontObject = true;
			gameLabel.horizontal = 1;

			systemLabel.present = true;
			systemLabel.x = static_cast<float>(viewportX);
			systemLabel.y = static_cast<float>(viewportY + viewportHeight - h + fh / 2);
			systemLabel.width = static_cast<float>(viewportWidth);
			systemLabel.height = static_cast<float>(h + fh / 2);
			systemLabel.fontSize = static_cast<int>(static_cast<double>(sz) * 0.66);
			systemLabel.color = 0xD0D0D0FFu;
			systemLabel.glowColor = 0x00000060u;
			systemLabel.glowSize = 2;
			systemLabel.useFontObject = false;
			systemLabel.horizontal = 1;

			gameText = world.gameName(game);
			systemText = world.gameSystemFullName(game);
			fontPath = ph;
		}

		GamePlan plan() const
		{
			GamePlan p;
			p.viewportX = viewportX;
			p.viewportY = viewportY;
			p.viewportWidth = viewportWidth;
			p.viewportHeight = viewportHeight;
			p.date = date;
			p.time = time;
			p.gameLabel = gameLabel;
			p.systemLabel = systemLabel;
			p.hasDecoration = hasDecoration;
			p.decorationX = decorationX;
			p.decorationY = decorationY;
			p.decorationMaxWidth = decorationMaxWidth;
			p.decorationMaxHeight = decorationMaxHeight;
			p.hasMarquee = hasMarquee;
			p.marqueeX = marqueeX;
			p.marqueeY = marqueeY;
			p.marqueeMaxWidth = marqueeMaxWidth;
			p.marqueeMaxHeight = marqueeMaxHeight;
			p.decorationPath = decorationPath;
			p.marqueePath = marqueePath;
			p.gameText = gameText;
			p.systemText = systemText;
			p.fontPath = fontPath;
			return p;
		}

		bool update(int deltaTime, std::string& dateText, std::string& timeText)
		{
			if (!world.settingBool("ScreenSaverDateTime"))
				return false;

			dateTimeAccumulator += deltaTime;
			if (dateTimeAccumulator < DATE_TIME_UPDATE_INTERVAL)
				return false;

			dateTimeAccumulator -= DATE_TIME_UPDATE_INTERVAL;
			const int64_t now = world.now();
			if (now == dateTimeLastUpdate)
				return false;

			dateTimeLastUpdate = now;
			const std::string dateFormat = world.settingString("ScreenSaverDateFormat");
			const std::string timeFormat = world.settingString("ScreenSaverTimeFormat");
			std::string modifiedDateFormat;
			if (world.language() == "ko_KR")
			{
				if (dateFormat == "%A, %B %d")
					modifiedDateFormat = "%A, %B %d일";
				else if (dateFormat == "%b %d, %Y")
					modifiedDateFormat = "%b %d일, %Y년";
			}
			dateText = world.formatTime(now, modifiedDateFormat.empty() ? dateFormat : modifiedDateFormat);
			timeText = world.formatTime(now, timeFormat);
			return true;
		}

		MediaPlan mediaPlan(bool stretch) const
		{
			MediaPlan plan;
			plan.x = viewportX + viewportWidth / 2.0f;
			plan.y = viewportY + viewportHeight / 2.0f;
			plan.width = static_cast<float>(viewportWidth);
			plan.height = static_cast<float>(viewportHeight);
			plan.stretch = stretch;
			return plan;
		}

		MediaPlan imageSet()
		{
			return mediaPlan(world.settingBool("SlideshowScreenSaverStretch"));
		}

		MediaPlan videoSet()
		{
			videoFade = 1.0f;
			videoTime = 0;
			return mediaPlan(world.settingBool("StretchVideoOnScreenSaver"));
		}

		bool videoUpdate(int deltaTime, bool hasVideo, std::string& dateText, std::string& timeText)
		{
			const bool changed = update(deltaTime, dateText, timeText);
			if (hasVideo)
			{
				if (world.settingString("ScreenSaverGameInfo") == "start & end")
				{
					const int duration = SUBTITLE_DURATION;
					const int end = world.settingInt("ScreenSaverSwapVideoTimeout") - duration;
					if (videoTime >= duration - SUBTITLE_FADE && videoTime < duration)
					{
						videoFade -= static_cast<float>(deltaTime) / SUBTITLE_FADE;
						if (videoFade < 0.0f)
							videoFade = 0.0f;
					}
					else if (videoTime >= end - SUBTITLE_FADE && videoTime < end)
					{
						videoFade += static_cast<float>(deltaTime) / SUBTITLE_FADE;
						if (videoFade > 1.0f)
							videoFade = 1.0f;
					}
					else if (videoTime > duration && videoTime < end - SUBTITLE_FADE)
					{
						videoFade = 0.0f;
					}
				}
				videoTime = static_cast<int>(static_cast<uint32_t>(videoTime) + static_cast<uint32_t>(deltaTime));
			}
			return changed;
		}

		GameRenderPlan render()
		{
			GameRenderPlan plan;
			plan.viewportX = viewportX;
			plan.viewportY = viewportY;
			plan.viewportWidth = viewportWidth;
			plan.viewportHeight = viewportHeight;

			if (hasMarquee)
			{
				plan.showMarquee = true;
				plan.marqueeOpacity = opacity;
			}
			else if (gameLabel.present)
			{
				plan.showGameLabel = true;
				plan.gameLabelOpacity = opacity;
			}

			const std::string decos = world.settingString("ScreenSaverDecorations");
			if (systemLabel.present && !(hasDecoration && decos == "systems"))
			{
				plan.showSystemLabel = true;
				plan.systemLabelOpacity = opacity;
			}

			if (hasDecoration)
			{
				plan.showDecoration = true;
				plan.decorationOpacity = opacity;
			}
			if (date.present)
			{
				plan.showDate = true;
				plan.dateOpacity = 255;
			}
			if (time.present)
			{
				plan.showTime = true;
				plan.timeOpacity = 255;
			}
			return plan;
		}

		GameRenderPlan videoRender()
		{
			GameRenderPlan plan;
			plan.viewportX = viewportX;
			plan.viewportY = viewportY;
			plan.viewportWidth = viewportWidth;
			plan.viewportHeight = viewportHeight;

			if (world.settingString("ScreenSaverGameInfo") != "never")
			{
				if (hasMarquee)
				{
					if (videoFade != 0.0f)
					{
						plan.showMarquee = true;
						plan.marqueeOpacity = static_cast<uint8_t>(opacity * videoFade);
					}
				}
				else if (gameLabel.present)
				{
					if (videoFade != 0.0f)
					{
						plan.showGameLabel = true;
						plan.gameLabelOpacity = static_cast<uint8_t>(opacity * videoFade);
					}
				}

				const std::string decos = world.settingString("ScreenSaverDecorations");
				if (systemLabel.present && !(hasDecoration && decos == "systems") && videoFade != 0.0f)
				{
					plan.showSystemLabel = true;
					plan.systemLabelOpacity = static_cast<uint8_t>(opacity * videoFade);
				}
			}

			if (hasDecoration)
			{
				plan.showDecoration = true;
				plan.decorationOpacity = opacity;
			}
			if (date.present)
			{
				plan.showDate = true;
				plan.dateOpacity = 255;
			}
			if (time.present)
			{
				plan.showTime = true;
				plan.timeOpacity = 255;
			}
			if (world.settingBool("DebugImage"))
			{
				plan.debugRect = true;
				plan.debugColor = 0xFFFF0090u;
			}
			return plan;
		}
	};
}   // namespace OldScreensaver
