#pragma once

// What ControllerActivityComponent and BatteryIndicatorComponent did before their drawing was written in Rust, for the
// parity test.

#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_bars.h"
#include "es_rust_fonts.h"
#include "utils/RustText.h"

#include <string>
#include <utility>
#include <vector>

namespace OldControllerActivity
{
	struct Item
	{
		EsTexture* picture = nullptr;
		unsigned int color = 0;
		int shape = 0;   // 0: none, 1: square, 2: round
		bool hasText = false;
		std::string text;
	};

	struct Cache
	{
		std::string text;
		float x = 0.0f;
		EsDrawnText* cache = nullptr;

		Cache() = default;
		Cache(const Cache&) = delete;
		Cache& operator=(const Cache&) = delete;
		Cache(Cache&& other) noexcept : text(std::move(other.text)), x(other.x), cache(other.cache)
		{
			other.cache = nullptr;
			other.x = 0.0f;
		}
		Cache& operator=(Cache&& other) noexcept
		{
			if (this != &other)
			{
				clear();
				text = std::move(other.text);
				x = other.x;
				cache = other.cache;
				other.cache = nullptr;
				other.x = 0.0f;
			}
			return *this;
		}
		~Cache()
		{
			clear();
		}

		void clear()
		{
			if (cache != nullptr)
			{
				es_drawn_text_close(cache);
				cache = nullptr;
			}
		}
	};

	struct Strip
	{
		EsFont* font = nullptr;
		float spacing = 0.0f;
		int side = 0;
		unsigned int colorShift = 0xFFFFFF99;
		bool debugImage = false;
		std::vector<Cache> caches;

		void clearCaches()
		{
			for (Cache& cache : caches)
				cache.clear();
		}

		void draw(WidgetRecorder& recorder, float parentX, float parentY, float positionX, float positionY, float originX, float originY, float width,
		    float height, bool isVisible, const std::vector<Item>& items)
		{
			if (!isVisible || !recorder.isOnScreen)
				return;

			const float baseX = parentX + positionX - originX * width;
			const float baseY = parentY + positionY - originY * height;
			recorder.drawings.push_back({ 'm', { baseX, baseY }, {} });

			if (debugImage)
				recorder.drawings.push_back({ 'r', { 0.0f, 0.0f, width, height }, { 0xFFFF0090u } });

			std::vector<EsStatusItem> sizes;
			sizes.reserve(items.size());
			float textY = 0.0f;
			for (const Item& item : items)
			{
				float textWidth = -1.0f;
				if (item.hasText)
				{
					const EsTextSize size = es_font_text_size(font, Utils::RustText::view(item.text), 1.0f, 0.0f);
					textWidth = size.width;
					textY = height / 2.0f - size.height / 2.0f;
				}
				sizes.push_back({ textWidth, item.picture != nullptr });
			}

			const float bar[2] = { width, height };
			std::vector<EsStatusPlace> places;
			es_status_place({ sizes.data(), sizes.size() }, bar, spacing, static_cast<uint8_t>(side), &places,
			    [](void* out, const EsStatusPlace* place)
			    { static_cast<std::vector<EsStatusPlace>*>(out)->push_back(*place); });

			caches.resize(items.size());
			for (size_t i = 0; i < items.size(); ++i)
			{
				const Item& item = items[i];
				const EsStatusPlace& place = places[i];
				bool drewPicture = false;
				if (item.picture != nullptr)
				{
					// What TextureResource::bind does, as WidgetRecorder sees it.
					++recorder.bindings;
					recorder.textures.push_back(es_texture_size(item.picture));
					if (recorder.hasTexture)
					{
						const EsArea own = es_texture_own_size(item.picture);
						const float pixels[2] = { own.width, own.height };
						float corners[4];
						if (es_status_picture(place.picture, bar, pixels, corners))
						{
							const float positions[4][2] = {
								{ corners[0], corners[1] },
								{ corners[0], corners[3] },
								{ corners[2], corners[1] },
								{ corners[2], corners[3] },
							};
							const float textures[4][2] = { { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f } };
							Drawing drawing = { 'v', {}, {} };
							for (int vertex = 0; vertex < 4; ++vertex)
							{
								drawing.numbers.insert(drawing.numbers.end(), { positions[vertex][0], positions[vertex][1], textures[vertex][0], textures[vertex][1] });
								drawing.colors.push_back(item.color);
							}
							recorder.drawings.push_back(std::move(drawing));
						}
						drewPicture = true;
					}
				}

				if (!drewPicture)
				{
					if (item.shape == 2)
						recorder.drawings.push_back({ 'o', { place.picture, 0.0f, height, height, height / 2.0f }, { item.color } });
					else if (item.shape == 1)
						recorder.drawings.push_back({ 'r', { place.picture, 0.0f, height, height }, { item.color } });
				}

				if (item.hasText)
				{
					const float x = place.text;
					Cache& cache = caches[i];
					if (cache.cache == nullptr || cache.text != item.text || cache.x != x)
					{
						cache.clear();
						cache.text = item.text;
						cache.x = x;
						const EsTextStyle style = { { x, textY }, width, 1.0f, 0.0f, colorShift, 0 };
						cache.cache = es_font_write(font, Utils::RustText::view(item.text), &style);
					}
					es_drawn_text_set_color(cache.cache, item.color, nullptr);
					es_drawn_text_draw(cache.cache, nullptr, true);
				}
			}
		}
	};
}   // namespace OldControllerActivity
