// Compares the rules of the lot B components of es-core in Rust with the C++ code they replaced.
// The reference functions are copied from the C++ before commit dd7444e00 (Carousel*, GridTile*,
// ImageGridComponent*, ImageComponent*, TextComponent*, TextListComponentTheme, VideoComponent*,
// VideoVlc*, ControllerActivity*, BatteryIndicatorComponent, FrameBehind, SwitchComponent,
// ButtonComponent, SliderComponent, AsyncNotificationComponent, VolumeInfoComponent, HelpComponent
// and NinePatchComponentTheme). Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust.h"
#include "es_rust_activity.h"
#include "es_rust_core_components_b.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261231);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	float real(int limit)
	{
		return static_cast<float>(below(limit * 14)) / 7.0f - static_cast<float>(limit);
	}

	bool yes()
	{
		return below(2) == 0;
	}

	unsigned int color()
	{
		return static_cast<unsigned int>(generator());
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 30)
			printf("FAILED %s\n", what.c_str());
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) && std::isnan(b))
			return true;
		return a == b && std::signbit(a) == std::signbit(b);
	}

	bool samePair(const float a[2], const float b[2])
	{
		return sameFloat(a[0], b[0]) && sameFloat(a[1], b[1]);
	}

	bool sameQuad(const float a[4], const float b[4])
	{
		for (int i = 0; i < 4; ++i)
			if (!sameFloat(a[i], b[i]))
				return false;
		return true;
	}

	const std::vector<std::string>& textPool()
	{
		static const std::vector<std::string> pool = {
			"",
			"A",
			"vertical",
			"vertical_wheel",
			"horizontal_wheel",
			"horizontal",
			"horizontalCenter",
			"verticalCenter",
			"left",
			"right",
			"top",
			"bottom",
			"center",
			"text",
			"image",
			"marquee",
			"marqueeortext",
			"fanart",
			"titleshot",
			"boxart",
			"cartridge",
			"boxback",
			"mix",
			"maxSize",
			"minSize",
			"size",
			"other",
			"true",
			"false",
			"partial",
			"auto",
			"AUTO",
			"gamecarousel",
			"horizontal ",
			" vertical",
			"Horizontal",
			"TRUE",
			"false ",
			":/folder.svg",
			":/cartridge.svg",
			":/mp3.jpg",
			"/games/a.png",
			"/games/missing.png",
			"/theme/logo.png",
			"{game:path}",
			"{",
			"{}",
			" {",
			"{x",
			".gif",
			".apng",
			".m3u",
			".png",
			".GIF",
			".gif ",
			".m3u8",
			"one\ntwo",
			"\n",
			"line\n",
			std::string("a\0b", 3),
			std::string("vertical\0x", 10),
			std::string(1, '\0'),
			std::string("\n\0x", 3),
			std::string("\xEF\x80\x86 Favorite"),
			std::string("\xEF\x80\x86 ", 4),
			std::string("\xEF\x80\x86", 3),
			std::string("\xEF\x80", 2),
			std::string("\xFF\xFE\x00\x80", 4),
			std::string("\xC3\xA9"),
			"日本語",
			"0",
			"-1",
			"999999",
			"  ",
		};
		return pool;
	}

	std::string randomBytes(int limit)
	{
		std::string text(static_cast<size_t>(below(limit + 1)), '\0');
		for (char& letter : text)
			letter = static_cast<char>(below(256));
		return text;
	}

	std::string randomText()
	{
		if (below(4) != 0)
		{
			const auto& pool = textPool();
			return pool[below(static_cast<int>(pool.size()))];
		}
		return randomBytes(20);
	}

	std::string textOf(EsText text)
	{
		return Utils::RustText::text(text);
	}

	void appendString(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	// ---------------------------------------------------------------------------
	// Old C++ reference rules, copied from the files before dd7444e00.

	namespace Old
	{
		// Math::round of es-core: (float)(int)(_num + 0.5), where 0.5 is a double.
		float round(float value)
		{
			return static_cast<float>(static_cast<int>(static_cast<double>(value) + 0.5));
		}

		int carouselShown(float maxLogoCount)
		{
			return static_cast<int>(round(maxLogoCount));
		}

		float minF(float a, float b)
		{
			return a < b ? a : b;
		}

		float maxF(float a, float b)
		{
			return a > b ? a : b;
		}

		uint8_t carouselKind(const std::string& type)
		{
			if (!type.compare("vertical"))
				return 1;
			if (!type.compare("vertical_wheel"))
				return 2;
			if (!type.compare("horizontal_wheel"))
				return 3;
			return 0;
		}

		uint8_t carouselAlignment(const std::string& value)
		{
			if (!value.compare("left"))
				return 0;
			if (!value.compare("right"))
				return 2;
			if (!value.compare("top"))
				return 3;
			if (!value.compare("bottom"))
				return 4;
			return 1;
		}

		uint8_t carouselImageSource(const std::string& value)
		{
			if (value == "text")
				return 0;
			if (value == "image")
				return 2;
			if (value == "marquee")
				return 3;
			if (value == "fanart")
				return 4;
			if (value == "titleshot")
				return 5;
			if (value == "boxart")
				return 6;
			if (value == "cartridge")
				return 7;
			if (value == "boxback")
				return 8;
			if (value == "mix")
				return 9;
			return 1;
		}

		bool carouselGradientHorizontal(const std::string& gradientType)
		{
			return gradientType.compare("horizontal") != 0;
		}

		void carouselThemeSize(bool isGameCarousel, const float size[2], const float screen[2], float out[2])
		{
			const float* chosen = isGameCarousel ? size : screen;
			out[0] = chosen[0];
			out[1] = chosen[1];
		}

		uint8_t carouselSide(bool vertical, uint8_t alignment)
		{
			if (alignment == (vertical ? 0 : 3))
				return 0;
			if (alignment == (vertical ? 2 : 4))
				return 2;
			return 1;
		}

		std::string carouselMediaName(uint8_t source)
		{
			std::string mediaName = "marquee";
			switch (source)
			{
			case 2:
				mediaName = "image";
				break;
			case 1:
				mediaName = "thumbnail";
				break;
			case 5:
				mediaName = "titleshot";
				break;
			case 6:
				mediaName = "boxart";
				break;
			case 8:
				mediaName = "boxback";
				break;
			case 3:
				mediaName = "marquee";
				break;
			case 4:
				mediaName = "fanart";
				break;
			case 7:
				mediaName = "cartridge";
				break;
			case 9:
				mediaName = "mix";
				break;
			default:
				break;
			}
			return mediaName;
		}

		bool carouselLogoAsImage(uint8_t source, bool hasPath, bool pathExists)
		{
			return source != 0 && hasPath && pathExists;
		}

		bool carouselLogoRotatesByTarget(uint8_t source, const float size[2], const float logo[2])
		{
			return source == 2 && size[0] != logo[0] && size[1] != logo[1];
		}

		void carouselLogoOrigin(bool vertical, uint8_t alignment, float out[2])
		{
			if (vertical)
			{
				if (alignment == 0)
				{
					out[0] = 0.0f;
					out[1] = 0.5f;
				}
				else if (alignment == 2)
				{
					out[0] = 1.0f;
					out[1] = 0.5f;
				}
				else
				{
					out[0] = 0.5f;
					out[1] = 0.5f;
				}
			}
			else
			{
				if (alignment == 3)
				{
					out[0] = 0.5f;
					out[1] = 0.0f;
				}
				else if (alignment == 4)
				{
					out[0] = 0.5f;
					out[1] = 1.0f;
				}
				else
				{
					out[0] = 0.5f;
					out[1] = 0.5f;
				}
			}
		}

		void carouselLogoPosition(const float logo[2], const float origin[2], float out[2])
		{
			out[0] = logo[0] * origin[0];
			out[1] = logo[1] * origin[1];
		}

		bool carouselLogoUpdated(int32_t index, int32_t count, int32_t start, int32_t visible, int32_t cursor)
		{
			const int offset = index < start ? index + count - start : index - start;
			return offset < visible || index == cursor;
		}

		bool carouselSlides(bool moveCarousel, bool instantPowerSaver)
		{
			return moveCarousel && !instantPowerSaver;
		}

		int32_t carouselTransitionDuration(bool slides, bool instantTransition, float speed)
		{
			return static_cast<int32_t>(slides || !instantTransition ? speed : 1.0f);
		}

		uint8_t tileFitFromTheme(const std::string& sizeMode)
		{
			if (sizeMode == "maxSize")
				return 0;
			if (sizeMode == "minSize")
				return 1;
			return sizeMode == "size" ? 2 : 3;
		}

		void tileDefaultSize(const float screen[2], float out[2])
		{
			out[0] = screen[0] * 0.22f;
			out[1] = screen[1] * 0.22f;
		}

		bool tileIsDefaultPicture(bool isDefault, const std::string& path)
		{
			return isDefault || path == ":/folder.svg" || path == ":/cartridge.svg";
		}

		bool tilePaddingScales(const float padding[4])
		{
			return std::abs(padding[0]) < 1 && std::abs(padding[1]) < 1 && std::abs(padding[3]) < 1 && std::abs(padding[1]) < 1;
		}

		bool tileLabelVisible(bool visible, bool hasSize, float sizeHeight)
		{
			return visible && !(hasSize && sizeHeight == 0.0f);
		}

		bool tileLabelMerged(bool hasPos, bool hasSize, float defaultWidth)
		{
			return hasPos || (hasSize && defaultWidth == 0.0f);
		}

		void tileLargestSize(const float size[2], const float selected[2], float out[2])
		{
			if (selected[0] > size[0])
			{
				out[0] = selected[0];
				out[1] = selected[1];
			}
			else
			{
				out[0] = size[0];
				out[1] = size[1];
			}
		}

		bool tileLabelShown(bool hasText, bool visible, bool isDefaultPicture)
		{
			return hasText && (visible || isDefaultPicture);
		}

		bool tileVideoHidesPicture(bool isDefaultPicture, bool isCover, bool isSelected, bool hasVideo, bool playing, bool fading)
		{
			const bool isMinSize = !isDefaultPicture && isCover;
			const bool isVideoOver = isSelected && hasVideo && playing && !fading;
			return isMinSize && isVideoOver;
		}

		bool tileSlides(bool allowAnimation, bool showing, bool allowAnimations, bool selected, bool hasPosition)
		{
			return allowAnimation && showing && allowAnimations && (!selected || hasPosition);
		}

		uint8_t gridImageSource(const std::string& value)
		{
			if (value == "image")
				return 1;
			if (value == "marquee")
				return 2;
			if (value == "marqueeortext")
				return 3;
			if (value == "fanart")
				return 4;
			if (value == "titleshot")
				return 5;
			if (value == "boxart")
				return 6;
			if (value == "cartridge")
				return 7;
			if (value == "boxback")
				return 8;
			if (value == "mix")
				return 9;
			return 0;
		}

		void gridScrollDirection(const std::string& direction, uint8_t& center, bool& isVertical)
		{
			if (direction == "horizontal")
			{
				center = 1;
				isVertical = false;
			}
			else if (direction == "horizontalCenter")
			{
				center = 0;
				isVertical = false;
			}
			else if (direction == "verticalCenter")
			{
				center = 0;
				isVertical = true;
			}
			else
			{
				center = 2;
				isVertical = true;
			}
		}

		uint8_t gridCenterSelection(const std::string& value)
		{
			if (value == "true")
				return 0;
			if (value == "partial")
				return 1;
			return 2;
		}

		bool gridScrollLoop(uint8_t center, bool hasLoop, bool isLoop)
		{
			return center != 2 && hasLoop && isLoop;
		}

		float gridScaledDimension(float value, float screen)
		{
			return std::abs(value) < 1 ? value * screen : value;
		}

		void gridAutoLayout(const float layout[2], float screenProportion, bool hasCell, float cell, float out[2])
		{
			float cellProportion = 1;
			if (hasCell)
			{
				cellProportion = cell;
				if (cellProportion == 0)
					cellProportion = 1;
			}
			out[0] = layout[0];
			out[1] = layout[1];
			if (out[1] == 0)
				out[1] = round(out[0] / screenProportion * cellProportion);
			else if (out[0] == 0)
				out[0] = round(out[1] * screenProportion / cellProportion);
		}

		bool gridMarginScales(const float margin[2])
		{
			return std::abs(margin[0]) < 1 && std::abs(margin[1]) < 1;
		}

		bool gridPaddingScales(const float padding[4])
		{
			return std::abs(padding[0]) < 1 && std::abs(padding[1]) < 1 && std::abs(padding[2]) < 1 && std::abs(padding[3]) < 1;
		}

		int32_t gridCursorAfterOrder(const std::vector<int>& order, int32_t cursor)
		{
			const int count = static_cast<int>(order.size());
			std::vector<int> newPosition(static_cast<size_t>(count));
			for (int k = 0; k < count; ++k)
				newPosition[order[static_cast<size_t>(k)]] = k;
			if (cursor >= 0 && cursor < count)
				cursor = newPosition[static_cast<size_t>(cursor)];
			return cursor;
		}

		bool startsWithGlyph(const std::string& text)
		{
			static const char GLYPH[] = "\xEF\x80\x86 ";
			return text.size() >= 4 && std::memcmp(text.data(), GLYPH, 4) == 0;
		}

		std::string gridTileLabel(const std::string& label, bool favorite, bool hasFavoriteMedia)
		{
			if (!favorite || hasFavoriteMedia)
			{
				if (startsWithGlyph(label))
					return label.substr(4);
				return label;
			}
			return label;
		}

		uint8_t videoSnapshotSource(const std::string& value)
		{
			if (value == "image")
				return 1;
			if (value == "marquee")
				return 2;
			if (value == "fanart")
				return 4;
			if (value == "titleshot")
				return 5;
			if (value == "boxart")
				return 6;
			if (value == "cartridge")
				return 7;
			if (value == "boxback")
				return 8;
			if (value == "mix")
				return 9;
			return 0;
		}

		int32_t videoLoops(bool hasLoops, float loops)
		{
			return hasLoops ? static_cast<int32_t>(loops) : -1;
		}

		float clampUnit(float value)
		{
			const float limited = value < 1.0f ? value : 1.0f;
			return limited > 0.0f ? limited : 0.0f;
		}

		bool videoShowSnapshots(bool showNoVideo, bool showDelay, uint32_t startDelay)
		{
			return showNoVideo || (showDelay && startDelay != 0);
		}

		bool videoSnapshotVisible(bool showNoVideo, bool pathEmpty, bool isDelayed, float fade, bool showDelay)
		{
			return (showNoVideo && pathEmpty) || ((isDelayed || fade < 1.0f) && showDelay);
		}

		bool vlcAudioMuted(bool playAudio, bool screensaverMode, bool videoAudio, bool screensaverVideoMute)
		{
			return !playAudio || (!screensaverMode && !videoAudio) || (screensaverVideoMute && screensaverMode);
		}

		bool vlcAudioFallback(uint32_t width, uint32_t height, bool isAudio, bool playAudio, bool screensaverMode, bool videoAudio)
		{
			return width == 0 && height == 0 && isAudio && playAudio && !screensaverMode && videoAudio;
		}

		bool vlcStartTime(bool hasPlaylist, uint32_t startDelay, bool showSnapshotDelay, bool showSnapshotNoVideo)
		{
			return hasPlaylist && startDelay == 0 && !showSnapshotDelay && !showSnapshotNoVideo;
		}

		uint8_t vlcStartOutcome(bool isPlaying, bool hasVlc, bool videoPreviews, bool pathEmpty)
		{
			if (isPlaying || !hasVlc || !videoPreviews)
				return 0;
			if (pathEmpty)
				return 1;
			return 2;
		}

		bool vlcUpdateStops(bool videoPreviews, bool isPlaying)
		{
			return !videoPreviews && isPlaying;
		}

		bool vlcParseFinished(bool isParsing, bool hasMedia, bool parsedStatus)
		{
			return isParsing && hasMedia && parsedStatus;
		}

		bool vlcShouldNotifyStarted(bool hasShownContext, bool isPlaying, bool isWaiting)
		{
			return hasShownContext && !isPlaying && isWaiting;
		}

		bool vlcLoopAllowed(bool isPlaying, bool hasPlayer, bool hasMedia, bool isParsing)
		{
			return isPlaying && hasPlayer && hasMedia && !isParsing;
		}

		struct VlcLoopStep
		{
			int32_t currentLoop;
			bool stop;
		};

		VlcLoopStep vlcLoopStep(int32_t loops, int32_t currentLoop)
		{
			if (loops >= 0)
			{
				++currentLoop;
				if (currentLoop > loops)
					return { currentLoop, true };
			}
			return { currentLoop, false };
		}

		bool vlcIdle(bool isPlaying, bool isWaiting, bool isDelayed)
		{
			return !isPlaying && !isWaiting && !isDelayed;
		}

		bool vlcIsPaused(bool isPlaying, bool isWaiting, bool isDelayed, bool hasMedia)
		{
			return vlcIdle(isPlaying, isWaiting, isDelayed) && hasMedia;
		}

		uint8_t vlcPausePlan(bool isPlaying, bool isWaiting, bool isDelayed, bool hasPlayer, bool hasMedia)
		{
			if (vlcIdle(isPlaying, isWaiting, isDelayed))
				return 0;
			if (!hasPlayer || !hasMedia)
				return 1;
			return 2;
		}

		uint8_t vlcResumePlan(bool isPlaying, bool hasPlayer, bool hasMedia)
		{
			if (isPlaying)
				return 0;
			if (!hasPlayer || !hasMedia)
				return 1;
			return 2;
		}

		bool vlcStopNeeded(bool hasPlayer, bool hasMedia, bool hasContext)
		{
			return hasPlayer || hasMedia || hasContext;
		}

		bool vlcResizeNeeded(bool hasTexture, uint32_t width, uint32_t height)
		{
			if (!hasTexture)
				return false;
			return width != 0 || height != 0;
		}

		bool vlcRenderAllowed(bool plays, bool hasTexture, bool hasVideoPath, bool samePath, bool textureLoaded)
		{
			return plays || (hasTexture && hasVideoPath && samePath && textureLoaded);
		}

		bool vlcPlays(bool isPlaying, bool hasContext, bool isParsing)
		{
			return isPlaying && hasContext && !isParsing;
		}

		bool vlcHasEffect(uint32_t startDelay, bool isAnimated, bool hasScale)
		{
			return startDelay > 0 && !(isAnimated && hasScale);
		}

		bool vlcHasOwnOpacity(bool isAnimated, bool hasOpacity)
		{
			return isAnimated && hasOpacity;
		}

		bool filmEffectScales(uint8_t effect)
		{
			return effect != 0;
		}

		bool vlcOnShowPausesStoryboard(bool hasStoryboard, uint32_t startDelay)
		{
			return hasStoryboard && startDelay > 0;
		}

		bool roundCornersCut(float radius, bool shaderSupports)
		{
			return radius > 0.0f && shaderSupports;
		}

		void vlcOptimizeBounds(const float screen[2], const float target[2], float out[2])
		{
			const bool targetEmpty = target[0] == 0.0f && target[1] == 0.0f;
			if (!targetEmpty && (target[0] < screen[0] || target[1] < screen[1]))
			{
				out[0] = target[0];
				out[1] = target[1];
			}
			else
			{
				out[0] = screen[0];
				out[1] = screen[1];
			}
		}

		struct ActivityGeometry
		{
			float spacing;
			float size[2];
			float position[3];
		};

		ActivityGeometry activityDefaultGeometry(const int32_t screen[2], int32_t players)
		{
			const float height = static_cast<float>(screen[1]);
			const float spacing = static_cast<int>(height / 200.0f);
			const float itemSize = height / 100.0f;
			const float margin = static_cast<int>(height / 280.0f);
			ActivityGeometry result = {};
			result.spacing = spacing;
			result.size[0] = itemSize * static_cast<float>(players) + spacing * static_cast<float>(players - 1);
			result.size[1] = itemSize;
			result.position[0] = margin;
			result.position[1] = height - itemSize - margin;
			result.position[2] = 0.0f;
			return result;
		}

		struct ActivityPadStart
		{
			int32_t keyState;
			int32_t timeout;
		};

		ActivityPadStart activityPadPress(bool isHotkey)
		{
			return { isHotkey ? 2 : 1, 150 };
		}

		struct ActivityPadTick
		{
			int32_t keyState;
			int32_t timeout;
		};

		ActivityPadTick activityPadTick(int32_t keyState, int32_t timeout, int32_t delta)
		{
			if (timeout == 0)
				return { keyState, timeout };
			const int32_t next = timeout - delta;
			if (next <= 0)
				return { 0, 0 };
			return { keyState, next };
		}

		uint8_t activitySide(uint8_t alignment)
		{
			if (alignment == 1 || alignment == 2)
				return alignment;
			return 0;
		}

		float activityFontSize(float height, bool smallScreen)
		{
			return height * (smallScreen ? 0.55f : 0.70f);
		}

		struct ActivityChoice
		{
			uint8_t picture;
			uint8_t color;
			uint8_t shape;
			uint8_t textKind;
			int32_t textValue;
		};

		std::vector<ActivityChoice> activityItems(const EsActivityItemsInput& input)
		{
			std::vector<ActivityChoice> items;
			if ((input.view & 1) != 0 && input.showControllerActivity)
			{
				for (size_t i = 0; i < input.padCount; ++i)
				{
					const EsActivityPadInput& pad = input.pads[i];
					if (!pad.present)
						continue;
					unsigned int color = 0;
					if (pad.keyState != 0)
						color = pad.keyState == 1 ? 1 : 2;
					const bool hasText = input.showControllerBattery && pad.batteryLevel >= 0;
					items.push_back({ static_cast<uint8_t>(pad.isWheel ? 1 : 0), static_cast<uint8_t>(color),
					    static_cast<uint8_t>(pad.isWheel ? 2 : 1), static_cast<uint8_t>(hasText ? 1 : 0),
					    hasText ? pad.batteryLevel : 0 });
				}
				for (size_t i = 0; i < input.gunCount; ++i)
				{
					const EsActivityGunInput& gun = input.guns[i];
					if (gun.isMouse)
						continue;
					items.push_back({ 2, static_cast<uint8_t>(gun.isDown ? 1 : 0), 1, 0, 0 });
				}
			}
			if (input.showNetwork)
			{
				if ((input.view & 8) != 0 && input.planeModeEnabled && input.hasPlaneModeImage)
					items.push_back({ 3, 0, 0, 0, 0 });
				else if ((input.view & 4) != 0 && input.networkConnected && input.hasNetworkImage)
					items.push_back({ 4, 0, 0, 0, 0 });
			}
			if ((input.view & 2) != 0 && input.batteryHas && input.hasBatteryImage && input.showBattery.length != 0)
			{
				const bool hasText = textOf(input.showBattery) == "text";
				items.push_back({ 5, 0, 0, static_cast<uint8_t>(hasText ? 2 : 0), hasText ? input.batteryLevel : 0 });
			}
			return items;
		}

		std::string activityItemText(uint8_t textKind, int32_t value)
		{
			if (textKind == 1)
				return std::to_string(value) + "% ";
			if (textKind == 2)
				return std::to_string(value) + "%";
			return "";
		}

		struct BatteryPlace
		{
			float position[2];
			float size[2];
		};

		BatteryPlace batteryIndicatorPlace(const float screen[2], bool smallScreen)
		{
			const double width = screen[0];
			const double height = screen[1];
			BatteryPlace place = {};
			if (smallScreen)
			{
				place.position[0] = static_cast<float>(width * 0.915);
				place.position[1] = static_cast<float>(height * 0.013);
				place.size[0] = static_cast<float>(width * 0.07);
				place.size[1] = static_cast<float>(height * 0.07);
			}
			else
			{
				place.position[0] = static_cast<float>(width * 0.955);
				place.position[1] = static_cast<float>(height * 0.0125);
				place.size[0] = static_cast<float>(width * 0.033);
				place.size[1] = static_cast<float>(height * 0.033);
			}
			return place;
		}

		struct BatteryChangePlan
		{
			bool apply = false;
			bool clearBattery = false;
			bool resetFont = false;
			bool resetPicture = false;
		};

		BatteryChangePlan batteryChangePlan(bool hasBatteryView, bool oldHas, bool oldCharging, int32_t oldLevel,
		    bool newHas, bool newCharging, int32_t newLevel)
		{
			BatteryChangePlan plan;
			if (!hasBatteryView)
			{
				plan.clearBattery = true;
				return plan;
			}
			if (oldHas == newHas && oldCharging == newCharging && oldLevel == newLevel)
				return plan;
			plan.apply = true;
			plan.resetFont = oldLevel != newLevel;
			plan.resetPicture = oldHas != newHas || oldCharging != newCharging;
			return plan;
		}

		struct FrameBehindPlan
		{
			float left, top, width, height;
			int32_t x, y, w, h;
			int32_t clipLeft, clipTop, clipWidth, clipHeight;
		};

		FrameBehindPlan frameBehindPlan(const int32_t rect[4], const float corner[2], const int32_t screen[2])
		{
			const float left = static_cast<float>(rect[0]) + corner[0] / 2.0f;
			const float top = static_cast<float>(rect[1]) + corner[1] / 2.0f;
			const float width = static_cast<float>(rect[2]) - corner[0];
			const float height = static_cast<float>(rect[3]) - corner[1];
			constexpr int margin = 50;
			FrameBehindPlan plan = {};
			plan.left = left;
			plan.top = top;
			plan.width = width;
			plan.height = height;
			plan.x = static_cast<int32_t>(maxF(0.0f, left - margin));
			plan.y = static_cast<int32_t>(maxF(0.0f, top - margin));
			plan.w = static_cast<int32_t>(minF(static_cast<float>(screen[0]), width + 2 * margin));
			plan.h = static_cast<int32_t>(minF(static_cast<float>(screen[1]), height + 2 * margin));
			plan.clipLeft = static_cast<int32_t>(left);
			plan.clipTop = static_cast<int32_t>(top);
			plan.clipWidth = static_cast<int32_t>(width);
			plan.clipHeight = static_cast<int32_t>(height);
			return plan;
		}

		bool frameBehindForgets(bool kept, bool animated)
		{
			return !kept || animated;
		}

		bool ninePatchPaddingScales(const float padding[4])
		{
			return std::abs(padding[0]) < 1 && std::abs(padding[1]) < 1 && std::abs(padding[2]) < 1 && std::abs(padding[3]) < 1;
		}

		void asyncNotificationPosition(const float screen[2], const float size[2], float out[2])
		{
			out[0] = screen[0] * 0.99f - size[0];
			out[1] = screen[1] * 0.02f;
		}

		void volumeInfoPosition(const float screen[2], float out[2])
		{
			out[0] = screen[0] * 0.02f;
			out[1] = screen[1] * 0.04f;
		}

		uint8_t switchTextValue(bool isOn, bool hasAuto, bool isAuto)
		{
			if (hasAuto && isAuto)
				return 2;
			return isOn ? 1 : 0;
		}

		struct SwitchState
		{
			bool isAuto;
			bool isOn;
		};

		SwitchState switchSetValue(SwitchState now, bool hasAuto, const std::string& value)
		{
			now.isAuto = hasAuto && value == "auto";
			if (!now.isAuto)
				now.isOn = value == "true";
			return now;
		}

		uint8_t switchSayChoice(bool isOn, bool hasAuto, bool isAuto)
		{
			if (hasAuto && isAuto)
				return 0;
			return isOn ? 1 : 2;
		}

		bool buttonPressAllowed(bool enabled, bool hasFunction)
		{
			return enabled && hasFunction;
		}

		float sliderWidth(float screenWidth, bool smallScreen)
		{
			const float width = smallScreen ? 0.25f : 0.15f;
			return screenWidth * width;
		}

		bool imageIsTemplatePath(const std::string& path)
		{
			return !path.empty() && path[0] == '{';
		}

		uint8_t imagePlaylistKind(const std::string& extensionLower)
		{
			if (extensionLower == ".gif" || extensionLower == ".apng")
				return 1;
			if (extensionLower == ".m3u")
				return 2;
			return 0;
		}

		uint8_t imageLoadChoice(bool pathEmpty, bool checkFileExists, bool pathExists, bool defaultNonEmpty,
		    bool defaultExists, bool playlistHasCache)
		{
			if (pathEmpty || (checkFileExists && !pathExists))
			{
				if (defaultNonEmpty && defaultExists)
					return 1;
				return 0;
			}
			if (playlistHasCache)
				return 2;
			return 3;
		}

		struct ExistsLog
		{
			const std::set<std::string>* existing = nullptr;
			std::vector<std::string>* calls = nullptr;
		};

		bool exists(const std::string& path, ExistsLog& log)
		{
			log.calls->push_back(path);
			return log.existing->count(path) != 0;
		}

		bool cFileExists(void* context, EsText path)
		{
			auto& log = *static_cast<ExistsLog*>(context);
			const std::string name = textOf(path);
			log.calls->push_back(name);
			return log.existing->count(name) != 0;
		}

		uint8_t imageLoadFileChoice(const std::string& path, bool checkFileExists, const std::string& defaultPath,
		    bool playlistHasCache, ExistsLog& log)
		{
			if (path.empty() || (checkFileExists && !exists(path, log)))
			{
				if (!defaultPath.empty() && exists(defaultPath, log))
					return 1;
				return 0;
			}
			if (playlistHasCache)
				return 2;
			return 3;
		}

		bool imageCanWait(bool isLoadedFirst, bool dynamic, bool fades)
		{
			return !isLoadedFirst && dynamic && !fades;
		}

		bool imageDefaultPathShown(const std::string& oldDefault, const std::string& value, bool pathEmpty, bool newPathExists)
		{
			return oldDefault != value && !value.empty() && newPathExists && pathEmpty;
		}

		struct PlaylistTick
		{
			bool advance;
			float timer;
		};

		PlaylistTick playlistTick(float timer, int32_t delta, int32_t delay)
		{
			timer += delta;
			if (timer >= delay)
				return { true, 0.0f };
			return { false, timer };
		}

		int8_t textHorizontalSide(uint8_t alignment)
		{
			return alignment == 0 ? -1 : (alignment == 2 ? 1 : 0);
		}

		int8_t textVerticalSide(uint8_t alignment)
		{
			return alignment == 4 ? 1 : (alignment == 1 ? 0 : -1);
		}

		uint8_t textAutoScrollMode(const std::string& value)
		{
			if (value == "horizontal")
				return 1;
			if (value == "vertical")
				return 2;
			return 0;
		}

		uint8_t textMultiLineMode(const std::string& value)
		{
			if (value == "true")
				return 1;
			if (value == "false")
				return 2;
			return 0;
		}

		size_t textSingleLineLength(const std::string& text, bool singleLine)
		{
			if (singleLine)
			{
				const size_t newline = text.find('\n');
				if (newline != std::string::npos)
					return newline;
			}
			return text.size();
		}

		std::pair<int32_t, std::string> textFontChoice(const std::string& path, int32_t size, bool hasFont,
		    int32_t currentSize, const std::string& currentPath, const std::string& defaultPath, int32_t mediumSize)
		{
			const int32_t fontSize = size > 0 ? size : (hasFont ? currentSize : mediumSize);
			const std::string fontPath = !path.empty() ? path : (hasFont ? currentPath : defaultPath);
			return { fontSize, fontPath };
		}

		int8_t alignHorizontalFromTheme(const std::string& value)
		{
			if (value == "left")
				return 0;
			if (value == "center")
				return 1;
			if (value == "right")
				return 2;
			return -1;
		}

		int8_t alignVerticalFromTheme(const std::string& value)
		{
			if (value == "top")
				return 3;
			if (value == "center")
				return 1;
			if (value == "bottom")
				return 4;
			return -1;
		}

		void helpHitArea(const int32_t rect[4], bool hasFont, float fontHeight, int32_t screenHeight, float positionY, int32_t out[4])
		{
			int32_t x = rect[0], y = rect[1], w = rect[2], h = rect[3];
			if (hasFont && fontHeight > static_cast<float>(screenHeight) - positionY)
				h = screenHeight - y;
			if (x < 20)
			{
				w += x;
				x = 0;
			}
			out[0] = x;
			out[1] = y;
			out[2] = w;
			out[3] = h;
		}

		struct MediaInput
		{
			std::string label, imagePath, marqueePath, videoPath;
			std::string defaultLogoBackground, defaultGameTexture, defaultFolderTexture;
			bool favorite = false;
			bool hasFavoriteMedia = false;
			bool isAudio = false;
			bool isVideo = false;
			bool preloadMedias = false;
			bool virtualFolder = false;
			bool folder = false;
			bool hasMarquee = false;
			bool isMinSizeTile = false;
			bool allowVideo = false;
			uint8_t imageSource = 0;
		};

		struct MediaOutput
		{
			std::string label, image, marquee, video, forceMarquee;
			bool imageIsDefault = false;
			bool hasForceMarquee = false;
			bool forceEmptyMarquee = false;
			bool updateMarquee = false;
			bool videoHasDelay = false;
		};

		void gridTileMedia(const MediaInput& in, ExistsLog& log, MediaOutput& out)
		{
			std::string label = in.label;
			if (!in.favorite || in.hasFavoriteMedia)
			{
				if (startsWithGlyph(label))
					label = label.substr(4);
			}

			std::string imagePath = in.imagePath;
			std::string videoPath = in.videoPath;
			if (in.isAudio && videoPath.empty())
			{
				videoPath = imagePath;
				if (exists(":/mp3.jpg", log))
					imagePath = ":/mp3.jpg";
			}
			else if (in.isVideo && videoPath.empty())
			{
				videoPath = imagePath;
				imagePath = "";
			}

			bool setMarquee = true;
			out = MediaOutput();
			out.label = label;

			const bool hasImage = in.preloadMedias ? !imagePath.empty() : exists(imagePath, log);
			if (hasImage)
			{
				if (in.virtualFolder)
				{
					out.label.clear();
					if (!in.defaultLogoBackground.empty() && in.isMinSizeTile)
					{
						out.image = in.defaultLogoBackground;
						out.imageIsDefault = false;
						out.forceMarquee = imagePath;
						out.hasForceMarquee = true;
						setMarquee = false;
					}
					else
					{
						out.image = imagePath;
						out.imageIsDefault = true;
					}
				}
				else
				{
					out.image = imagePath;
					out.imageIsDefault = false;
				}
				if (in.imageSource == 3)
					out.label.clear();
			}
			else if (in.imageSource == 3)
			{
				out.image.clear();
				out.imageIsDefault = false;
			}
			else if (in.folder)
			{
				out.image = in.defaultFolderTexture;
				out.imageIsDefault = in.defaultFolderTexture == ":/folder.svg";
			}
			else if (!in.defaultLogoBackground.empty() && in.hasMarquee && !in.marqueePath.empty() &&
			    exists(in.marqueePath, log))
			{
				out.image = in.defaultLogoBackground;
				out.imageIsDefault = false;
			}
			else
			{
				out.image = in.defaultGameTexture;
				out.imageIsDefault = in.defaultGameTexture == ":/cartridge.svg";
			}

			if (setMarquee)
			{
				if (!in.defaultLogoBackground.empty() && in.isMinSizeTile)
					out.forceEmptyMarquee = true;
				if (in.hasMarquee)
				{
					out.updateMarquee = true;
					const bool hasMedia = in.preloadMedias ? !in.marqueePath.empty() : exists(in.marqueePath, log);
					out.marquee = hasMedia ? in.marqueePath : "";
				}
			}

			if (in.allowVideo)
			{
				const bool hasVideoMedia = in.preloadMedias ? !videoPath.empty() : exists(videoPath, log);
				if (hasVideoMedia)
				{
					out.videoHasDelay = true;
					out.video = videoPath;
				}
			}
		}
	}   // namespace Old

	// ---------------------------------------------------------------------------
	// Carousel

	void testCarousel()
	{
		const auto& pool = textPool();
		for (const std::string& text : pool)
		{
			const EsText value = Utils::RustText::view(text);
			check(es_carousel_kind(value) == Old::carouselKind(text), "es_carousel_kind");
			check(es_carousel_alignment(value) == Old::carouselAlignment(text), "es_carousel_alignment");
			check(es_carousel_image_source(value) == Old::carouselImageSource(text), "es_carousel_image_source");
			check(es_carousel_gradient_horizontal(value) == Old::carouselGradientHorizontal(text), "es_carousel_gradient_horizontal");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string text = randomText();
			const EsText value = Utils::RustText::view(text);
			check(es_carousel_kind(value) == Old::carouselKind(text), "es_carousel_kind random");
			check(es_carousel_alignment(value) == Old::carouselAlignment(text), "es_carousel_alignment random");
			check(es_carousel_image_source(value) == Old::carouselImageSource(text), "es_carousel_image_source random");
			check(es_carousel_gradient_horizontal(value) == Old::carouselGradientHorizontal(text),
			    "es_carousel_gradient_horizontal random");
		}

		for (const std::string& view : pool)
		{
			const float size[2] = { number(1000), number(1000) };
			const float screen[2] = { number(1000), number(1000) };
			float expected[2];
			float actual[2];
			Old::carouselThemeSize(view == "gamecarousel", size, screen, expected);
			es_carousel_theme_size(Utils::RustText::view(view), size, screen, actual);
			check(samePair(actual, expected), "es_carousel_theme_size");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string view = yes() ? "gamecarousel" : randomText();
			const float size[2] = { real(1000), real(1000) };
			const float screen[2] = { real(1000), real(1000) };
			float expected[2];
			float actual[2];
			Old::carouselThemeSize(view == "gamecarousel", size, screen, expected);
			es_carousel_theme_size(Utils::RustText::view(view), size, screen, actual);
			check(samePair(actual, expected), "es_carousel_theme_size random");
		}

		const float shownEdges[] = {
			0.0f,
			-0.0f,
			0.5f,
			-0.5f,
			1.5f,
			-1.5f,
			2.5f,
			-2.5f,
			123.456f,
			-123.456f,
			1e6f,
			-1e6f,
			std::nextafter(0.5f, 0.0f),
			std::nextafter(0.5f, 1.0f),
			std::nextafter(1.5f, 0.0f),
			std::nextafter(-0.5f, 0.0f),
			std::nextafter(-1.5f, 0.0f),
			999999.9f,
			-999999.9f,
		};
		for (float value : shownEdges)
			check(es_carousel_shown(value) == Old::carouselShown(value), "es_carousel_shown edge");
		for (int i = 0; i < 5000; ++i)
		{
			const float value = real(3000) / 7.0f;
			check(es_carousel_shown(value) == Old::carouselShown(value), "es_carousel_shown random");
		}

		for (int vertical = 0; vertical < 2; ++vertical)
		{
			for (int alignment = 0; alignment < 256; ++alignment)
			{
				check(es_carousel_side(vertical != 0, static_cast<uint8_t>(alignment)) ==
				        Old::carouselSide(vertical != 0, static_cast<uint8_t>(alignment)),
				    "es_carousel_side");
				float expected[2];
				float actual[2];
				Old::carouselLogoOrigin(vertical != 0, static_cast<uint8_t>(alignment), expected);
				es_carousel_logo_origin(vertical != 0, static_cast<uint8_t>(alignment), actual);
				check(samePair(actual, expected), "es_carousel_logo_origin");
			}
		}

		for (int source = 0; source < 256; ++source)
		{
			const std::string expected = Old::carouselMediaName(static_cast<uint8_t>(source));
			const std::string actual = textOf(es_carousel_media_name(static_cast<uint8_t>(source)));
			check(actual == expected, "es_carousel_media_name");
			for (int hasPath = 0; hasPath < 2; ++hasPath)
				for (int pathExists = 0; pathExists < 2; ++pathExists)
					check(es_carousel_logo_as_image(static_cast<uint8_t>(source), hasPath != 0, pathExists != 0) ==
					        Old::carouselLogoAsImage(static_cast<uint8_t>(source), hasPath != 0, pathExists != 0),
					    "es_carousel_logo_as_image");
		}

		const float logoEdges[][2] = { { 0.0f, 0.0f }, { 640.0f, 480.0f }, { 640.0f, 10.0f }, { -1.0f, 2.0f },
			{ std::nextafter(640.0f, 0.0f), 480.0f } };
		for (int i = 0; i < 5000; ++i)
		{
			const uint8_t source = static_cast<uint8_t>(below(16));
			const float size[2] = { i < 5 ? logoEdges[i][0] : real(1000), i < 5 ? logoEdges[i][1] : real(1000) };
			const float logo[2] = { i < 5 ? logoEdges[i][0] : real(1000), i < 5 ? logoEdges[i][1] : real(1000) };
			check(es_carousel_logo_rotates_by_target(source, size, logo) ==
			        Old::carouselLogoRotatesByTarget(source, size, logo),
			    "es_carousel_logo_rotates_by_target");
			const float origin[2] = { real(2), real(2) };
			const float expected[2] = { logo[0] * origin[0], logo[1] * origin[1] };
			float actual[2];
			es_carousel_logo_position(logo, origin, actual);
			check(samePair(actual, expected), "es_carousel_logo_position unrelated");
		}
		const float logoValues[] = { 0.0f, -0.0f, -10.5f, 10.5f, NAN, INFINITY };
		for (float logoValue : logoValues)
			for (float originValue : logoValues)
			{
				const float logo[2] = { logoValue, logoValue };
				const float origin[2] = { originValue, originValue };
				const float expected[2] = { logo[0] * origin[0], logo[1] * origin[1] };
				float actual[2];
				es_carousel_logo_position(logo, origin, actual);
				check(samePair(actual, expected), "es_carousel_logo_position edge");
			}
		for (int i = 0; i < 20000; ++i)
		{
			const int32_t index = below(45) - 10;
			const int32_t count = below(25) - 5;
			const int32_t start = below(45) - 10;
			const int32_t visible = below(30) - 5;
			const int32_t cursor = below(45) - 10;
			check(es_carousel_logo_updated(index, count, start, visible, cursor) ==
			        Old::carouselLogoUpdated(index, count, start, visible, cursor),
			    "es_carousel_logo_updated");
		}

		for (int a = 0; a < 2; ++a)
			for (int b = 0; b < 2; ++b)
			{
				check(es_carousel_slides(a != 0, b != 0) == Old::carouselSlides(a != 0, b != 0), "es_carousel_slides");
				check(es_carousel_transition_duration(a != 0, b != 0, 500.7f) ==
				        Old::carouselTransitionDuration(a != 0, b != 0, 500.7f),
				    "es_carousel_transition_duration");
			}
		const float speeds[] = { -500.7f, -1.9f, -0.5f, 0.0f, 0.5f, 1.9f, 16.0f, 1000.9f, 100000.5f };
		for (float speed : speeds)
			for (int a = 0; a < 2; ++a)
				for (int b = 0; b < 2; ++b)
					check(es_carousel_transition_duration(a != 0, b != 0, speed) ==
					        Old::carouselTransitionDuration(a != 0, b != 0, speed),
					    "es_carousel_transition_duration edge");
	}

	// ---------------------------------------------------------------------------
	// Tiles of a grid

	void testTiles()
	{
		const auto& pool = textPool();
		for (const std::string& text : pool)
		{
			const EsText value = Utils::RustText::view(text);
			check(es_tile_fit_from_theme(value) == Old::tileFitFromTheme(text), "es_tile_fit_from_theme");
			check(es_tile_is_default_picture(false, value) == Old::tileIsDefaultPicture(false, text), "es_tile_is_default_picture");
			check(es_tile_is_default_picture(true, value) == Old::tileIsDefaultPicture(true, text), "es_tile_is_default_picture default");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string text = randomText();
			const EsText value = Utils::RustText::view(text);
			check(es_tile_fit_from_theme(value) == Old::tileFitFromTheme(text), "es_tile_fit_from_theme random");
			const bool isDefault = yes();
			check(es_tile_is_default_picture(isDefault, value) == Old::tileIsDefaultPicture(isDefault, text),
			    "es_tile_is_default_picture random");
		}

		const float screens[][2] = { { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1280.0f, 720.0f }, { -100.0f, 50.5f } };
		for (const auto& screen : screens)
		{
			float expected[2];
			float actual[2];
			Old::tileDefaultSize(screen, expected);
			es_tile_default_size(screen, actual);
			check(samePair(actual, expected), "es_tile_default_size");
		}
		for (int i = 0; i < 4000; ++i)
		{
			const float screen[2] = { real(3000), real(3000) };
			float expected[2];
			float actual[2];
			Old::tileDefaultSize(screen, expected);
			es_tile_default_size(screen, actual);
			check(samePair(actual, expected), "es_tile_default_size random");
		}

		const float paddingEdges[] = { -2.0f, -1.0f, -0.999f, -0.0f, 0.0f, 0.5f, 0.999f, 1.0f, 2.0f, NAN, INFINITY };
		const int paddingValues = static_cast<int>(sizeof(paddingEdges) / sizeof(paddingEdges[0]));
		for (int i = 0; i < 999; ++i)
		{
			float padding[4];
			for (int k = 0; k < 4; ++k)
				padding[k] = paddingEdges[below(paddingValues)];
			if (yes())
				padding[below(4)] = real(20);
			check(es_tile_padding_scales(padding) == Old::tilePaddingScales(padding), "es_tile_padding_scales");
		}
		for (int i = 0; i < 5000; ++i)
		{
			const float padding[4] = { real(10), real(10), real(10), real(10) };
			check(es_tile_padding_scales(padding) == Old::tilePaddingScales(padding), "es_tile_padding_scales random");
		}

		const float heights[] = { 0.0f, -0.0f, 0.5f, -0.5f, 1.0f, NAN, INFINITY };
		for (int i = 0; i < 2000; ++i)
		{
			const bool visible = yes();
			const bool hasSize = yes();
			const float height = heights[below(7)];
			check(es_tile_label_visible(visible, hasSize, height) == Old::tileLabelVisible(visible, hasSize, height),
			    "es_tile_label_visible");
			const bool hasPos = yes();
			const float defaultWidth = heights[below(7)];
			check(es_tile_label_merged(hasPos, hasSize, defaultWidth) == Old::tileLabelMerged(hasPos, hasSize, defaultWidth),
			    "es_tile_label_merged");
		}
		for (int i = 0; i < 5000; ++i)
		{
			const float size[2] = { real(1000), real(1000) };
			const float selected[2] = { i < 4 ? size[i % 2] : real(1000), real(1000) };
			float expected[2];
			float actual[2];
			Old::tileLargestSize(size, selected, expected);
			es_tile_largest_size(size, selected, actual);
			check(samePair(actual, expected), "es_tile_largest_size");
		}

		for (int mask = 0; mask < 8; ++mask)
		{
			const bool hasText = (mask & 1) != 0;
			const bool visible = (mask & 2) != 0;
			const bool isDefault = (mask & 4) != 0;
			check(es_tile_label_shown(hasText, visible, isDefault) == Old::tileLabelShown(hasText, visible, isDefault),
			    "es_tile_label_shown");
		}
		for (int mask = 0; mask < 64; ++mask)
		{
			const bool isDefault = (mask & 1) != 0;
			const bool isCover = (mask & 2) != 0;
			const bool isSelected = (mask & 4) != 0;
			const bool hasVideo = (mask & 8) != 0;
			const bool playing = (mask & 16) != 0;
			const bool fading = (mask & 32) != 0;
			check(es_tile_video_hides_picture(isDefault, isCover, isSelected, hasVideo, playing, fading) ==
			        Old::tileVideoHidesPicture(isDefault, isCover, isSelected, hasVideo, playing, fading),
			    "es_tile_video_hides_picture");
		}
		for (int mask = 0; mask < 32; ++mask)
		{
			const bool allowAnimation = (mask & 1) != 0;
			const bool showing = (mask & 2) != 0;
			const bool allowAnimations = (mask & 4) != 0;
			const bool selected = (mask & 8) != 0;
			const bool hasPosition = (mask & 16) != 0;
			check(es_tile_slides(allowAnimation, showing, allowAnimations, selected, hasPosition) ==
			        Old::tileSlides(allowAnimation, showing, allowAnimations, selected, hasPosition),
			    "es_tile_slides");
		}
	}

	// ---------------------------------------------------------------------------
	// Grids of pictures

	void testGrids()
	{
		const auto& pool = textPool();
		const float paddingEdges[] = { -2.0f, -1.0f, -0.999f, -0.0f, 0.0f, 0.5f, 0.999f, 1.0f, 2.0f, NAN, INFINITY };
		const int paddingValues = static_cast<int>(sizeof(paddingEdges) / sizeof(paddingEdges[0]));
		for (const std::string& text : pool)
		{
			const EsText value = Utils::RustText::view(text);
			check(es_grid_image_source(value) == Old::gridImageSource(text), "es_grid_image_source");
			check(es_grid_center_selection(value) == Old::gridCenterSelection(text), "es_grid_center_selection");
			const EsGridScrollDirection direction = es_grid_scroll_direction(value);
			uint8_t center = 0;
			bool isVertical = false;
			Old::gridScrollDirection(text, center, isVertical);
			check(direction.center == center && direction.isVertical == isVertical, "es_grid_scroll_direction");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string text = randomText();
			const EsText value = Utils::RustText::view(text);
			check(es_grid_image_source(value) == Old::gridImageSource(text), "es_grid_image_source random");
			check(es_grid_center_selection(value) == Old::gridCenterSelection(text), "es_grid_center_selection random");
			const EsGridScrollDirection direction = es_grid_scroll_direction(value);
			uint8_t center = 0;
			bool isVertical = false;
			Old::gridScrollDirection(text, center, isVertical);
			check(direction.center == center && direction.isVertical == isVertical, "es_grid_scroll_direction random");
		}

		const float delays[] = { -INFINITY, -100.0f, -1.0f, -0.001f, -0.0f, 0.0f, 0.001f, 1.0f, 100.0f, INFINITY, NAN };
		for (float delay : delays)
			check(es_grid_video_delay_allowed(delay) == (delay >= 0.0f), "es_grid_video_delay_allowed edge");
		for (int i = 0; i < 3000; ++i)
		{
			const float delay = real(10);
			check(es_grid_video_delay_allowed(delay) == (delay >= 0.0f), "es_grid_video_delay_allowed");
		}

		const uint8_t centers[] = { 0, 1, 2, 3, 255 };
		for (uint8_t center : centers)
			for (int hasLoop = 0; hasLoop < 2; ++hasLoop)
				for (int isLoop = 0; isLoop < 2; ++isLoop)
					check(es_grid_scroll_loop(center, hasLoop != 0, isLoop != 0) ==
					        Old::gridScrollLoop(center, hasLoop != 0, isLoop != 0),
					    "es_grid_scroll_loop");

		const float scaledValues[] = { -2.0f, -1.0f, -0.5f, -0.0f, 0.0f, 0.5f, 1.0f, 2.0f, NAN, INFINITY, -INFINITY };
		for (float value : scaledValues)
		{
			const float screen = number(2000);
			check(sameFloat(es_grid_scaled_dimension(value, screen), Old::gridScaledDimension(value, screen)),
			    "es_grid_scaled_dimension edge");
		}
		for (int i = 0; i < 5000; ++i)
		{
			const float value = real(10);
			const float screen = real(2000);
			check(sameFloat(es_grid_scaled_dimension(value, screen), Old::gridScaledDimension(value, screen)),
			    "es_grid_scaled_dimension");
		}

		for (int i = 0; i < 10000; ++i)
		{
			const bool hasCell = yes();
			const float cell = below(4) == 0 ? 0.0f : real(4);
			const float screenProportion = 0.25f + number(400) / 100.0f;
			float layout[2] = { 0.0f, 0.0f };
			if (below(3) == 0)
				layout[0] = real(20);
			else
				layout[1] = real(20);
			if (below(10) == 0)
			{
				layout[0] = 0.0f;
				layout[1] = 0.0f;
			}
			float expected[2];
			float actual[2];
			Old::gridAutoLayout(layout, screenProportion, hasCell, cell, expected);
			es_grid_auto_layout(layout, screenProportion, hasCell, cell, actual);
			check(samePair(actual, expected), "es_grid_auto_layout");
		}
		{
			const float layout[2] = { std::nextafter(0.5f, 0.0f), 0.0f };
			float expected[2];
			float actual[2];
			Old::gridAutoLayout(layout, 1.0f, false, 0.0f, expected);
			es_grid_auto_layout(layout, 1.0f, false, 0.0f, actual);
			check(samePair(actual, expected), "es_grid_auto_layout near half");
		}

		for (int i = 0; i < 2000; ++i)
		{
			const float margin[2] = { paddingEdges[below(paddingValues)], paddingEdges[below(paddingValues)] };
			check(es_grid_margin_scales(margin) == Old::gridMarginScales(margin), "es_grid_margin_scales");
			const float padding[4] = { paddingEdges[below(paddingValues)], paddingEdges[below(paddingValues)],
				paddingEdges[below(paddingValues)], paddingEdges[below(paddingValues)] };
			check(es_grid_padding_scales(padding) == Old::gridPaddingScales(padding), "es_grid_padding_scales");
			check(es_nine_patch_padding_scales(padding) == Old::ninePatchPaddingScales(padding), "es_nine_patch_padding_scales");
		}

		for (int count = 0; count <= 8; ++count)
		{
			if (count == 0)
			{
				check(es_grid_cursor_after_order(nullptr, 0, 0) == 0, "es_grid_cursor_after_order empty");
				check(es_grid_cursor_after_order(nullptr, 0, 5) == 5, "es_grid_cursor_after_order empty away");
				continue;
			}
			for (int test = 0; test < 200; ++test)
			{
				std::vector<int> order(static_cast<size_t>(count));
				for (int i = 0; i < count; ++i)
					order[static_cast<size_t>(i)] = i;
				for (int i = count - 1; i > 0; --i)
					std::swap(order[static_cast<size_t>(i)], order[static_cast<size_t>(below(i + 1))]);
				for (int cursor = -2; cursor <= count + 2; ++cursor)
				{
					const int expected = cursor < 0 || cursor >= count ? cursor : [&]()
					{
						int position = 0;
						for (int k = 0; k < count; ++k)
							if (order[static_cast<size_t>(k)] == cursor)
								position = k;
						return position;
					}();
					check(es_grid_cursor_after_order(order.data(), order.size(), cursor) == expected,
					    "es_grid_cursor_after_order");
				}
			}
		}
		// The old code wrote outside its vector for an invalid order (undefined behaviour).
		// Rust leaves the cursor alone instead.
		{
			const int32_t invalid[] = { 1, 0, 5 };
			check(es_grid_cursor_after_order(invalid, 3, 1) == 1, "es_grid_cursor_after_order invalid order");
			const int32_t negative[] = { 1, -1, 0 };
			check(es_grid_cursor_after_order(negative, 3, 2) == 2, "es_grid_cursor_after_order negative order");
		}

		for (const std::string& label : pool)
		{
			const EsText value = Utils::RustText::view(label);
			for (int favorite = 0; favorite < 2; ++favorite)
				for (int hasMedia = 0; hasMedia < 2; ++hasMedia)
				{
					std::string actual;
					es_grid_tile_label(value, favorite != 0, hasMedia != 0, &actual, appendString);
					check(actual == Old::gridTileLabel(label, favorite != 0, hasMedia != 0), "es_grid_tile_label");
				}
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string label = randomText();
			const bool favorite = yes();
			const bool hasMedia = yes();
			std::string actual;
			es_grid_tile_label(Utils::RustText::view(label), favorite, hasMedia, &actual, appendString);
			check(actual == Old::gridTileLabel(label, favorite, hasMedia), "es_grid_tile_label random");
		}
	}

	// ---------------------------------------------------------------------------
	// Media chosen for a tile of a grid

	void testGridTileMedia()
	{
		const auto& pool = textPool();
		const std::string imagePaths[] = { "", "/games/a.png", "/games/song.flac", "/games/clip.mp4", ":/mp3.jpg",
			"/games/missing.png", std::string("\xFF\xFE.png", 6), std::string("pic\0x", 5) };
		const std::string special[] = { ":/mp3.jpg", ":/folder.svg", ":/cartridge.svg", "/theme/logo.png", "" };

		for (int test = 0; test < 30000; ++test)
		{
			Old::MediaInput in;
			const auto pick = [&]() -> std::string
			{
				if (below(3) == 0)
					return "";
				if (below(4) == 0)
					return imagePaths[below(static_cast<int>(sizeof(imagePaths) / sizeof(imagePaths[0])))];
				return randomText();
			};
			in.label = below(3) == 0 ? std::string("\xEF\x80\x86 ") + randomText() : randomText();
			in.imagePath = pick();
			in.marqueePath = pick();
			in.videoPath = pick();
			in.defaultLogoBackground = below(3) == 0 ? "" : (yes() ? "/theme/logo.png" : randomText());
			in.defaultGameTexture = yes() ? ":/cartridge.svg" : (yes() ? "" : randomText());
			in.defaultFolderTexture = yes() ? ":/folder.svg" : (yes() ? "" : randomText());
			in.favorite = yes();
			in.hasFavoriteMedia = yes();
			in.isAudio = below(4) == 0;
			in.isVideo = below(4) == 0;
			in.preloadMedias = yes();
			in.virtualFolder = below(4) == 0;
			in.folder = below(4) == 0;
			in.hasMarquee = yes();
			in.isMinSizeTile = yes();
			in.allowVideo = yes();
			in.imageSource = static_cast<uint8_t>(below(12));

			std::set<std::string> existing;
			auto consider = [&](const std::string& path)
			{
				if (below(2) == 0)
					existing.insert(path);
			};
			for (const std::string& path : imagePaths)
				consider(path);
			for (const std::string& path : special)
				consider(path);
			for (const std::string& path : pool)
				consider(path);
			existing.erase("");   // keep an empty path nearly always missing; a few cases make it exist below
			if (below(50) == 0)
				existing.insert("");

			std::vector<std::string> oldCalls;
			Old::ExistsLog oldLog = { &existing, &oldCalls };
			Old::MediaOutput expected;
			Old::gridTileMedia(in, oldLog, expected);

			std::vector<std::string> newCalls;
			Old::ExistsLog newLog = { &existing, &newCalls };
			EsGridTileMediaInput input = {};
			input.label = Utils::RustText::view(in.label);
			input.imagePath = Utils::RustText::view(in.imagePath);
			input.marqueePath = Utils::RustText::view(in.marqueePath);
			input.videoPath = Utils::RustText::view(in.videoPath);
			input.defaultLogoBackground = Utils::RustText::view(in.defaultLogoBackground);
			input.defaultGameTexture = Utils::RustText::view(in.defaultGameTexture);
			input.defaultFolderTexture = Utils::RustText::view(in.defaultFolderTexture);
			input.filesContext = &newLog;
			input.fileExists = Old::cFileExists;
			input.favorite = in.favorite;
			input.hasFavoriteMedia = in.hasFavoriteMedia;
			input.isAudio = in.isAudio;
			input.isVideo = in.isVideo;
			input.preloadMedias = in.preloadMedias;
			input.virtualFolder = in.virtualFolder;
			input.folder = in.folder;
			input.hasMarquee = in.hasMarquee;
			input.isMinSizeTile = in.isMinSizeTile;
			input.allowVideo = in.allowVideo;
			input.imageSource = in.imageSource;

			std::string label, image, marquee, video, forceMarquee;
			EsGridTileMediaOutput output = {};
			output.label = &label;
			output.image = &image;
			output.marquee = &marquee;
			output.video = &video;
			output.forceMarquee = &forceMarquee;
			output.append = appendString;
			es_grid_tile_media(&input, &output);

			bool same = label == expected.label && image == expected.image && marquee == expected.marquee &&
			    video == expected.video && forceMarquee == expected.forceMarquee &&
			    output.imageIsDefault == expected.imageIsDefault && output.hasForceMarquee == expected.hasForceMarquee &&
			    output.forceEmptyMarquee == expected.forceEmptyMarquee && output.updateMarquee == expected.updateMarquee &&
			    output.videoHasDelay == expected.videoHasDelay;
			check(same, "es_grid_tile_media values");
			check(newCalls == oldCalls, "es_grid_tile_media fileExists calls");
			if (newCalls != oldCalls)
			{
				check(false, "calls old=" + std::to_string(oldCalls.size()) + " new=" + std::to_string(newCalls.size()));
			}
		}
	}

	// ---------------------------------------------------------------------------
	// Videos and VLC

	void testVideos()
	{
		const auto& pool = textPool();
		for (const std::string& text : pool)
			check(es_video_snapshot_source(Utils::RustText::view(text)) == Old::videoSnapshotSource(text),
			    "es_video_snapshot_source");
		for (int i = 0; i < 3000; ++i)
		{
			const std::string text = randomText();
			check(es_video_snapshot_source(Utils::RustText::view(text)) == Old::videoSnapshotSource(text),
			    "es_video_snapshot_source random");
		}

		const float loopValues[] = { -100.5f, -1.5f, -0.5f, -0.0f, 0.0f, 0.5f, 1.9f, 2.5f, 1000.7f };
		for (int hasLoops = 0; hasLoops < 2; ++hasLoops)
		{
			for (float value : loopValues)
				check(es_video_loops(hasLoops != 0, value) == Old::videoLoops(hasLoops != 0, value), "es_video_loops edge");
			for (int i = 0; i < 2000; ++i)
			{
				const float value = real(5000) / 7.0f;
				check(es_video_loops(hasLoops != 0, value) == Old::videoLoops(hasLoops != 0, value), "es_video_loops");
			}
		}

		const float clampValues[] = { -INFINITY, -5.0f, -1.0f, -0.0f, 0.0f, 0.25f, 0.5f, 1.0f, 2.0f, INFINITY, NAN };
		for (float value : clampValues)
			check(sameFloat(es_clamp_unit(value), Old::clampUnit(value)), "es_clamp_unit edge");
		for (int i = 0; i < 5000; ++i)
		{
			const float value = real(10);
			check(sameFloat(es_clamp_unit(value), Old::clampUnit(value)), "es_clamp_unit");
		}

		const uint32_t delays[] = { 0, 1, 2, 100, 1000, 0xFFFFFFFFu };
		for (uint32_t delay : delays)
			for (int a = 0; a < 2; ++a)
				for (int b = 0; b < 2; ++b)
					check(es_video_show_snapshots(a != 0, b != 0, delay) == Old::videoShowSnapshots(a != 0, b != 0, delay),
					    "es_video_show_snapshots");

		const float fades[] = { -1.0f, 0.0f, 0.5f, 1.0f, 2.0f, NAN, INFINITY };
		for (int i = 0; i < 4000; ++i)
		{
			const bool showNoVideo = yes();
			const bool pathEmpty = yes();
			const bool isDelayed = yes();
			const float fade = fades[below(7)];
			const bool showDelay = yes();
			check(es_video_snapshot_visible(showNoVideo, pathEmpty, isDelayed, fade, showDelay) ==
			        Old::videoSnapshotVisible(showNoVideo, pathEmpty, isDelayed, fade, showDelay),
			    "es_video_snapshot_visible");
		}

		for (int mask = 0; mask < 16; ++mask)
		{
			const bool playAudio = (mask & 1) != 0;
			const bool screensaverMode = (mask & 2) != 0;
			const bool videoAudio = (mask & 4) != 0;
			const bool screensaverVideoMute = (mask & 8) != 0;
			check(es_vlc_audio_muted(playAudio, screensaverMode, videoAudio, screensaverVideoMute) ==
			        Old::vlcAudioMuted(playAudio, screensaverMode, videoAudio, screensaverVideoMute),
			    "es_vlc_audio_muted");
		}
		const uint32_t videoSizes[] = { 0, 1, 1920 };
		for (uint32_t width : videoSizes)
			for (uint32_t height : videoSizes)
				for (int mask = 0; mask < 16; ++mask)
				{
					const bool isAudio = (mask & 1) != 0;
					const bool playAudio = (mask & 2) != 0;
					const bool screensaverMode = (mask & 4) != 0;
					const bool videoAudio = (mask & 8) != 0;
					check(es_vlc_audio_fallback(width, height, isAudio, playAudio, screensaverMode, videoAudio) ==
					        Old::vlcAudioFallback(width, height, isAudio, playAudio, screensaverMode, videoAudio),
					    "es_vlc_audio_fallback");
				}

		for (uint32_t delay : delays)
			for (int mask = 0; mask < 8; ++mask)
			{
				const bool hasPlaylist = (mask & 1) != 0;
				const bool showSnapshotDelay = (mask & 2) != 0;
				const bool showSnapshotNoVideo = (mask & 4) != 0;
				check(es_vlc_start_time(hasPlaylist, delay, showSnapshotDelay, showSnapshotNoVideo) ==
				        Old::vlcStartTime(hasPlaylist, delay, showSnapshotDelay, showSnapshotNoVideo),
				    "es_vlc_start_time");
			}

		for (int mask = 0; mask < 16; ++mask)
		{
			const bool isPlaying = (mask & 1) != 0;
			const bool hasVlc = (mask & 2) != 0;
			const bool videoPreviews = (mask & 4) != 0;
			const bool pathEmpty = (mask & 8) != 0;
			check(es_vlc_start_outcome(isPlaying, hasVlc, videoPreviews, pathEmpty) ==
			        Old::vlcStartOutcome(isPlaying, hasVlc, videoPreviews, pathEmpty),
			    "es_vlc_start_outcome");
			check(es_vlc_parse_finished((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0) ==
			        Old::vlcParseFinished((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0),
			    "es_vlc_parse_finished");
			check(es_vlc_should_notify_started((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0) ==
			        Old::vlcShouldNotifyStarted((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0),
			    "es_vlc_should_notify_started");
			check(es_vlc_loop_allowed((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0) ==
			        Old::vlcLoopAllowed((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0, (mask & 8) != 0),
			    "es_vlc_loop_allowed");
			check(es_vlc_plays((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0) ==
			        Old::vlcPlays((mask & 1) != 0, (mask & 2) != 0, (mask & 4) != 0),
			    "es_vlc_plays");
		}
		for (int a = 0; a < 2; ++a)
			for (int b = 0; b < 2; ++b)
				check(es_vlc_update_stops(a != 0, b != 0) == Old::vlcUpdateStops(a != 0, b != 0), "es_vlc_update_stops");
		for (int isPlaying = 0; isPlaying < 2; ++isPlaying)
			for (int hasPlayer = 0; hasPlayer < 2; ++hasPlayer)
				for (int hasMedia = 0; hasMedia < 2; ++hasMedia)
					check(es_vlc_resume_plan(isPlaying != 0, hasPlayer != 0, hasMedia != 0) ==
					        Old::vlcResumePlan(isPlaying != 0, hasPlayer != 0, hasMedia != 0),
					    "es_vlc_resume_plan");

		const int32_t loopCounts[] = { -3, -2, -1, 0, 1, 2, 5, 100 };
		const int32_t currentLoops[] = { -2, -1, 0, 1, 2, 5, 6, 100 };
		for (int32_t loops : loopCounts)
			for (int32_t current : currentLoops)
			{
				const EsVlcLoopStep actual = es_vlc_loop_step(loops, current);
				const Old::VlcLoopStep expected = Old::vlcLoopStep(loops, current);
				check(actual.currentLoop == expected.currentLoop && actual.stop == expected.stop, "es_vlc_loop_step");
			}

		for (int mask = 0; mask < 8; ++mask)
		{
			const bool isPlaying = (mask & 1) != 0;
			const bool isWaiting = (mask & 2) != 0;
			const bool isDelayed = (mask & 4) != 0;
			check(es_vlc_idle(isPlaying, isWaiting, isDelayed) == Old::vlcIdle(isPlaying, isWaiting, isDelayed),
			    "es_vlc_idle");
		}
		for (int mask = 0; mask < 16; ++mask)
		{
			const bool isPlaying = (mask & 1) != 0;
			const bool isWaiting = (mask & 2) != 0;
			const bool isDelayed = (mask & 4) != 0;
			const bool hasMedia = (mask & 8) != 0;
			check(es_vlc_is_paused(isPlaying, isWaiting, isDelayed, hasMedia) ==
			        Old::vlcIsPaused(isPlaying, isWaiting, isDelayed, hasMedia),
			    "es_vlc_is_paused");
		}
		for (int mask = 0; mask < 32; ++mask)
		{
			const bool isPlaying = (mask & 1) != 0;
			const bool isWaiting = (mask & 2) != 0;
			const bool isDelayed = (mask & 4) != 0;
			const bool hasPlayer = (mask & 8) != 0;
			const bool hasMedia = (mask & 16) != 0;
			check(es_vlc_pause_plan(isPlaying, isWaiting, isDelayed, hasPlayer, hasMedia) ==
			        Old::vlcPausePlan(isPlaying, isWaiting, isDelayed, hasPlayer, hasMedia),
			    "es_vlc_pause_plan");
		}
		for (int mask = 0; mask < 8; ++mask)
		{
			const bool hasPlayer = (mask & 1) != 0;
			const bool hasMedia = (mask & 2) != 0;
			const bool hasContext = (mask & 4) != 0;
			check(es_vlc_stop_needed(hasPlayer, hasMedia, hasContext) == Old::vlcStopNeeded(hasPlayer, hasMedia, hasContext),
			    "es_vlc_stop_needed");
		}
		for (uint32_t width : videoSizes)
			for (uint32_t height : videoSizes)
				for (int hasTexture = 0; hasTexture < 2; ++hasTexture)
					check(es_vlc_resize_needed(hasTexture != 0, width, height) ==
					        Old::vlcResizeNeeded(hasTexture != 0, width, height),
					    "es_vlc_resize_needed");

		for (int mask = 0; mask < 32; ++mask)
		{
			const bool plays = (mask & 1) != 0;
			const bool hasTexture = (mask & 2) != 0;
			const bool hasVideoPath = (mask & 4) != 0;
			const bool samePath = (mask & 8) != 0;
			const bool textureLoaded = (mask & 16) != 0;
			check(es_vlc_render_allowed(plays, hasTexture, hasVideoPath, samePath, textureLoaded) ==
			        Old::vlcRenderAllowed(plays, hasTexture, hasVideoPath, samePath, textureLoaded),
			    "es_vlc_render_allowed");
		}

		for (uint32_t delay : delays)
			for (int mask = 0; mask < 4; ++mask)
			{
				const bool isAnimated = (mask & 1) != 0;
				const bool hasScale = (mask & 2) != 0;
				check(es_vlc_has_effect(delay, isAnimated, hasScale) == Old::vlcHasEffect(delay, isAnimated, hasScale),
				    "es_vlc_has_effect");
				check(es_vlc_has_own_opacity(isAnimated, hasScale) == Old::vlcHasOwnOpacity(isAnimated, hasScale),
				    "es_vlc_has_own_opacity");
				check(es_vlc_on_show_pauses_storyboard(isAnimated, delay) == Old::vlcOnShowPausesStoryboard(isAnimated, delay),
				    "es_vlc_on_show_pauses_storyboard");
			}
		for (int effect = 0; effect < 256; ++effect)
			check(es_film_effect_scales(static_cast<uint8_t>(effect)) == Old::filmEffectScales(static_cast<uint8_t>(effect)),
			    "es_film_effect_scales");

		const float radii[] = { -INFINITY, -1.0f, -0.0f, 0.0f, 0.5f, 1.0f, INFINITY, NAN };
		for (float radius : radii)
			for (int shaderSupports = 0; shaderSupports < 2; ++shaderSupports)
				check(es_round_corners_cut(radius, shaderSupports != 0) ==
				        Old::roundCornersCut(radius, shaderSupports != 0),
				    "es_round_corners_cut");

		const float optimizeTargets[][2] = { { 0.0f, 0.0f }, { 0.0f, 500.0f }, { 500.0f, 0.0f }, { 1280.0f, 720.0f },
			{ 1920.0f, 1080.0f }, { -0.0f, -0.0f }, { -10.0f, 20.0f } };
		for (const auto& target : optimizeTargets)
		{
			const float screen[2] = { 1280.0f, 720.0f };
			float expected[2];
			float actual[2];
			Old::vlcOptimizeBounds(screen, target, expected);
			es_vlc_optimize_bounds(screen, target, actual);
			check(samePair(actual, expected), "es_vlc_optimize_bounds edge");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const float screen[2] = { number(2000), number(2000) };
			const float target[2] = { i < 8 ? (i < 4 ? 0.0f : number(2000)) : real(2500), i < 4 ? 0.0f : real(2500) };
			float expected[2];
			float actual[2];
			Old::vlcOptimizeBounds(screen, target, expected);
			es_vlc_optimize_bounds(screen, target, actual);
			check(samePair(actual, expected), "es_vlc_optimize_bounds");
		}
	}

	// ---------------------------------------------------------------------------
	// Status strip and battery

	void testActivityRules()
	{
		const int32_t screens[][2] = { { 0, 0 }, { 1, 1 }, { 320, 240 }, { 640, 480 }, { 1280, 720 }, { 1920, 1080 },
			{ 3840, 2160 }, { -100, 281 }, { 1000, -720 } };
		for (const auto& screen : screens)
			for (int players = -1; players <= 12; ++players)
			{
				const Old::ActivityGeometry expected = Old::activityDefaultGeometry(screen, players);
				const EsActivityGeometry actual = es_activity_default_geometry(screen, players);
				check(sameFloat(actual.spacing, expected.spacing) && samePair(actual.size, expected.size) &&
				        sameFloat(actual.position[0], expected.position[0]) &&
				        sameFloat(actual.position[1], expected.position[1]) &&
				        sameFloat(actual.position[2], expected.position[2]),
				    "es_activity_default_geometry");
			}
		for (int i = 0; i < 2000; ++i)
		{
			const int32_t screen[2] = { below(5000) - 200, below(5000) - 200 };
			const int32_t players = below(20) - 2;
			const Old::ActivityGeometry expected = Old::activityDefaultGeometry(screen, players);
			const EsActivityGeometry actual = es_activity_default_geometry(screen, players);
			check(sameFloat(actual.spacing, expected.spacing) && samePair(actual.size, expected.size) &&
			        sameFloat(actual.position[0], expected.position[0]) &&
			        sameFloat(actual.position[1], expected.position[1]) &&
			        sameFloat(actual.position[2], expected.position[2]),
			    "es_activity_default_geometry random");
		}

		for (int hotkey = 0; hotkey < 2; ++hotkey)
		{
			const Old::ActivityPadStart expected = Old::activityPadPress(hotkey != 0);
			const EsActivityPadStart actual = es_activity_pad_press(hotkey != 0);
			check(actual.keyState == expected.keyState && actual.timeout == expected.timeout, "es_activity_pad_press");
		}

		const int32_t keyStates[] = { -1, 0, 1, 2, 7 };
		const int32_t timeouts[] = { -100, -1, 0, 1, 50, 150 };
		const int32_t deltas[] = { -50, -1, 0, 1, 30, 150, 300 };
		for (int32_t keyState : keyStates)
			for (int32_t timeout : timeouts)
				for (int32_t delta : deltas)
				{
					const EsActivityPadTick actual = es_activity_pad_tick(keyState, timeout, delta);
					const Old::ActivityPadTick expected = Old::activityPadTick(keyState, timeout, delta);
					check(actual.keyState == expected.keyState && actual.timeout == expected.timeout, "es_activity_pad_tick");
				}
		for (int alignment = 0; alignment < 256; ++alignment)
			check(es_activity_side(static_cast<uint8_t>(alignment)) == Old::activitySide(static_cast<uint8_t>(alignment)),
			    "es_activity_side");

		const float heights[] = { -100.0f, -0.0f, 0.0f, 0.5f, 12.0f, 100.0f, NAN, INFINITY };
		for (float height : heights)
			for (int small = 0; small < 2; ++small)
				check(sameFloat(es_activity_font_size(height, small != 0), Old::activityFontSize(height, small != 0)),
				    "es_activity_font_size");
		for (int i = 0; i < 5000; ++i)
		{
			const float height = real(200);
			const bool small = yes();
			check(sameFloat(es_activity_font_size(height, small), Old::activityFontSize(height, small)),
			    "es_activity_font_size random");
		}
	}

	struct ActivityCase
	{
		EsActivityItemsInput input = {};
		std::vector<EsActivityPadInput> pads;
		std::vector<EsActivityGunInput> guns;
		std::string showBattery;
	};

	void fillActivityInput(ActivityCase& c)
	{
		c.showBattery = below(5) == 0 ? "text" : (below(4) == 0 ? "percentage" : randomText());
		c.input.view = static_cast<uint32_t>(below(16));
		c.input.showControllerActivity = yes();
		c.input.showControllerBattery = yes();
		c.input.showNetwork = yes();
		c.input.networkConnected = yes();
		c.input.planeModeEnabled = yes();
		c.input.hasPlaneModeImage = yes();
		c.input.hasNetworkImage = yes();
		c.input.batteryHas = yes();
		c.input.batteryLevel = below(5) == 0 ? -1 : below(130) - 10;
		c.input.hasBatteryImage = yes();
		c.input.showBattery = Utils::RustText::view(c.showBattery);
		c.pads.resize(static_cast<size_t>(below(9)));
		for (EsActivityPadInput& pad : c.pads)
		{
			pad.present = yes();
			pad.batteryLevel = below(4) == 0 ? -1 : below(120);
			pad.isWheel = yes();
			pad.keyState = below(4) == 0 ? below(5) : below(3);
		}
		c.guns.resize(static_cast<size_t>(below(5)));
		for (EsActivityGunInput& gun : c.guns)
		{
			gun.isMouse = yes();
			gun.isDown = yes();
		}
		c.input.pads = c.pads.empty() ? nullptr : c.pads.data();
		c.input.padCount = c.pads.size();
		c.input.guns = c.guns.empty() ? nullptr : c.guns.data();
		c.input.gunCount = c.guns.size();
	}

	void testActivityItems()
	{
		for (int test = 0; test < 10000; ++test)
		{
			ActivityCase c;
			fillActivityInput(c);
			std::vector<EsActivityItemChoice> actual;
			es_activity_items(&c.input, &actual, [](void* out, const EsActivityItemChoice* item)
			    { static_cast<std::vector<EsActivityItemChoice>*>(out)->push_back(*item); });
			const std::vector<Old::ActivityChoice> expected = Old::activityItems(c.input);
			check(actual.size() == expected.size(), "es_activity_items count");
			for (size_t i = 0; i < actual.size() && i < expected.size(); ++i)
			{
				check(actual[i].picture == expected[i].picture && actual[i].color == expected[i].color &&
				        actual[i].shape == expected[i].shape && actual[i].textKind == expected[i].textKind &&
				        actual[i].textValue == expected[i].textValue,
				    "es_activity_items value");
			}
			bool anyText = false;
			for (const Old::ActivityChoice& item : expected)
				anyText = anyText || item.textKind != 0;
			check(es_activity_has_text(&c.input) == anyText, "es_activity_has_text");
		}
		// A few fixed shapes of the input, with and without lists.
		{
			EsActivityItemsInput input = {};
			input.view = 1 | 2 | 4 | 8;
			input.showControllerActivity = true;
			input.showControllerBattery = true;
			input.showNetwork = true;
			input.networkConnected = true;
			input.planeModeEnabled = true;
			input.hasPlaneModeImage = true;
			input.hasNetworkImage = true;
			input.batteryHas = true;
			input.batteryLevel = -1;
			input.hasBatteryImage = true;
			const std::string show = "text";
			input.showBattery = Utils::RustText::view(show);
			std::vector<EsActivityItemChoice> actual;
			es_activity_items(&input, &actual, [](void* out, const EsActivityItemChoice* item)
			    { static_cast<std::vector<EsActivityItemChoice>*>(out)->push_back(*item); });
			const auto expected = Old::activityItems(input);
			check(actual.size() == expected.size() && actual[0].picture == 3 && actual[1].picture == 5, "es_activity_items fixed");
			check(es_activity_has_text(&input), "es_activity_has_text battery text");
			es_activity_items(&input, &actual, nullptr);
		}
	}

	void setupActivityComponent(EsComponent* component, float width, float height, float positionX, float positionY, bool visible)
	{
		component->place.size[0] = width;
		component->place.size[1] = height;
		component->place.position[0] = positionX;
		component->place.position[1] = positionY;
		component->place.origin[0] = 0.0f;
		component->place.origin[1] = 0.0f;
		component->place.scale = 1.0f;
		component->place.opacity = 255;
		component->place.isVisible = visible;
		component->ambientOpacity = 255;
		component->isMoved = true;
	}

	void renderActivity(EsComponent* component, WidgetRecorder& recorder, float x, float y)
	{
		TestFonts::recorder() = &recorder;
		recorder.render(component, x, y);
		TestFonts::recorder() = nullptr;
	}

	void testActivityApply(const TestTextures& textures)
	{
		std::vector<std::unique_ptr<TestTexture>> owned;
		for (int i = 0; i < 6; ++i)
		{
			// Six distinct pictures, some null entries are also tested below.
			owned.push_back(std::make_unique<TestTexture>(textures, (i * 7) % TestTextures::SIZES, i % 2 == 0, i % 3 == 0));
		}
		EsFont* const font = TestFonts::open(16);
		for (int test = 0; test < 300; ++test)
		{
			ActivityCase c;
			fillActivityInput(c);
			const std::vector<Old::ActivityChoice> oldItems = Old::activityItems(c.input);
			bool anyText = false;
			for (const Old::ActivityChoice& item : oldItems)
				anyText = anyText || item.textKind != 0;

			const float width = 20.0f + number(600);
			const float height = 5.0f + number(100);
			const float positionX = real(100);
			const float positionY = real(100);
			const bool visible = below(10) != 0;
			const float parentX = real(100);
			const float parentY = real(100);
			const float spacing = number(16);
			const uint8_t side = static_cast<uint8_t>(below(3));
			const bool debugImage = below(5) == 0;
			const uint32_t colorShift = color();
			const uint32_t colors[3] = { colorShift, color(), color() };
			const EsTexture* pictures[6];
			for (int i = 0; i < 6; ++i)
				pictures[i] = below(5) == 0 ? nullptr : owned[static_cast<size_t>(i)]->now;

			ComponentState applied;
			ComponentState expected;
			es_activity_init(applied.get());
			es_activity_init(expected.get());
			setupActivityComponent(applied.get(), width, height, positionX, positionY, visible);
			setupActivityComponent(expected.get(), width, height, positionX, positionY, visible);

			std::vector<std::string> texts;
			texts.reserve(oldItems.size());
			std::vector<EsActivityItem> items;
			items.reserve(oldItems.size());
			for (const Old::ActivityChoice& item : oldItems)
			{
				texts.push_back(Old::activityItemText(item.textKind, item.textValue));
				const std::string& text = texts.back();
				items.push_back({ item.picture < 6 ? pictures[item.picture] : nullptr, item.color < 3 ? colors[item.color] : 0,
				    item.shape, Utils::RustText::view(text) });
			}
			// reserve() took all the text addresses, as texts.size() is the count of old items.
			EsActivitySetup setup = { spacing, colorShift, side, debugImage };
			es_activity_apply(applied.get(), anyText ? font : nullptr, spacing, colorShift, side, debugImage, &c.input, pictures, colors);
			es_activity_set(expected.get(), anyText ? font : nullptr, &setup, { items.data(), items.size() });

			WidgetRecorder before;
			WidgetRecorder after;
			const bool onScreen = below(8) != 0;
			const bool hasTexture = below(3) != 0;
			before.isOnScreen = after.isOnScreen = onScreen;
			before.hasTexture = after.hasTexture = hasTexture;
			renderActivity(applied.get(), before, parentX, parentY);
			renderActivity(expected.get(), after, parentX, parentY);
			check(before.drawings == after.drawings, "es_activity_apply drawing");
			check(before.textures.size() == after.textures.size(), "es_activity_apply pictures");
			check(before.bindings == after.bindings, "es_activity_apply bindings");
		}
		es_font_close(font);
	}

	void testBatteryAndFrame()
	{
		const float screens[][2] = { { 0.0f, 0.0f }, { 320.0f, 240.0f }, { 640.0f, 480.0f }, { 1280.0f, 720.0f },
			{ 1920.0f, 1080.0f }, { 3840.0f, 2160.0f } };
		for (const auto& screen : screens)
			for (int small = 0; small < 2; ++small)
			{
				const Old::BatteryPlace expected = Old::batteryIndicatorPlace(screen, small != 0);
				const EsBatteryIndicatorPlace actual = es_battery_indicator_place(screen, small != 0);
				check(samePair(actual.position, expected.position) && samePair(actual.size, expected.size),
				    "es_battery_indicator_place");
			}
		for (int i = 0; i < 3000; ++i)
		{
			const float screen[2] = { static_cast<float>(below(5000)), static_cast<float>(below(5000)) };
			const bool small = yes();
			const Old::BatteryPlace expected = Old::batteryIndicatorPlace(screen, small);
			const EsBatteryIndicatorPlace actual = es_battery_indicator_place(screen, small);
			check(samePair(actual.position, expected.position) && samePair(actual.size, expected.size),
			    "es_battery_indicator_place random");
		}

		const int32_t levels[][2] = { { 0, 0 }, { 50, 50 }, { 50, 60 }, { -1, 0 }, { 100, 99 }, { 5, -1 } };
		for (int hasBatteryView = 0; hasBatteryView < 2; ++hasBatteryView)
			for (int oldHas = 0; oldHas < 2; ++oldHas)
				for (int oldCharging = 0; oldCharging < 2; ++oldCharging)
					for (int newHas = 0; newHas < 2; ++newHas)
						for (int newCharging = 0; newCharging < 2; ++newCharging)
							for (const auto& level : levels)
							{
								const Old::BatteryChangePlan expected = Old::batteryChangePlan(hasBatteryView != 0,
								    oldHas != 0, oldCharging != 0, level[0], newHas != 0, newCharging != 0, level[1]);
								const EsBatteryChangePlan actual = es_battery_change_plan(hasBatteryView != 0,
								    oldHas != 0, oldCharging != 0, level[0], newHas != 0, newCharging != 0, level[1]);
								check(actual.apply == expected.apply && actual.clearBattery == expected.clearBattery &&
								        actual.resetFont == expected.resetFont && actual.resetPicture == expected.resetPicture,
								    "es_battery_change_plan");
							}

		const int32_t rects[][4] = { { 100, 50, 200, 100 }, { 10, 10, 20, 20 }, { 1000, 600, 1000, 1000 },
			{ -100, -100, 50, 50 }, { 0, 0, 0, 0 }, { 1270, 710, 20, 20 } };
		const float corners[][2] = { { 16.0f, 16.0f }, { 30.0f, 10.0f }, { 0.0f, 0.0f }, { -10.5f, 20.25f } };
		const int32_t screenSizes[][2] = { { 1280, 720 }, { 1920, 1080 }, { 1, 1 } };
		for (const auto& rect : rects)
			for (const auto& corner : corners)
				for (const auto& screen : screenSizes)
				{
					const Old::FrameBehindPlan expected = Old::frameBehindPlan(rect, corner, screen);
					const EsFrameBehindPlan actual = es_frame_behind_plan(rect, corner, screen);
					check(sameFloat(actual.left, expected.left) && sameFloat(actual.top, expected.top) &&
					        sameFloat(actual.width, expected.width) && sameFloat(actual.height, expected.height) &&
					        actual.x == expected.x && actual.y == expected.y && actual.w == expected.w && actual.h == expected.h &&
					        actual.clipLeft == expected.clipLeft && actual.clipTop == expected.clipTop &&
					        actual.clipWidth == expected.clipWidth && actual.clipHeight == expected.clipHeight,
					    "es_frame_behind_plan");
				}
		for (int i = 0; i < 10000; ++i)
		{
			const int32_t rect[4] = { below(2000) - 300, below(2000) - 300, below(2000) - 300, below(2000) - 300 };
			const float corner[2] = { real(100), real(100) };
			const int32_t screen[2] = { below(2500) - 100, below(2500) - 100 };
			const Old::FrameBehindPlan expected = Old::frameBehindPlan(rect, corner, screen);
			const EsFrameBehindPlan actual = es_frame_behind_plan(rect, corner, screen);
			check(sameFloat(actual.left, expected.left) && sameFloat(actual.top, expected.top) &&
			        sameFloat(actual.width, expected.width) && sameFloat(actual.height, expected.height) &&
			        actual.x == expected.x && actual.y == expected.y && actual.w == expected.w && actual.h == expected.h &&
			        actual.clipLeft == expected.clipLeft && actual.clipTop == expected.clipTop &&
			        actual.clipWidth == expected.clipWidth && actual.clipHeight == expected.clipHeight,
			    "es_frame_behind_plan random");
		}
		for (int kept = 0; kept < 2; ++kept)
			for (int animated = 0; animated < 2; ++animated)
				check(es_frame_behind_forgets(kept != 0, animated != 0) == Old::frameBehindForgets(kept != 0, animated != 0),
				    "es_frame_behind_forgets");

		const float paddingEdges[] = { -2.0f, -1.0f, -0.999f, -0.0f, 0.0f, 0.5f, 0.999f, 1.0f, 2.0f, NAN, INFINITY };
		for (int i = 0; i < 3000; ++i)
		{
			float padding[4] = { paddingEdges[below(11)], paddingEdges[below(11)], paddingEdges[below(11)],
				paddingEdges[below(11)] };
			if (yes())
				padding[below(4)] = real(10);
			check(es_nine_patch_padding_scales(padding) == Old::ninePatchPaddingScales(padding), "es_nine_patch_padding_scales");
		}

		for (int i = 0; i < 3000; ++i)
		{
			const float screen[2] = { real(2000), real(2000) };
			const float size[2] = { real(500), real(500) };
			float expected[2];
			float actual[2];
			Old::asyncNotificationPosition(screen, size, expected);
			es_async_notification_position(screen, size, actual);
			check(samePair(actual, expected), "es_async_notification_position");
			float expectedVolume[2];
			float actualVolume[2];
			Old::volumeInfoPosition(screen, expectedVolume);
			es_volume_info_position(screen, actualVolume);
			check(samePair(actualVolume, expectedVolume), "es_volume_info_position");
		}
	}

	// ---------------------------------------------------------------------------
	// Small rules of the other components

	void testSmallRules()
	{
		for (int mask = 0; mask < 8; ++mask)
		{
			const bool isOn = (mask & 1) != 0;
			const bool hasAuto = (mask & 2) != 0;
			const bool isAuto = (mask & 4) != 0;
			check(es_switch_text_value(isOn, hasAuto, isAuto) == Old::switchTextValue(isOn, hasAuto, isAuto),
			    "es_switch_text_value");
			check(es_switch_say_choice(isOn, hasAuto, isAuto) == Old::switchSayChoice(isOn, hasAuto, isAuto),
			    "es_switch_say_choice");
		}

		const auto& pool = textPool();
		for (const std::string& value : pool)
			for (int hasAuto = 0; hasAuto < 2; ++hasAuto)
				for (int initialOn = 0; initialOn < 2; ++initialOn)
				{
					const EsSwitchSetValue parsed = es_switch_set_value(hasAuto != 0, Utils::RustText::view(value));
					Old::SwitchState oldState = { false, initialOn != 0 };
					oldState = Old::switchSetValue(oldState, hasAuto != 0, value);
					Old::SwitchState newState = { false, initialOn != 0 };
					newState.isAuto = parsed.isAuto;
					if (parsed.updateOn)
						newState.isOn = parsed.isOn;
					check(newState.isAuto == oldState.isAuto && newState.isOn == oldState.isOn, "es_switch_set_value");
					check(parsed.updateOn == !parsed.isAuto, "es_switch_set_value update flag");
				}
		for (int i = 0; i < 2000; ++i)
		{
			const std::string value = randomText();
			const bool hasAuto = yes();
			const bool initialOn = yes();
			const EsSwitchSetValue parsed = es_switch_set_value(hasAuto, Utils::RustText::view(value));
			const Old::SwitchState oldState = Old::switchSetValue({ false, initialOn }, hasAuto, value);
			Old::SwitchState newState = { parsed.isAuto, initialOn };
			if (parsed.updateOn)
				newState.isOn = parsed.isOn;
			check(newState.isAuto == oldState.isAuto && newState.isOn == oldState.isOn,
			    "es_switch_set_value random");
		}

		for (int mask = 0; mask < 4; ++mask)
		{
			const bool enabled = (mask & 1) != 0;
			const bool hasFunction = (mask & 2) != 0;
			check(es_button_press_allowed(enabled, hasFunction) == Old::buttonPressAllowed(enabled, hasFunction),
			    "es_button_press_allowed");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const float screenWidth = real(4000);
			const bool small = yes();
			check(sameFloat(es_slider_width(screenWidth, small), Old::sliderWidth(screenWidth, small)), "es_slider_width");
		}

		for (const std::string& path : pool)
		{
			check(es_image_is_template_path(Utils::RustText::view(path)) == Old::imageIsTemplatePath(path),
			    "es_image_is_template_path");
			check(es_image_playlist_kind(Utils::RustText::view(path)) == Old::imagePlaylistKind(path),
			    "es_image_playlist_kind");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string path = randomText();
			check(es_image_is_template_path(Utils::RustText::view(path)) == Old::imageIsTemplatePath(path),
			    "es_image_is_template_path random");
			check(es_image_playlist_kind(Utils::RustText::view(path)) == Old::imagePlaylistKind(path),
			    "es_image_playlist_kind random");
		}

		for (int mask = 0; mask < 64; ++mask)
		{
			const bool pathEmpty = (mask & 1) != 0;
			const bool checkFileExists = (mask & 2) != 0;
			const bool pathExists = (mask & 4) != 0;
			const bool defaultNonEmpty = (mask & 8) != 0;
			const bool defaultExists = (mask & 16) != 0;
			const bool playlistHasCache = (mask & 32) != 0;
			check(es_image_load_choice(pathEmpty, checkFileExists, pathExists, defaultNonEmpty, defaultExists,
			          playlistHasCache) ==
			        Old::imageLoadChoice(pathEmpty, checkFileExists, pathExists, defaultNonEmpty, defaultExists,
			            playlistHasCache),
			    "es_image_load_choice");
		}

		const std::string pathPool[] = { "", "/good.png", "/missing.png", "/default.png", ":/mp3.jpg",
			std::string("\xFF\xFE.png", 6), std::string("a\0b", 3), std::string("p\0q", 3) };
		for (int test = 0; test < 8000; ++test)
		{
			const std::string path = pathPool[below(static_cast<int>(sizeof(pathPool) / sizeof(pathPool[0])))];
			const std::string defaultPath = pathPool[below(static_cast<int>(sizeof(pathPool) / sizeof(pathPool[0])))];
			const bool checkFileExists = yes();
			const bool playlistHasCache = yes();
			std::set<std::string> existing;
			for (const std::string& candidate : pathPool)
				if (below(2) == 0)
					existing.insert(candidate);

			std::vector<std::string> oldCalls;
			Old::ExistsLog oldLog = { &existing, &oldCalls };
			const uint8_t expected = Old::imageLoadFileChoice(path, checkFileExists, defaultPath, playlistHasCache, oldLog);

			std::vector<std::string> newCalls;
			Old::ExistsLog newLog = { &existing, &newCalls };
			const uint8_t actual = es_image_load_file_choice(Utils::RustText::view(path), checkFileExists,
			    Utils::RustText::view(defaultPath), playlistHasCache, &newLog, Old::cFileExists);
			check(actual == expected, "es_image_load_file_choice");
			check(newCalls == oldCalls, "es_image_load_file_choice calls");
		}
		// The empty path never calls the callback for itself, and a present default is tried once.
		{
			std::set<std::string> existing = { "/default.png" };
			std::vector<std::string> calls;
			Old::ExistsLog log = { &existing, &calls };
			const std::string emptyPath;
			const std::string defaultPath = "/default.png";
			const uint8_t actual = es_image_load_file_choice(Utils::RustText::view(emptyPath), true,
			    Utils::RustText::view(defaultPath), false, &log, Old::cFileExists);
			check(actual == 1 && calls == std::vector<std::string>{ "/default.png" }, "es_image_load_file_choice empty path");
		}

		for (int mask = 0; mask < 8; ++mask)
		{
			const bool isLoadedFirst = (mask & 1) != 0;
			const bool dynamic = (mask & 2) != 0;
			const bool fades = (mask & 4) != 0;
			check(es_image_can_wait(isLoadedFirst, dynamic, fades) == Old::imageCanWait(isLoadedFirst, dynamic, fades),
			    "es_image_can_wait");
		}

		for (const std::string& oldDefault : pool)
			for (const std::string& newPath : pool)
				for (int pathEmpty = 0; pathEmpty < 2; ++pathEmpty)
					for (int exists = 0; exists < 2; ++exists)
						check(es_image_default_path_shown(Utils::RustText::view(oldDefault), Utils::RustText::view(newPath),
						          pathEmpty != 0, exists != 0) ==
						        Old::imageDefaultPathShown(oldDefault, newPath, pathEmpty != 0, exists != 0),
						    "es_image_default_path_shown");
		for (int i = 0; i < 3000; ++i)
		{
			const std::string oldDefault = randomText();
			const std::string newPath = randomText();
			const bool pathEmpty = yes();
			const bool exists = yes();
			check(es_image_default_path_shown(Utils::RustText::view(oldDefault), Utils::RustText::view(newPath),
			          pathEmpty, exists) == Old::imageDefaultPathShown(oldDefault, newPath, pathEmpty, exists),
			    "es_image_default_path_shown random");
		}

		for (int i = 0; i < 10000; ++i)
		{
			const float timer = i < 233 ? 0.0f : real(500);
			const int32_t delta = below(201) - 50;
			const int32_t delay = below(5) == 0 ? 0 : below(300) - 20;
			const Old::PlaylistTick expected = Old::playlistTick(timer, delta, delay);
			const EsPlaylistTick actual = es_playlist_tick(timer, delta, delay);
			check(actual.advance == expected.advance && sameFloat(actual.timer, expected.timer), "es_playlist_tick");
		}
		{
			const Old::PlaylistTick expected = Old::playlistTick(80.0f, 20, 100);
			const EsPlaylistTick actual = es_playlist_tick(80.0f, 20, 100);
			check(actual.advance == expected.advance && sameFloat(actual.timer, expected.timer), "es_playlist_tick threshold");
		}
	}

	// ---------------------------------------------------------------------------
	// Texts, images and help

	void testTexts()
	{
		for (int alignment = 0; alignment < 256; ++alignment)
		{
			check(es_text_horizontal_side(static_cast<uint8_t>(alignment)) ==
			        Old::textHorizontalSide(static_cast<uint8_t>(alignment)),
			    "es_text_horizontal_side");
			check(es_text_vertical_side(static_cast<uint8_t>(alignment)) ==
			        Old::textVerticalSide(static_cast<uint8_t>(alignment)),
			    "es_text_vertical_side");
		}

		const auto& pool = textPool();
		for (const std::string& value : pool)
		{
			const EsText text = Utils::RustText::view(value);
			check(es_text_auto_scroll_mode(text) == Old::textAutoScrollMode(value), "es_text_auto_scroll_mode");
			check(es_text_multi_line_mode(text) == Old::textMultiLineMode(value), "es_text_multi_line_mode");
			check(es_text_single_line_length(text, false) == Old::textSingleLineLength(value, false),
			    "es_text_single_line_length false");
			check(es_text_single_line_length(text, true) == Old::textSingleLineLength(value, true),
			    "es_text_single_line_length true");
		}
		for (int i = 0; i < 4000; ++i)
		{
			const std::string value = randomText();
			const EsText text = Utils::RustText::view(value);
			check(es_text_auto_scroll_mode(text) == Old::textAutoScrollMode(value), "es_text_auto_scroll_mode random");
			check(es_text_multi_line_mode(text) == Old::textMultiLineMode(value), "es_text_multi_line_mode random");
			const bool singleLine = yes();
			check(es_text_single_line_length(text, singleLine) == Old::textSingleLineLength(value, singleLine),
			    "es_text_single_line_length random");

			const std::string path = randomText();
			const std::string currentPath = randomText();
			const std::string defaultPath = randomText();
			const int32_t size = below(5) == 0 ? below(3) - 1 : 1 + below(100);
			const int32_t currentSize = below(100);
			const int32_t mediumSize = below(100);
			const bool hasFont = yes();
			const auto expected = Old::textFontChoice(path, size, hasFont, currentSize, currentPath, defaultPath, mediumSize);
			int32_t actualSize = -1;
			std::string actualPath;
			es_text_font_choice(Utils::RustText::view(path), size, hasFont, currentSize,
			    Utils::RustText::view(currentPath), Utils::RustText::view(defaultPath), mediumSize, &actualSize,
			    &actualPath, appendString);
			check(actualSize == expected.first && actualPath == expected.second, "es_text_font_choice");
		}

		for (const std::string& value : pool)
		{
			check(es_align_horizontal_from_theme(Utils::RustText::view(value)) == Old::alignHorizontalFromTheme(value),
			    "es_align_horizontal_from_theme");
			check(es_align_vertical_from_theme(Utils::RustText::view(value)) == Old::alignVerticalFromTheme(value),
			    "es_align_vertical_from_theme");
		}
		for (int i = 0; i < 3000; ++i)
		{
			const std::string value = randomText();
			check(es_align_horizontal_from_theme(Utils::RustText::view(value)) == Old::alignHorizontalFromTheme(value),
			    "es_align_horizontal_from_theme random");
			check(es_align_vertical_from_theme(Utils::RustText::view(value)) == Old::alignVerticalFromTheme(value),
			    "es_align_vertical_from_theme random");
		}

		const float fontHeights[] = { -10.0f, 0.0f, 1.0f, 20.0f, 40.0f, 700.0f, NAN, INFINITY };
		for (int i = 0; i < 20000; ++i)
		{
			const int32_t rect[4] = { below(100) - 30, below(1000) - 100, below(1000) - 200, below(1000) - 200 };
			const bool hasFont = yes();
			const float fontHeight = fontHeights[below(8)];
			const int32_t screenHeight = below(1400) - 100;
			const float positionY = real(800);
			int32_t expected[4];
			Old::helpHitArea(rect, hasFont, fontHeight, screenHeight, positionY, expected);
			int32_t actual[4];
			es_help_hit_area(rect, hasFont, fontHeight, screenHeight, positionY, actual);
			check(std::equal(actual, actual + 4, expected), "es_help_hit_area");
		}
	}
}   // namespace

int main()
{
	testCarousel();
	testTiles();
	testGrids();
	testGridTileMedia();
	testVideos();
	testActivityRules();
	testActivityItems();
	{
		const TestTextures textures;
		testActivityApply(textures);
	}
	testBatteryAndFrame();
	testSmallRules();
	testTexts();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
