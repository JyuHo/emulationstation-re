// Compares the rules of the grid tiles, pictures, videos, carousel templates and animation controller
// in Rust with the C++ code they replaced: the reference functions are the old code, copied here.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_core_grid_image.h"
#include "es_rust_core_components_b.h"
#include "es_rust_carousel_component.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937_64 generator(20270101);

	size_t below(size_t limit)
	{
		return limit == 0 ? 0 : static_cast<size_t>(generator() % limit);
	}

	float number()
	{
		switch (below(16))
		{
		case 0:
			return 0.0f;
		case 1:
			return -0.0f;
		case 2:
			return 1.0f;
		case 3:
			return -1.0f;
		case 4:
			return std::numeric_limits<float>::min();
		case 5:
			return std::numeric_limits<float>::max();
		case 6:
			return std::numeric_limits<float>::denorm_min();
		default:
			return static_cast<float>(below(2000001)) / 1000.0f - 1000.0f;
		}
	}

	double realNumber()
	{
		switch (below(20))
		{
		case 0:
			return 0.0;
		case 1:
			return -0.0;
		case 2:
			return 1.0;
		case 3:
			return -1.0;
		case 4:
			return 0.1;
		case 5:
			return 1.2345675;
		default:
		{
			const uint64_t exponent = static_cast<uint64_t>(1023 + static_cast<int>(below(81)) - 40) << 52;
			const uint64_t mantissa = generator() & ((1ULL << 52) - 1);
			const uint64_t sign = below(2) ? (1ULL << 63) : 0;
			const uint64_t bits = sign | exponent | mantissa;
			double value;
			std::memcpy(&value, &bits, sizeof(value));
			return value;
		}
		}
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 25)
			printf("FAILED %s\n", what.c_str());
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) && std::isnan(b))
			return true;
		uint32_t x, y;
		std::memcpy(&x, &a, sizeof(x));
		std::memcpy(&y, &b, sizeof(y));
		return x == y;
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

	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	void appendString(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	const std::vector<std::string>& textPool()
	{
		static const std::vector<std::string> pool = {
			"",
			"a",
			"path",
			"default",
			"size",
			"maxSize",
			"minSize",
			"w",
			"h",
			"color",
			"colorEnd",
			"roundCorners",
			"shader.enabled",
			"shader.",
			"shader.strength",
			"shader.foo_binding",
			"offset",
			"offsetX",
			"offsetY",
			"scale",
			"enabled",
			"/a/b.png",
			"{game:path}",
			"x{game:path}y",
			"{game:favorite}",
			"{game:favorite} ",
			"left",
			"right",
			"center",
			"top",
			"image",
			"item_binding",
			"item_binding_binding",
			"_binding",
			std::string("a\0b", 3),
			std::string("\xff\x80", 2),
		};
		return pool;
	}

	// ---------- References from the old C++ code ----------

	bool startsWith(const std::string& text, const std::string& start)
	{
		return text.size() >= start.size() && text.compare(0, start.size(), start) == 0;
	}

	bool endsWith(const std::string& text, const std::string& end)
	{
		return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
	}

	std::string replaceAll(std::string text, const std::string& what, const std::string& with)
	{
		size_t start = 0;
		while ((start = text.find(what, start)) != std::string::npos)
		{
			text.replace(start, what.size(), with);
			start += with.size();
		}
		return text;
	}

	std::string hexColor(unsigned int color)
	{
		char hex[10];
		hex[0] = 0;
		const auto len = snprintf(hex, sizeof(hex) - 1, "%08X", color);
		hex[len] = 0;
		return hex;
	}

	struct OldLegacyPicture
	{
		float origin[2];
		float position[2];
		uint8_t mode;
		float size[2];
	};

	OldLegacyPicture oldLegacyPicture(const float place[2], const float size[2], uint8_t fit, bool isDefault)
	{
		OldLegacyPicture out = { { 0.5f, 0.5f }, { place[0] + size[0] / 2.0f, place[1] + size[1] / 2.0f }, 2, { size[0], size[1] } };
		if (fit == 1 && !isDefault)
			out.mode = 0;
		else if (fit == 2)
		{
			out.mode = 1;
			out.size[0] = out.size[1] = size[0];
		}
		return out;
	}

	float oldLabelFontSize(float fontSize, int screenWidth, int screenHeight)
	{
		const float width = static_cast<float>(screenWidth);
		const float height = static_cast<float>(screenHeight);
		const float smallest = (height < width) ? height : width;
		return fontSize * smallest;
	}

	struct OldForceMarquee
	{
		uint8_t action;
		bool createPicture;
		bool isLinear;
		float position[2];
		float size[2];
		float defaultSize;
		float selectedSize;
	};

	OldForceMarquee oldForceMarquee(bool hasStandardMarquee, bool pathEmpty, bool hasPicture)
	{
		OldForceMarquee out = { 0, false, true, { 0.5f, 0.5f }, { 0.5f, 0.5f }, 0.55f, 0.65f };
		if (hasStandardMarquee)
			return out;
		if (pathEmpty)
		{
			out.action = 1;
			return out;
		}
		out.createPicture = !hasPicture;
		return out;
	}

	struct FakeComponent
	{
		bool visible = true;
		std::map<std::string, std::string> bindings;
		bool isImage = false;
		bool hasImage = false;
		bool isVideo = false;
		bool hasVideo = false;
		float shown[2] = { 0.0f, 0.0f };
		std::vector<FakeComponent*> children;
	};

	void oldFindGameMedia(FakeComponent* comp, FakeComponent*& media, float& area)
	{
		if (!comp->visible)
			return;

		const auto& bindings = comp->bindings;
		const auto path = bindings.find("path");
		if (path != bindings.cend() && path->second.find("{game:") != std::string::npos)
		{
			FakeComponent* image = comp->isImage ? comp : nullptr;
			FakeComponent* video = comp->isVideo ? comp : nullptr;
			if ((image != nullptr && image->hasImage) || (video != nullptr && video->hasVideo))
			{
				const float* size = comp->shown;
				if (size[0] * size[1] > area)
				{
					media = comp;
					area = size[0] * size[1];
				}
			}
		}

		for (unsigned int i = 0; i < comp->children.size(); i++)
			oldFindGameMedia(comp->children[i], media, area);
	}

	FakeComponent* oldLaunchMedia(FakeComponent* root)
	{
		FakeComponent* media = nullptr;
		float area = 0;
		for (unsigned int i = 0; i < root->children.size(); i++)
			oldFindGameMedia(root->children[i], media, area);
		return media;
	}

	size_t cbChildCount(void*, void* node)
	{
		return static_cast<FakeComponent*>(node)->children.size();
	}

	void* cbChild(void*, void* node, size_t index)
	{
		return static_cast<FakeComponent*>(node)->children[index];
	}

	bool cbVisible(void*, void* node)
	{
		return static_cast<FakeComponent*>(node)->visible;
	}

	bool cbPathBinding(void*, void* node, void* out, EsAppend append)
	{
		const auto& bindings = static_cast<FakeComponent*>(node)->bindings;
		const auto path = bindings.find("path");
		if (path == bindings.cend())
			return false;
		append(out, reinterpret_cast<const uint8_t*>(path->second.data()), path->second.size());
		return true;
	}

	bool cbImageHasImage(void*, void* node)
	{
		auto* comp = static_cast<FakeComponent*>(node);
		return comp->isImage && comp->hasImage;
	}

	bool cbVideoHasPath(void*, void* node)
	{
		auto* comp = static_cast<FakeComponent*>(node);
		return comp->isVideo && comp->hasVideo;
	}

	void cbShownSize(void*, void* node, float out[2])
	{
		const auto* comp = static_cast<FakeComponent*>(node);
		out[0] = comp->shown[0];
		out[1] = comp->shown[1];
	}

	EsGameMediaHost makeHost()
	{
		return { nullptr, cbChildCount, cbChild, cbVisible, cbPathBinding, cbImageHasImage, cbVideoHasPath, cbShownSize };
	}

	struct OldSizeProperty
	{
		bool applies = false;
		uint8_t first = 0;
		uint8_t count = 0;
		float source[2] = { 0.0f, 0.0f };
		float target[2] = { 0.0f, 0.0f };
	};

	OldSizeProperty oldImageSizeProperty(const std::string& name, uint8_t type, double floatValue, const float pair[2], const float scale[2], const float target[2])
	{
		OldSizeProperty out;
		if (type == 2 && name == "w")
		{
			out.applies = true;
			out.first = 2;
			out.count = 1;
			out.source[0] = static_cast<float>(floatValue);
			out.target[0] = static_cast<float>(floatValue * static_cast<double>(scale[0]));
			out.target[1] = target[1];
		}
		else if (type == 2 && name == "h")
		{
			out.applies = true;
			out.first = 3;
			out.count = 1;
			out.source[0] = static_cast<float>(floatValue);
			out.target[0] = target[0];
			out.target[1] = static_cast<float>(floatValue * static_cast<double>(scale[1]));
		}
		else if (type == 4 && (name == "maxSize" || name == "minSize"))
		{
			out.applies = true;
			out.first = 2;
			out.count = 2;
			out.source[0] = pair[0];
			out.source[1] = pair[1];
			out.target[0] = pair[0] * scale[0];
			out.target[1] = pair[1] * scale[1];
		}
		return out;
	}

	struct OldSnapshotPaint
	{
		unsigned char opacity;
		bool updatesScale;
		float scale;
	};

	OldSnapshotPaint oldSnapshotPaint(float t, uint8_t ownOpacity, bool hasScaleProperty, float componentScale, bool isPlaying, bool scaleSnapshot)
	{
		const float composed = ((static_cast<double>(ownOpacity) / 255.0) * (static_cast<double>(t) / 255.0)) * 255.0;
		OldSnapshotPaint out;
		out.opacity = static_cast<unsigned char>(composed);
		out.updatesScale = !hasScaleProperty && componentScale == 1.0f;
		if (out.updatesScale)
		{
			if (isPlaying && scaleSnapshot)
				out.scale = static_cast<float>(composed / 255.0);
			else
				out.scale = componentScale;
		}
		else
			out.scale = componentScale;
		return out;
	}

	std::string oldTemplateXml(const std::string& xml)
	{
		return R"=====(
			<theme>
				<formatVersion>7</formatVersion>
				<view name="basic">
					<container name="default" extra="true">
			)=====" +
		    xml +
		    R"=====(</container>
				</view>
			</theme>
			)=====";
	}

	std::string oldImageShaderBinding(const std::string& name, bool isString, bool& found)
	{
		found = isString && endsWith(name, "_binding");
		if (!found)
			return "";
		return "shader." + replaceAll(name, "_binding", "");
	}

	bool oldImageDefaultPathShown(const std::string& oldDefault, const std::string& newPath, bool pathEmpty, int& calls, bool existsResult)
	{
		const bool candidate = oldDefault != newPath && !newPath.empty();
		const bool exists = candidate && (++calls, existsResult);
		return oldDefault != newPath && !newPath.empty() && exists && pathEmpty;
	}

	int oldVideoThemePath(bool hasPath, const std::string& path, bool defaultNonempty, int& calls, bool existsResult)
	{
		if (!hasPath)
			return defaultNonempty ? 2 : 0;
		const bool isTemplate = !path.empty() && path[0] == '{';
		const bool exists = !isTemplate && (++calls, existsResult);
		return (isTemplate || exists) ? 1 : 2;
	}

	struct OldPropertyPlan
	{
		bool forwardSnapshot;
		uint8_t action;
	};

	OldPropertyPlan oldVideoPropertyPlan(bool hasStoryboard, bool snapshotStoryboard, uint8_t type, const std::string& name)
	{
		const bool forward = hasStoryboard && !snapshotStoryboard && (name == "offset" || name == "offsetX" || name == "offsetY" || name == "scale");
		uint8_t action = 0;
		if (type == 0 && name == "path")
			action = 1;
		else if (type == 3 && name == "enabled")
			action = 2;
		return { forward, action };
	}

	uint8_t oldImagePropertyGet(const std::string& name)
	{
		if (name == "size" || name == "maxSize" || name == "minSize")
			return 1;
		if (name == "path")
			return 2;
		if (name == "default")
			return 3;
		if (!startsWith(name, "shader.") || name == "shader.enabled")
			return 0;
		return 4;
	}

	struct OldImageSetPlan
	{
		uint8_t kind;
		bool updateColors;
	};

	OldImageSetPlan oldImagePropertySet(const std::string& name, uint8_t type)
	{
		if (type != 2 || (name != "roundCorners" && !startsWith(name, "shader.")))
			return { 0, name == "color" || name == "colorEnd" };
		if (name == "roundCorners")
			return { 1, false };
		if (name == "shader.enabled")
			return { 2, false };
		return { 3, false };
	}

	uint8_t oldImagePathProperty(const std::string& name, bool isString)
	{
		if (!isString || (name != "default" && name != "path"))
			return 0;
		return name == "path" ? 1 : 2;
	}

	uint8_t oldVideoVlcGet(const std::string& name)
	{
		if (startsWith(name, "shader."))
			return 1;
		if (name == "size" || name == "maxSize" || name == "minSize")
			return 2;
		return 0;
	}

	uint8_t oldVideoVlcSet(const std::string& name, uint8_t type)
	{
		if (type == 4 && (name == "maxSize" || name == "minSize"))
			return 1;
		if (type == 2 && name == "roundCorners")
			return 2;
		if (type == 2 && startsWith(name, "shader."))
			return 3;
		return 0;
	}

	uint8_t oldImageThemePathAction(bool hasPath, const std::string& path, bool hasPlaylist, bool defaultNonempty, bool& clearPath)
	{
		clearPath = false;
		if (hasPath)
		{
			if (!path.empty() && path[0] != '{')
			{
				clearPath = true;
				if (!hasPlaylist)
					return 1;
			}
			return 0;
		}
		if (defaultNonempty && !hasPlaylist)
			return 2;
		return 0;
	}

	struct OldBackgroundColors
	{
		unsigned int center;
		unsigned int edge;
	};

	OldBackgroundColors oldBackgroundColors(unsigned int center, unsigned int edge, bool hasColor, unsigned int color, bool hasCenter, unsigned int centerColor,
	    bool hasEdge, unsigned int edgeColor)
	{
		if (hasColor)
			center = edge = color;
		if (hasCenter)
			center = centerColor;
		if (hasEdge)
			edge = edgeColor;
		return { center, edge };
	}

	std::pair<unsigned int, unsigned int> oldPictureColors(unsigned int color, unsigned int colorEnd, bool hasColor, unsigned int newColor, bool hasColorEnd,
	    unsigned int newColorEnd)
	{
		if (hasColor)
			color = colorEnd = newColor;
		if (hasColorEnd)
			colorEnd = newColorEnd;
		return { color, colorEnd };
	}

	float oldThemePaddingValue(float value, float scale, bool scales)
	{
		return scales ? value * scale : value;
	}

	int oldPictureSizeMode(bool hasSize, bool hasMinSize, bool hasMaxSize)
	{
		if (hasSize)
			return 2;
		if (hasMinSize)
			return 1;
		if (hasMaxSize)
			return 0;
		return -1;
	}

	float oldThemeScale(bool hasParent, const float parent[2], const float screen[2], int axis)
	{
		return hasParent ? parent[axis] : screen[axis];
	}

	void oldAnimationDelay(int time, int delta, int& outTime, bool& waiting)
	{
		outTime = time + delta;
		waiting = outTime < 0;
	}

	struct OldAnimationProgress
	{
		float value;
		bool finished;
	};

	OldAnimationProgress oldAnimationProgress(int time, int duration, bool reverse)
	{
		float t = static_cast<float>(time) / duration;
		if (t > 1.0f)
			t = 1.0f;
		else if (t < 0.0f)
			t = 0.0f;
		return { reverse ? 1.0f - t : t, t == 1.0f };
	}

	void checkLegacyPictures()
	{
		const uint8_t fits[] = { 0, 1, 2, 3, 255 };
		for (int i = 0; i < 30000; ++i)
		{
			const float place[2] = { number(), number() };
			const float size[2] = { number(), number() };
			const uint8_t fit = fits[below(5)];
			const bool isDefault = below(2) == 0;
			const EsTileLegacyPicture got = es_tile_legacy_picture(place, size, fit, isDefault);
			const OldLegacyPicture old = oldLegacyPicture(place, size, fit, isDefault);
			check(samePair(got.origin, old.origin) && samePair(got.position, old.position) && got.mode == old.mode && samePair(got.size, old.size), "legacy picture");
		}
	}

	void checkLabelFontSizes()
	{
		const int screens[][2] = { { 0, 0 }, { 1, 1 }, { 1920, 1080 }, { 720, 1280 }, { -3, 5 }, { 100000, 3 } };
		for (int i = 0; i < 15000; ++i)
		{
			const float fontSize = number();
			const int* screen = screens[below(6)];
			const float got = es_tile_label_font_size(fontSize, screen[0], screen[1]);
			const float old = oldLabelFontSize(fontSize, screen[0], screen[1]);
			check(sameFloat(got, old), "label font size");
		}
	}

	void checkForceMarquees()
	{
		for (int mask = 0; mask < 8; ++mask)
		{
			const bool standard = mask & 1;
			const bool empty = mask & 2;
			const bool hasPicture = mask & 4;
			const EsTileForceMarquee got = es_tile_force_marquee(standard, empty, hasPicture);
			const OldForceMarquee old = oldForceMarquee(standard, empty, hasPicture);
			check(got.action == old.action && got.createPicture == old.createPicture && got.isLinear == old.isLinear && samePair(got.position, old.position) &&
			        samePair(got.size, old.size) && sameFloat(got.defaultSize, old.defaultSize) && sameFloat(got.selectedSize, old.selectedSize),
			    "force marquee");
		}
	}

	void checkGameMedia()
	{
		const EsGameMediaHost host = makeHost();
		const std::vector<std::string>& pool = textPool();
		for (int round = 0; round < 2500; ++round)
		{
			std::vector<std::unique_ptr<FakeComponent>> nodes;
			const int count = 1 + static_cast<int>(below(12));
			for (int i = 0; i < count; ++i)
			{
				nodes.push_back(std::make_unique<FakeComponent>());
				FakeComponent& comp = *nodes.back();
				comp.visible = below(5) != 0;
				if (below(3) != 0)
					comp.bindings["path"] = pool[below(pool.size())];
				if (below(4) == 0)
					comp.bindings["other"] = "{game:name}";
				const uint8_t kind = static_cast<uint8_t>(below(4));
				comp.isImage = kind == 1 || kind == 3;
				comp.hasImage = below(2) == 0;
				comp.isVideo = kind == 2 || kind == 3;
				comp.hasVideo = below(2) == 0;
				comp.shown[0] = number();
				comp.shown[1] = number();
			}

			for (int i = 1; i < count; ++i)
			{
				FakeComponent* parent = nodes[below(static_cast<size_t>(i))].get();
				parent->children.push_back(nodes[static_cast<size_t>(i)].get());
			}

			FakeComponent* old = oldLaunchMedia(nodes[0].get());
			void* got = es_tile_find_game_media(nodes[0].get(), &host);
			check(got == old, "game media");
			if (got != old)
				return;
		}
	}

	void checkFavoriteBindings()
	{
		for (const auto& value : textPool())
			check(es_tile_favorite_binding(view(value)) == (value == "{game:favorite}"), "favorite binding");
	}

	void checkTileThemeValues()
	{
		for (int i = 0; i < 20000; ++i)
		{
			const float size[2] = { number(), number() };
			const float zoom = number();
			float got[2];
			es_tile_force_size(size, zoom, got);
			const float old[2] = { size[0] * zoom, size[1] * zoom };
			check(samePair(got, old), "force size");

			const float padding[4] = { number(), number(), number(), number() };
			const float screen[2] = { number(), number() };
			float padded[4];
			es_tile_theme_padding(padding, screen, padded);
			const bool scales = std::fabs(padding[0]) < 1.0f && std::fabs(padding[1]) < 1.0f && std::fabs(padding[3]) < 1.0f && std::fabs(padding[1]) < 1.0f;
			const float oldPadding[4] = { oldThemePaddingValue(padding[0], screen[0], scales), oldThemePaddingValue(padding[1], screen[1], scales),
				oldThemePaddingValue(padding[2], screen[0], scales), oldThemePaddingValue(padding[3], screen[1], scales) };
			check(sameQuad(padded, oldPadding), "theme padding");

			const std::string& mode = textPool()[below(textPool().size())];
			check(es_tile_selection_around_picture(view(mode)) == (mode == "image"), "selection mode");
		}

		for (unsigned int mask = 0; mask < 32; ++mask)
		{
			const bool hasColor = mask & 1;
			const bool hasCenter = mask & 2;
			const bool hasEdge = mask & 4;
			const bool hasColorEnd = mask & 8;
			const unsigned int currentCenter = static_cast<unsigned int>(generator());
			const unsigned int currentEdge = static_cast<unsigned int>(generator());
			const unsigned int color = static_cast<unsigned int>(generator());
			const unsigned int center = static_cast<unsigned int>(generator());
			const unsigned int edge = static_cast<unsigned int>(generator());
			unsigned int got[2];
			es_tile_theme_background_colors(currentCenter, currentEdge, hasColor, color, hasCenter, center, hasEdge, edge, got);
			const OldBackgroundColors old = oldBackgroundColors(currentCenter, currentEdge, hasColor, color, hasCenter, center, hasEdge, edge);
			check(got[0] == old.center && got[1] == old.edge, "background colors");
			es_tile_theme_picture_colors(currentCenter, currentEdge, hasColor, color, hasColorEnd, edge, got);
			const auto oldPicture = oldPictureColors(currentCenter, currentEdge, hasColor, color, hasColorEnd, edge);
			check(got[0] == oldPicture.first && got[1] == oldPicture.second, "picture colors");
		}

		for (int mask = 0; mask < 8; ++mask)
		{
			const bool hasSize = mask & 1;
			const bool hasMin = mask & 2;
			const bool hasMax = mask & 4;
			check(es_tile_picture_size_mode(hasSize, hasMin, hasMax) == oldPictureSizeMode(hasSize, hasMin, hasMax), "picture size mode");
		}
		for (int mask = 0; mask < 4; ++mask)
		{
			const bool hasVisible = mask & 1;
			const bool visible = mask & 2;
			check(es_tile_nine_patch_visible(hasVisible, visible) == (!hasVisible || visible), "nine patch visible");
		}
	}

	void checkImageAndVideoProperties()
	{
		const uint8_t types[] = { 0, 1, 2, 3, 4, 5, 6 };
		const std::vector<std::string>& pool = textPool();
		for (int i = 0; i < 30000; ++i)
		{
			const std::string& name = pool[below(pool.size())];
			const uint8_t type = types[below(7)];
			const bool isString = type == 0;

			check(es_core_image_property_get(view(name)) == oldImagePropertyGet(name), "image property get");
			const EsImageSetPlan set = es_core_image_property_set(view(name), type);
			const OldImageSetPlan oldSet = oldImagePropertySet(name, type);
			check(set.kind == oldSet.kind && set.updateColors == oldSet.updateColors, "image property set");
			check(es_core_image_path_property(view(name), isString) == oldImagePathProperty(name, isString), "image path property");
			check(es_core_video_vlc_property_get(view(name)) == oldVideoVlcGet(name), "video vlc property get");
			check(es_core_video_vlc_property_set(view(name), type) == oldVideoVlcSet(name, type), "video vlc property set");

			std::string parameter;
			const bool hasParameter = es_core_shader_parameter_name(view(name), &parameter, appendString);
			check(hasParameter == startsWith(name, "shader.") && parameter == (hasParameter ? name.substr(7) : ""), "shader parameter name");

			bool found = false;
			std::string binding;
			const bool gotBinding = es_core_image_shader_binding(view(name), isString, &binding, appendString);
			const std::string oldBinding = oldImageShaderBinding(name, isString, found);
			check(gotBinding == found && binding == oldBinding, "image shader binding");

			const bool hasBoard = below(2) == 0;
			const bool snapshotBoard = below(2) == 0;
			const EsVideoPropertyPlan plan = es_core_video_property_plan(hasBoard, snapshotBoard, type, view(name));
			const OldPropertyPlan oldPlan = oldVideoPropertyPlan(hasBoard, snapshotBoard, type, name);
			check(plan.forwardSnapshot == oldPlan.forwardSnapshot && plan.action == oldPlan.action, "video property plan");

			bool clearPath = false;
			const bool hasPath = below(2) == 0;
			const bool hasPlaylist = below(2) == 0;
			const bool defaultNonempty = below(2) == 0;
			const EsImageThemePath pathPlan = es_core_image_theme_path(hasPath, view(name), hasPlaylist, defaultNonempty);
			const uint8_t oldAction = oldImageThemePathAction(hasPath, name, hasPlaylist, defaultNonempty, clearPath);
			check(pathPlan.action == oldAction && pathPlan.clearPath == clearPath, "image theme path");
		}

		const double specials[] = { 0.0, -0.0, 1.2345675, 123456789.0, 1e20, 1e-7, std::numeric_limits<double>::infinity(),
			-std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(), -std::numeric_limits<double>::quiet_NaN() };
		for (double value : specials)
		{
			std::string got;
			es_core_shader_parameter_text(value, &got, appendString);
			check(got == std::to_string(value), "shader text special " + got);
		}
		for (int i = 0; i < 30000; ++i)
		{
			const double value = realNumber();
			std::string got;
			es_core_shader_parameter_text(value, &got, appendString);
			const std::string old = std::to_string(value);
			check(got == old, "shader text " + got + " / " + old);
			if (got != old)
				return;
		}
		for (int i = 0; i < 20000; ++i)
		{
			const std::string& value = pool[below(pool.size())];
			const float got = es_core_shader_parameter_float(true, view(value));
			const float old = es_text_to_float(view(value));
			check(sameFloat(got, old), "shader float " + value);
			const float missing = es_core_shader_parameter_float(false, view(value));
			check(sameFloat(missing, 0.0f), "shader float missing");
		}

		for (int i = 0; i < 20000; ++i)
		{
			const double value = static_cast<double>(static_cast<int>(below(2001)) - 1000) / 8.0;
			check(es_core_shader_enabled(value) == (static_cast<int>(value) != 0), "shader enabled");

			const bool samePath = below(2) == 0;
			const std::string& previousPath = pool[below(pool.size())];
			const std::string& currentPath = samePath ? previousPath : pool[below(pool.size())];
			const std::string& currentValue = pool[below(pool.size())];
			const bool hasPrevious = below(2) == 0;
			const std::string& previousValue = pool[below(pool.size())];
			std::string merged;
			const bool replaced = es_core_shader_merge_parameter(view(previousPath), view(currentPath), view(currentValue), hasPrevious, view(previousValue), &merged, appendString);
			const bool oldReplaced = previousPath == currentPath && currentValue.empty() && hasPrevious;
			check(replaced == oldReplaced && (!replaced || merged == previousValue), "shader merge");

			const bool hasParent = below(2) == 0;
			const float parent[2] = { number(), number() };
			const float screen[2] = { number(), number() };
			float scale[2];
			es_core_property_scale(hasParent, parent, screen, scale);
			check(sameFloat(scale[0], oldThemeScale(hasParent, parent, screen, 0)) && sameFloat(scale[1], oldThemeScale(hasParent, parent, screen, 1)), "property scale");

			const float size[2] = { number(), number() };
			const float divisor[2] = { number(), number() };
			float relative[2];
			es_core_property_relative_size(size, divisor, relative);
			check(sameFloat(relative[0], size[0] / divisor[0]) && sameFloat(relative[1], size[1] / divisor[1]), "relative size");

			const std::string& propName = pool[below(pool.size())];
			const uint8_t propType = types[below(7)];
			const float pair[2] = { number(), number() };
			const float currentTarget[2] = { number(), number() };
			const double doubleValue = realNumber() / 1000.0;
			const EsImageSizeProperty sizeProperty = es_core_image_size_property(view(propName), propType, doubleValue, pair, scale, currentTarget);
			const OldSizeProperty oldSize = oldImageSizeProperty(propName, propType, doubleValue, pair, scale, currentTarget);
			check(sizeProperty.applies == oldSize.applies && sizeProperty.first == oldSize.first && sizeProperty.count == oldSize.count &&
			        samePair(sizeProperty.source, oldSize.source) && samePair(sizeProperty.target, oldSize.target),
			    "image size property");
		}
	}

	struct DefaultPathContext
	{
		int calls = 0;
		bool exists = false;
	};

	bool existsDefaultPath(void* context, EsText)
	{
		auto* state = static_cast<DefaultPathContext*>(context);
		++state->calls;
		return state->exists;
	}

	bool existsVideoPath(void* context, EsText)
	{
		auto* state = static_cast<DefaultPathContext*>(context);
		++state->calls;
		return state->exists;
	}

	void checkDefaultPaths()
	{
		const std::vector<std::string>& pool = textPool();
		for (int i = 0; i < 20000; ++i)
		{
			const std::string& oldDefault = pool[below(pool.size())];
			const std::string& newPath = pool[below(pool.size())];
			const bool pathEmpty = below(2) == 0;
			const bool existsResult = below(2) == 0;
			DefaultPathContext context;
			context.exists = existsResult;
			const bool got = es_core_image_default_path_shown(view(oldDefault), view(newPath), pathEmpty, &context, existsDefaultPath);
			int oldCalls = 0;
			const bool old = oldImageDefaultPathShown(oldDefault, newPath, pathEmpty, oldCalls, existsResult);
			check(got == old && context.calls == oldCalls, "image default path");

			const bool hasPath = below(2) == 0;
			const bool defaultNonempty = below(2) == 0;
			DefaultPathContext videoContext;
			videoContext.exists = existsResult;
			const uint8_t gotChoice = es_core_video_theme_path(hasPath, view(newPath), defaultNonempty, &videoContext, existsVideoPath);
			int oldVideoCalls = 0;
			const int oldChoice = oldVideoThemePath(hasPath, newPath, defaultNonempty, oldVideoCalls, existsResult);
			check(gotChoice == oldChoice && videoContext.calls == oldVideoCalls, "video theme path");
		}
	}

	void checkVideoRules()
	{
		const EsVideoConfig config = es_core_video_default_config();
		check(config.startDelay == 0 && !config.showSnapshotNoVideo && !config.showSnapshotDelay && config.scaleSnapshot && config.snapshotSource == 1, "video config");
		for (uint32_t size : { 0u, 1u, 2u, 3u, 1000u, 0xFFFFFFFFu })
			check(es_core_video_starts_top_window(size) == !(size > 1), "starts top window");

		const std::vector<std::string>& pool = textPool();
		for (int i = 0; i < 15000; ++i)
		{
			const std::string& path = pool[below(pool.size())];
			const std::string& fallback = pool[below(pool.size())];
			const bool exists = below(2) == 0;
			std::string chosen;
			es_core_video_property_path(view(path), exists, view(fallback), &chosen, appendString);
			check(chosen == (exists ? path : fallback), "video property path");

			EsPlayback playback = {};
			playback.fade = number();
			playback.startTime = static_cast<uint32_t>(generator());
			playback.isDelayed = below(2) == 0;
			playback.isPlaying = below(2) == 0;
			playback.isWaiting = below(2) == 0;
			const EsPlayback before = playback;
			const bool enabled = below(2) == 0;
			const uint8_t action = es_core_video_set_enabled(&playback, enabled);
			check(action == (enabled ? 1 : 0) && !playback.isDelayed && !playback.isWaiting && sameFloat(playback.fade, before.fade) &&
			        playback.startTime == before.startTime && playback.isPlaying == before.isPlaying,
			    "video set enabled");

			const float t = i % 5 == 0 ? (i % 2 == 0 ? 0.0f : 255.0f) : static_cast<float>(below(1000)) * 0.255f;
			check(es_core_video_snapshot_draws(t) == !(t == 0.0), "snapshot draws");

			const uint8_t ownOpacity = static_cast<uint8_t>(below(256));
			const bool hasScale = below(2) == 0;
			const float componentScale = below(6) == 0 ? 1.0f : number();
			const bool playing = below(2) == 0;
			const bool scaleSnapshot = below(2) == 0;
			const EsVideoSnapshotPaint paint = es_core_video_snapshot_paint(t, ownOpacity, hasScale, componentScale, playing, scaleSnapshot);
			const OldSnapshotPaint oldPaint = oldSnapshotPaint(t, ownOpacity, hasScale, componentScale, playing, scaleSnapshot);
			check(paint.opacity == oldPaint.opacity && paint.updatesScale == oldPaint.updatesScale && (!paint.updatesScale || sameFloat(paint.scale, oldPaint.scale)),
			    "snapshot paint");
		}
	}

	std::string poolText()
	{
		static const std::vector<std::string> pool = { "", "/fonts/a.ttf", "/fonts/\xff.ttf", std::string("a\0b", 3), "/a/b/c" };
		return pool[below(pool.size())];
	}

	void checkCarouselTemplates()
	{
		const std::vector<std::string> xmls = { "", "<text name=\"a\" />", "<image name=\"b\" />\n<text name=\"c\" />", std::string("a\0b", 3), std::string("\xff", 1) };
		for (const auto& xml : xmls)
		{
			std::string got;
			es_carousel_component_template_xml(view(xml), &got, appendString);
			check(got == oldTemplateXml(xml), "carousel template xml");
		}

		for (int i = 0; i < 5000; ++i)
		{
			const uint32_t textColor = static_cast<uint32_t>(generator());
			const uint32_t textSelected = static_cast<uint32_t>(generator());
			const uint32_t smallColor = static_cast<uint32_t>(generator());
			const uint32_t smallSelected = static_cast<uint32_t>(generator());
			const int textSize = static_cast<int>(below(81)) - 10;
			const int smallSize = static_cast<int>(below(81)) - 10;
			const std::string path = poolText();
			const std::string smallPath = poolText();
			const int screen[2] = { static_cast<int>(below(4)) == 0 ? 0 : static_cast<int>(below(5000)) + 1,
				static_cast<int>(below(4)) == 0 ? 0 : static_cast<int>(below(5000)) + 1 };
			const EsCarouselTemplateMenu menu = { textColor, textSelected, view(path), textSize, smallColor, view(smallPath), smallSize, smallSelected,
				{ screen[0], screen[1] } };
			std::vector<std::pair<std::string, std::string>> entries;
			es_carousel_component_template_menu(&menu, &entries, [](void* out, EsText key, EsText value)
			    {
				    auto* list = static_cast<std::vector<std::pair<std::string, std::string>>*>(out);
				    list->emplace_back(std::string(reinterpret_cast<const char*>(key.data), key.length), std::string(reinterpret_cast<const char*>(value.data), value.length)); });

			const std::string textSizeText = std::to_string(es_carousel_component_template_font_size(textSize, screen[0], screen[1]));
			const std::string smallSizeText = std::to_string(es_carousel_component_template_font_size(smallSize, screen[0], screen[1]));
			const std::vector<std::pair<std::string, std::string>> expected = {
				{ "menu.text.color", hexColor(textColor) },
				{ "menu.text.selectedcolor", hexColor(textSelected) },
				{ "menu.text.font.path", path },
				{ "menu.text.font.size", textSizeText },
				{ "menu.textsmall.color", hexColor(smallColor) },
				{ "menu.textsmall.font.path", smallPath },
				{ "menu.textsmall.font.size", smallSizeText },
				{ "menu.textsmall.selectedcolor", hexColor(smallSelected) },
			};
			check(entries == expected, "carousel template menu");
			if (entries != expected)
				return;
		}
	}

	void checkAnimations()
	{
		for (int i = 0; i < 30000; ++i)
		{
			const int time = static_cast<int>(below(2001)) - 1000;
			const int delta = static_cast<int>(below(401)) - 200;
			const EsAnimationDelay delay = es_animation_controller_delay(time, delta);
			int oldTime = 0;
			bool oldWaiting = false;
			oldAnimationDelay(time, delta, oldTime, oldWaiting);
			check(delay.time == oldTime && delay.isWaiting == oldWaiting, "animation delay");

			const int duration = static_cast<int>(below(501)) - 100;
			const bool reverse = below(2) == 0;
			const EsAnimationProgress progress = es_animation_controller_progress(time, duration, reverse);
			const OldAnimationProgress oldProgress = oldAnimationProgress(time, duration, reverse);
			check(sameFloat(progress.value, oldProgress.value) && progress.isFinished == oldProgress.finished, "animation progress");
		}

		for (const auto& value : textPool())
		{
			uint8_t oldAlignment = 1;
			if (value == "left")
				oldAlignment = 0;
			else if (value == "right")
				oldAlignment = 2;
			const int8_t got = es_align_horizontal_from_theme(view(value));
			const uint8_t mapped = got < 0 ? 1 : static_cast<uint8_t>(got);
			check(mapped == oldAlignment, "controller activity alignment");
		}
	}
}   // namespace

int main()
{
	checkLegacyPictures();
	checkLabelFontSizes();
	checkForceMarquees();
	checkGameMedia();
	checkFavoriteBindings();
	checkTileThemeValues();
	checkImageAndVideoProperties();
	checkDefaultPaths();
	checkVideoRules();
	checkCarouselTemplates();
	checkAnimations();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
