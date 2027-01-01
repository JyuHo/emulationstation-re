// Compares the rules of the splash screen, now in Rust, with the C++ code they replaced. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust_splash.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20270101);   // always the same data, so a failure can be reproduced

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

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) || std::isnan(b))
			return std::isnan(a) && std::isnan(b);
		return a == b && std::signbit(a) == std::signbit(b);
	}

	// The pre-change code of Splash.cpp, SplashProgress.cpp, SplashRender.cpp and SplashBindings.cpp.
	namespace OldSplash
	{
		struct Defaults
		{
			uint32_t backgroundColor;
			float roundCorners;
			float percent;
		};

		Defaults defaults()
		{
			Defaults result = {};
			result.backgroundColor = 0x000000FF;
			result.roundCorners = 0.01;
			result.percent = -1;
			return result;
		}

		std::string themeResourceName(bool fullScreenBackGround)
		{
			return fullScreenBackGround ? ":/splash.xml" : ":/gamesplash.xml";
		}

		std::string themeSetFile(bool fullScreenBackGround, const std::string& themeSetPath)
		{
			return themeSetPath + (fullScreenBackGround ? "/splash.xml" : "/gamesplash.xml");
		}

		struct ThemeChoice
		{
			bool useThemeSetFile;
			bool loadTheme;
			bool oldLayout;
		};

		ThemeChoice themeChoice(bool themeSetFound, bool themeSetFileExists, bool defaultFileExists, bool oldByDefault)
		{
			const bool useThemeSetFile = themeSetFound && themeSetFileExists;
			const bool selectedExists = useThemeSetFile ? true : defaultFileExists;
			bool oldLayout = oldByDefault;
			if (selectedExists)
				oldLayout = false;
			return { useThemeSetFile, selectedExists, oldLayout };
		}

		bool backgroundPathUsable(bool hasPath, const std::string& tmp, bool fileExists)
		{
			if (!hasPath)
				return false;
			return fileExists || tmp.find("{game:") != std::string::npos || tmp.find("{system:") != std::string::npos || tmp.find("{binding:") != std::string::npos;
		}

		struct Layout
		{
			float originX;
			float originY;
			float positionX;
			float positionY;
			bool hasMaxSize;
			float maxWidth;
			float maxHeight;
			bool hasMinSize;
			float minWidth;
			float minHeight;
			bool hasRoundCorners;
			float roundCorners;
			bool linearSmooth;
			bool applyTheme;
		};

		Layout layout(bool fullScreenBackGround, bool useOldSplashLayout, bool hasThemeBackground, bool hasLinearSmoothProperty, bool linearSmoothProperty,
		    int screenWidth, int screenHeight)
		{
			Layout result = {};
			bool linearSmooth = false;
			if (hasThemeBackground && hasLinearSmoothProperty)
				linearSmooth = linearSmoothProperty;

			result.originX = 0.5;
			result.originY = 0.5;
			result.applyTheme = hasThemeBackground;

			if (fullScreenBackGround && !useOldSplashLayout)
			{
				result.positionX = screenWidth / 2;
				result.positionY = screenHeight / 2;
				if (hasThemeBackground)
				{
					result.hasMaxSize = true;
					result.maxWidth = screenWidth;
					result.maxHeight = screenHeight;
				}
				else
				{
					result.hasMinSize = true;
					result.minWidth = screenWidth;
					result.minHeight = screenHeight;
					linearSmooth = true;
				}
			}
			else
			{
				result.positionX = screenWidth * 0.5f;
				result.positionY = screenHeight * 0.42f;
				result.hasMaxSize = true;
				result.hasRoundCorners = true;
				result.roundCorners = 0.02;
				if (useOldSplashLayout)
				{
					result.maxWidth = screenWidth * 0.80f;
					result.maxHeight = screenHeight * 0.60f;
				}
				else
				{
					result.maxWidth = screenWidth * 0.71f;
					result.maxHeight = screenHeight * 0.55f;
				}
			}
			result.linearSmooth = linearSmooth;
			return result;
		}

		struct Label
		{
			uint32_t color;
			float positionX;
			float positionY;
			float width;
			bool applyTheme;
			bool applyGlow;
			uint32_t glowColor;
			uint32_t glowSize;
			float glowOffsetX;
			float glowOffsetY;
		};

		Label label(bool useOldSplashLayout, bool fullScreenBackGround, bool hasThemeLabel, int screenWidth, int screenHeight)
		{
			Label result = {};
			result.color = useOldSplashLayout ? 0xFFFFFFD0 : 0xFFFFFFFF;
			result.positionX = 0;
			result.positionY = fullScreenBackGround ? screenHeight * 0.78f : screenHeight * 0.835f;
			result.width = screenWidth;
			if (hasThemeLabel)
				result.applyTheme = true;
			else if (fullScreenBackGround)
			{
				result.applyGlow = true;
				result.glowColor = 0x00000020;
				result.glowSize = 2;
				result.glowOffsetX = 1;
				result.glowOffsetY = 1;
			}
			return result;
		}

		struct Progress
		{
			float width;
			float height;
			float x;
			float y;
			uint32_t inactiveShift;
			uint32_t inactiveShiftEnd;
			bool inactiveGradientHorizontal;
			uint32_t activeShift;
			uint32_t activeShiftEnd;
			bool activeGradientHorizontal;
			float barRoundCorners;
			bool applyTheme;
			bool applyActiveTheme;
		};

		Progress progress(int screenWidth, int screenHeight, bool useOldSplashLayout, bool hasThemeProgressbar, bool hasThemeActive)
		{
			float baseHeight = 0.036f;
			float w = screenWidth / 2.0f;
			float h = screenHeight * baseHeight;
			float x = screenWidth / 2.0f - w / 2.0f;
			float y = screenHeight - (screenHeight * 3 * baseHeight);

			Progress result = {};
			result.width = w;
			result.height = h;
			result.x = x;
			result.y = y;
			result.inactiveShift = 0x6060607F;
			result.inactiveShiftEnd = 0x9090907F;
			result.inactiveGradientHorizontal = true;
			if (useOldSplashLayout)
			{
				result.activeShift = 0x006C9EFF;
				result.activeShiftEnd = 0x003E5CFF;
			}
			else
			{
				result.activeShift = 0xDF1010FF;
				result.activeShiftEnd = 0x4F0000FF;
			}
			result.activeGradientHorizontal = true;
			result.barRoundCorners = 0;
			result.applyTheme = hasThemeProgressbar;
			result.applyActiveTheme = hasThemeActive;
			return result;
		}

		struct Render
		{
			bool skip;
			uint8_t alpha;
			uint32_t background;
			bool showProgress;
			float progressWidth;
			float progressHeight;
			float radius;
			bool stencil;
			bool drawText;
			bool swap;
		};

		Render render(float opacity, uint32_t backgroundColor, float percent, float roundCorners, float progressWidth, float progressHeight, bool hasText, bool swapBuffers)
		{
			Render result = {};
			if (opacity == 0)
			{
				result.skip = true;
				return result;
			}

			unsigned char alpha = (unsigned char)(opacity * 255);
			result.alpha = alpha;
			result.background = (backgroundColor & 0xFFFFFF00) | alpha;
			if (percent >= 0)
			{
				result.showProgress = true;
				result.progressWidth = progressWidth * percent;
				result.progressHeight = progressHeight;
				float largest = progressWidth > progressHeight ? progressWidth : progressHeight;
				result.radius = largest * roundCorners;
				result.stencil = result.radius > 1;
			}
			result.drawText = hasText;
			result.swap = swapBuffers;
			return result;
		}

		enum Bucket : uint8_t
		{
			BelowFive,
			FiveToTen,
			TenAndMore,
			Never
		};

		Bucket bucket(float zIndex)
		{
			if (zIndex < 5)
				return BelowFive;
			if (zIndex >= 5 && zIndex < 10)
				return FiveToTen;
			if (zIndex >= 10)
				return TenAndMore;
			return Never;
		}
	}   // namespace OldSplash

	bool sameLayout(const OldSplash::Layout& old, const EsSplashLayout& now)
	{
		return sameFloat(old.originX, now.originX) && sameFloat(old.originY, now.originY) && sameFloat(old.positionX, now.positionX) && sameFloat(old.positionY, now.positionY) && old.hasMaxSize == now.hasMaxSize && sameFloat(old.maxWidth, now.maxWidth) && sameFloat(old.maxHeight, now.maxHeight) && old.hasMinSize == now.hasMinSize && sameFloat(old.minWidth, now.minWidth) && sameFloat(old.minHeight, now.minHeight) && old.hasRoundCorners == now.hasRoundCorners && sameFloat(old.roundCorners, now.roundCorners) && old.linearSmooth == now.linearSmooth && old.applyTheme == now.applyTheme;
	}

	bool sameLabel(const OldSplash::Label& old, const EsSplashLabel& now)
	{
		return old.color == now.color && sameFloat(old.positionX, now.positionX) && sameFloat(old.positionY, now.positionY) && sameFloat(old.width, now.width) && old.applyTheme == now.applyTheme && old.applyGlow == now.applyGlow && old.glowColor == now.glowColor && old.glowSize == now.glowSize && sameFloat(old.glowOffsetX, now.glowOffsetX) && sameFloat(old.glowOffsetY, now.glowOffsetY);
	}

	bool sameProgress(const OldSplash::Progress& old, const EsSplashProgress& now)
	{
		return sameFloat(old.width, now.width) && sameFloat(old.height, now.height) && sameFloat(old.x, now.x) && sameFloat(old.y, now.y) && old.inactiveShift == now.inactiveShift && old.inactiveShiftEnd == now.inactiveShiftEnd && old.inactiveGradientHorizontal == now.inactiveGradientHorizontal && old.activeShift == now.activeShift && old.activeShiftEnd == now.activeShiftEnd && old.activeGradientHorizontal == now.activeGradientHorizontal && sameFloat(old.barRoundCorners, now.barRoundCorners) && old.applyTheme == now.applyTheme && old.applyActiveTheme == now.applyActiveTheme;
	}

	bool sameRender(const OldSplash::Render& old, const EsSplashRender& now)
	{
		return old.skip == now.skip && old.alpha == now.alpha && old.background == now.background && old.showProgress == now.showProgress && sameFloat(old.progressWidth, now.progressWidth) && sameFloat(old.progressHeight, now.progressHeight) && sameFloat(old.radius, now.radius) && old.stencil == now.stencil && old.drawText == now.drawText && old.swap == now.swap;
	}

	bool alphaDefined(float opacity)
	{
		if (!std::isfinite(opacity))
			return false;
		const float product = opacity * 255.0f;
		if (!std::isfinite(product))
			return false;
		const float truncated = std::trunc(product);
		return truncated >= 0.0f && truncated <= 255.0f;
	}

	void checkRender(float opacity, uint32_t backgroundColor, float percent, float roundCorners, float progressWidth, float progressHeight, bool hasText,
	    bool swapBuffers, const std::string& what)
	{
		const EsSplashRender now = es_splash_render(opacity, backgroundColor, percent, roundCorners, progressWidth, progressHeight, hasText, swapBuffers);
		if (opacity == 0.0f || alphaDefined(opacity))
		{
			const OldSplash::Render old = OldSplash::render(opacity, backgroundColor, percent, roundCorners, progressWidth, progressHeight, hasText, swapBuffers);
			check(sameRender(old, now), what);
			return;
		}

		// Out of [0, 1] the old cast to unsigned char is undefined, so only the decisions that do not depend on it are compared.
		const OldSplash::Render old = OldSplash::render(1.0f, backgroundColor, percent, roundCorners, progressWidth, progressHeight, hasText, swapBuffers);
		check(now.skip == old.skip && now.showProgress == old.showProgress && now.stencil == old.stencil && now.drawText == old.drawText && now.swap == old.swap,
		    what + " (decisions)");
		check(sameFloat(now.progressWidth, old.progressWidth) && sameFloat(now.progressHeight, old.progressHeight) && sameFloat(now.radius, old.radius),
		    what + " (progress)");
	}

	const std::string& randomText()
	{
		static const char* TEXTS[] = { "", "a", ":/logo.png", "{game:name}", "x{system:name}y", "\xFF\xFE{binding:name}\x80", "no token", "{game", "{GAME:name}" };
		static std::string current;
		current = TEXTS[below(static_cast<int>(sizeof(TEXTS) / sizeof(TEXTS[0])))];

		if (below(3) == 0)
		{
			current.clear();
			const int length = 1 + below(20);
			for (int i = 0; i < length; ++i)
				current.push_back(static_cast<char>(below(256)));
		}
		return current;
	}

	void testDefaultsAndPaths()
	{
		const OldSplash::Defaults old = OldSplash::defaults();
		const EsSplashDefaults now = es_splash_defaults();
		check(old.backgroundColor == now.backgroundColor && sameFloat(old.roundCorners, now.roundCorners) && sameFloat(old.percent, now.percent),
		    "defaults");

		static const std::string BASES[] = { "", "/themes/a", "/themes/\xFF\x80", "theme", "a/b/c" };
		for (const std::string& base : BASES)
		{
			for (int full = 0; full <= 1; ++full)
			{
				std::string oldName = OldSplash::themeResourceName(full != 0);
				std::string nowName;
				es_splash_theme_resource_name(full != 0, &nowName, Utils::RustText::append);
				check(oldName == nowName, "theme resource name");

				std::string oldFile = OldSplash::themeSetFile(full != 0, base);
				std::string nowFile;
				es_splash_theme_set_file(full != 0, Utils::RustText::view(base), &nowFile, Utils::RustText::append);
				check(oldFile == nowFile, "theme set file");
			}
		}
	}

	void testThemeChoicesAndBackgroundPaths()
	{
		for (int themeSetFound = 0; themeSetFound <= 1; ++themeSetFound)
			for (int themeSetFileExists = 0; themeSetFileExists <= 1; ++themeSetFileExists)
				for (int defaultExists = 0; defaultExists <= 1; ++defaultExists)
					for (int oldByDefault = 0; oldByDefault <= 1; ++oldByDefault)
					{
						const OldSplash::ThemeChoice old = OldSplash::themeChoice(themeSetFound != 0, themeSetFileExists != 0, defaultExists != 0, oldByDefault != 0);
						const EsSplashThemeChoice now = es_splash_theme_choice(themeSetFound != 0, themeSetFileExists != 0, defaultExists != 0, oldByDefault != 0);
						check(old.useThemeSetFile == now.useThemeSetFile && old.loadTheme == now.loadTheme && old.oldLayout == now.oldLayout, "theme choice");
					}

		for (int i = 0; i < 500; ++i)
		{
			const std::string& path = randomText();
			for (int hasPath = 0; hasPath <= 1; ++hasPath)
				for (int fileExists = 0; fileExists <= 1; ++fileExists)
				{
					const bool old = OldSplash::backgroundPathUsable(hasPath != 0, path, fileExists != 0);
					const bool now = es_splash_theme_background_path(hasPath != 0, Utils::RustText::view(path), fileExists != 0);
					check(old == now, "background path: " + path);
				}
		}
	}

	void testLayoutsAndLabels()
	{
		static const int SIZES[] = { -1921, -1080, -3, -1, 0, 1, 2, 3, 79, 100, 127, 1919, 1920, 2561, 4097, 12345 };
		for (int i = 0; i < 4000; ++i)
		{
			const int width = i < static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])) ? SIZES[i] : below(40001) - 20000;
			const int height = below(static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])) + 1) == 0 ? below(40001) - 20000
			                                                                                      : SIZES[below(static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])))];

			const bool fullScreen = yes();
			const bool oldLayout = yes();
			const bool hasBackground = yes();
			const bool hasLinearSmooth = yes();
			const bool linearSmooth = yes();

			const OldSplash::Layout old = OldSplash::layout(fullScreen, oldLayout, hasBackground, hasLinearSmooth, linearSmooth, width, height);
			const EsSplashLayout now = es_splash_layout(fullScreen, oldLayout, hasBackground, hasLinearSmooth, linearSmooth, width, height);
			check(sameLayout(old, now), "layout " + std::to_string(width) + "x" + std::to_string(height));

			const bool hasThemeLabel = yes();
			const OldSplash::Label oldLabel = OldSplash::label(oldLayout, fullScreen, hasThemeLabel, width, height);
			const EsSplashLabel nowLabel = es_splash_label(oldLayout, fullScreen, hasThemeLabel, width, height);
			check(sameLabel(oldLabel, nowLabel), "label " + std::to_string(width) + "x" + std::to_string(height));
		}
	}

	void testProgress()
	{
		static const int SIZES[] = { -1921, -1080, -3, -1, 0, 1, 2, 3, 79, 100, 127, 1919, 1920, 2561, 4097, 12345 };
		for (int i = 0; i < 3000; ++i)
		{
			const int width = i < static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])) ? SIZES[i] : below(40001) - 20000;
			const int height = SIZES[below(static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])))];
			const bool oldLayout = yes();
			const bool hasTheme = yes();
			const bool hasActive = yes();
			const OldSplash::Progress old = OldSplash::progress(width, height, oldLayout, hasTheme, hasActive);
			const EsSplashProgress now = es_splash_progress(width, height, oldLayout, hasTheme, hasActive);
			check(sameProgress(old, now), "progress " + std::to_string(width) + "x" + std::to_string(height));
		}

		static const float ROUND_CORNERS[] = { 0.0f, -0.0f, 0.01f, 0.02f, 0.1f, 1.0f, -1.0f, std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		for (int hasTheme = 0; hasTheme <= 1; ++hasTheme)
			for (float value : ROUND_CORNERS)
			{
				const float old = hasTheme ? value : 0.01f;
				const float now = es_splash_progress_round_corners(hasTheme != 0, value);
				check(sameFloat(old, now), "progress round corners");
			}

		for (int i = 0; i < 500; ++i)
		{
			const uint32_t color = static_cast<uint32_t>(generator());
			for (int hasColor = 0; hasColor <= 1; ++hasColor)
				check((hasColor ? color : 0x000000FFu) == es_splash_background_color(hasColor != 0, color), "background color");
		}
	}

	void testRender()
	{
		static const float OPACITIES[] = { 0.0f, -0.0f, 0.001f, 0.5f, 0.999f, 1.0f, 1.5f, -0.001f, std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		static const float PERCENTS[] = { -1.0f, -0.0f, 0.0f, 0.25f, 0.5f, 1.0f, 2.0f, -0.5f, std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		static const float ROUND_CORNERS[] = { 0.0f, -0.0f, 0.01f, 0.02f, 0.1f, 1.0f, -1.0f, std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		static const float SIZES[] = { 0.0f, -0.0f, 1.0f, 0.5f, 100.0f, -10.0f, std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
			std::numeric_limits<float>::quiet_NaN() };

		for (int i = 0; i < 6000; ++i)
		{
			const float opacity = below(3) == 0 ? OPACITIES[below(static_cast<int>(sizeof(OPACITIES) / sizeof(OPACITIES[0])))]
			                                    : static_cast<float>(below(1001)) / 1000.0f;
			const uint32_t background = static_cast<uint32_t>(generator());
			const float percent = below(2) == 0 ? PERCENTS[below(static_cast<int>(sizeof(PERCENTS) / sizeof(PERCENTS[0])))]
			                                    : static_cast<float>(below(3001) - 500) / 1000.0f;
			const float roundCorners = below(2) == 0 ? ROUND_CORNERS[below(static_cast<int>(sizeof(ROUND_CORNERS) / sizeof(ROUND_CORNERS[0])))]
			                                         : static_cast<float>(below(1001)) / 1000.0f;
			const float progressWidth = below(2) == 0 ? SIZES[below(static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])))]
			                                          : static_cast<float>(below(5001)) / 10.0f;
			const float progressHeight = below(2) == 0 ? SIZES[below(static_cast<int>(sizeof(SIZES) / sizeof(SIZES[0])))]
			                                           : static_cast<float>(below(5001)) / 10.0f;
			checkRender(opacity, background, percent, roundCorners, progressWidth, progressHeight, yes(), yes(), "render random " + std::to_string(i));
		}

		for (float opacity : OPACITIES)
			for (float percent : PERCENTS)
				checkRender(opacity, 0x11223344, percent, 0.02f, 100.0f, 10.0f, true, true, "render edge opacity/percent");
		for (float roundCorners : ROUND_CORNERS)
			for (float size : SIZES)
				checkRender(0.75f, 0xA1B2C3D4, 0.5f, roundCorners, size, 10.0f, false, false, "render edge radius");
		for (float size : SIZES)
			checkRender(0.5f, 0, 0.5f, 0.02f, size, size, true, true, "render edge size");

		for (int numerator = 0; numerator <= 255; ++numerator)
			checkRender(static_cast<float>(numerator) / 255.0f, 0x00000000, 0.5f, 0.02f, 100.0f, 10.0f, true, true, "render alpha steps");
	}

	void testBucketsSortingAndBindings()
	{
		static const float Z_VALUES[] = { -100.0f, -1.0f, -0.0f, 0.0f, 4.999f, 5.0f, 5.001f, 9.999f, 10.0f, 10.001f, 100.0f,
			std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		for (int i = 0; i < 2000; ++i)
		{
			const float z = below(2) == 0 ? Z_VALUES[below(static_cast<int>(sizeof(Z_VALUES) / sizeof(Z_VALUES[0])))]
			                              : static_cast<float>(below(3001) - 1500) / 100.0f;
			const OldSplash::Bucket old = OldSplash::bucket(z);
			const EsSplashBucket now = es_splash_extra_bucket(z);
			check(static_cast<uint8_t>(old) == static_cast<uint8_t>(now), "extra bucket");
		}

		static const float SORT_VALUES[] = { -100.0f, -1.0f, -0.0f, 0.0f, 0.5f, 5.0f, 5.0f, 10.0f, 10.0f, 100.0f,
			std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() };
		for (int iteration = 0; iteration < 1000; ++iteration)
		{
			const size_t count = static_cast<size_t>(below(60));
			std::vector<float> z(count);
			for (float& value : z)
			{
				if (below(2) == 0)
					value = SORT_VALUES[below(static_cast<int>(sizeof(SORT_VALUES) / sizeof(SORT_VALUES[0])))];
				else
					value = static_cast<float>(below(2001) - 1000) / 100.0f;
			}

			std::vector<size_t> oldOrder(count);
			std::iota(oldOrder.begin(), oldOrder.end(), size_t(0));
			std::stable_sort(oldOrder.begin(), oldOrder.end(), [&z](size_t a, size_t b)
			    { return z[b] > z[a]; });

			std::vector<size_t> nowOrder(count, 999999);
			es_splash_sort_extras(z.data(), count, nowOrder.data());
			check(oldOrder == nowOrder, "sort extras " + std::to_string(iteration));
		}

		// A NaN makes the old comparator undefined: the new order keeps all elements, numbers ascending, NaN after them.
		{
			const std::vector<float> z = { 3.0f, std::numeric_limits<float>::quiet_NaN(), 1.0f, std::numeric_limits<float>::quiet_NaN(), 2.0f };
			std::vector<size_t> order(z.size(), 999999);
			es_splash_sort_extras(z.data(), z.size(), order.data());
			std::vector<size_t> sortedForm = order;
			std::sort(sortedForm.begin(), sortedForm.end());
			check(sortedForm == std::vector<size_t>({ 0, 1, 2, 3, 4 }), "sort extras NaN permutation");
			check(order == std::vector<size_t>({ 2, 4, 0, 1, 3 }), "sort extras NaN order");
		}

		for (int hasBindable = 0; hasBindable <= 1; ++hasBindable)
			for (int fullScreen = 0; fullScreen <= 1; ++fullScreen)
			{
				const bool oldBind = hasBindable != 0 && !(fullScreen != 0);
				check(oldBind == es_splash_bindings(hasBindable != 0, fullScreen != 0), "bindings");
				const bool oldKeep = !(fullScreen != 0);
				check(oldKeep == es_splash_keeps_resources(fullScreen != 0), "keep resources");
			}

		for (int text = 0; text <= 1; ++text)
			for (int image = 0; image <= 1; ++image)
				for (int ninePatch = 0; ninePatch <= 1; ++ninePatch)
				{
					uint8_t oldKind = ES_SPLASH_KEEP_NONE;
					if (text)
						oldKind |= ES_SPLASH_KEEP_FONT;
					if (image)
						oldKind |= ES_SPLASH_KEEP_IMAGE;
					if (ninePatch)
						oldKind |= ES_SPLASH_KEEP_NINEPATCH;
					check(oldKind == es_splash_keep_kind(text != 0, image != 0, ninePatch != 0), "keep kind");
				}
	}
}   // namespace

int main()
{
	testDefaultsAndPaths();
	testThemeChoicesAndBackgroundPaths();
	testLayoutsAndLabels();
	testProgress();
	testRender();
	testBucketsSortingAndBindings();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
