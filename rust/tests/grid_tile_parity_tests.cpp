// Compares the tiles of the grids in Rust with the C++ code they replaced: GridTileComponent (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "WidgetRecorder.h"
#include "es_rust.h"
#include "reference/OldTile.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float size(int limit)
	{
		return static_cast<float>(below(limit * 7)) / 7.0f;
	}

	// From 0 to 1, that are there often
	float part()
	{
		return below(6) == 0 ? static_cast<float>(below(2)) : static_cast<float>(below(1000)) / 999.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	bool same(const Vector2f& old, const float* now)
	{
		return old.x() == now[0] && old.y() == now[1];
	}

	struct Tiles
	{
		OldTile::Tile old;
		OldTile::Properties* const looks[3] = { &old.mDefaultProperties, &old.mSelectedProperties, &old.mVideoPlayingProperties };
		ComponentState now;
		EsTileOptions* options = es_tile_init(now.get());

		Tiles()
		{
			const float first[2] = { size(900), size(900) };
			es_tile_reset(now.get(), first);
			old.mDefaultProperties.Size = Vector2f(first[0], first[1]);
			old.mSelectedProperties.Size = old.mDefaultProperties.Size * 1.2f;
			old.mDefaultProperties.Images[0].color = old.mDefaultProperties.Images[0].colorEnd = 0xFFFFFFDD;
			old.mSelectedProperties.look = 1;
			old.mVideoPlayingProperties = old.mSelectedProperties;
			old.mVideoPlayingProperties.look = 2;
			for (int look = 0; look < 3; ++look)
			{
				for (auto& image : looks[look]->Images)
					image.customShader = look;
				if (below(4) != 0)
					applyTheme(look);
			}
			old.mLabelMerged = options->isLabelMerged = below(3) == 0;
			old.mIsDefaultImage = options->isDefaultPicture = below(3) == 0;
			options->hasTemplate = below(20) == 0;

			for (int i = 0; i < 2; ++i)
				now->place.position[i] = old.mPosition[i] = size(2000);
		}

		void set(Vector2f& number, float* rust, float x, float y)
		{
			number = Vector2f(x, y);
			rust[0] = x;
			rust[1] = y;
		}

		void applyTheme(int kind)
		{
			auto& look = *looks[kind];
			EsTileLook& rust = options->looks[kind];
			if (below(2) == 0)
				set(look.Size, rust.size, size(900), size(900));
			if (below(2) == 0)
			{
				look.Padding = below(4) == 0 ? Vector4f(0, 0, 0, 0) : Vector4f(size(40), size(40), size(40), size(40));
				std::copy_n(&look.Padding.x(), 4, rust.padding);
			}
			rust.isAroundPicture = below(2) == 0;
			look.SelectionMode = rust.isAroundPicture ? "image" : "";

			if (below(3) != 0)
			{
				auto& label = look.Label;
				label.Loaded = rust.label.isThere = true;
				label.Visible = rust.label.isVisible = below(4) != 0;
				if (below(2) == 0)
					set(label.pos, rust.label.place, part(), part());
				if (below(2) == 0)
					set(label.size, rust.label.size, below(4) == 0 ? 0.0f : part(), part());
				label.color = rust.label.color = generator();
				label.backColor = rust.label.backColor = generator();
				label.glowColor = rust.label.glowColor = generator();
				label.glowSize = rust.label.glowSize = size(5);
				label.fontSize = rust.label.fontSize = part();
				label.autoScroll = rust.label.autoScroll = below(2) == 0;
			}
			for (int i = 0; i < ES_TILE_PICTURES; ++i)
			{
				static const char* const MODES[] = { "maxSize", "minSize", "size", "other" };
				auto& image = look.Images[i];
				EsTilePictureLook& picture = rust.pictures[i];
				if (below(3) == 0)
					continue;
				image.Loaded = picture.isThere = below(4) != 0;
				picture.fit = static_cast<EsTileFit>(below(4));
				image.sizeMode = MODES[picture.fit];
				set(image.pos, picture.place, part(), part());
				set(image.size, picture.size, part(), part());
				set(image.origin, picture.origin, part(), part());
				set(image.reflexion, picture.reflection, part(), part());
				image.color = picture.color = generator();
				image.colorEnd = picture.colorEnd = generator();
				image.roundCorners = picture.roundCorners = part();
			}
		}

		void setVideo()
		{
			old.hasVideo = below(3) != 0;
			old.isPlaying = old.hasVideo && below(3) != 0;
			old.isFading = old.isPlaying && below(2) == 0;
			old.fade = part();
			old.ALLOWANIMATIONS = below(4) != 0;
			const EsTileVideo video = { old.hasVideo, old.isPlaying, old.isFading, old.fade, old.ALLOWANIMATIONS };
			es_tile_watch(now.get(), &video);
		}

		void select()
		{
			old.mSelected = below(3) != 0;
			const bool isMoving = old.mSelected && below(2) == 0;
			old.mAnimPosition = isMoving ? Vector2f(below(8) == 0 ? 0.0f : size(2000), below(8) == 0 ? 0.0f : size(2000)) : Vector2f(0, 0);
			es_tile_select(now.get(), old.mSelected, isMoving ? &old.mAnimPosition.x() : nullptr);
			check(es_tile_is_selected(now.get()) == old.mSelected, "whether it is selected");
		}

		void setZoom()
		{
			const float time = part();
			const bool isGoing = below(2) == 0;
			float zoom = time;
			if (isGoing && old.mSelected)
				zoom = OldTile::Tile::ease(time);
			else if (isGoing)
				zoom = 1.0 - OldTile::Tile::ease(time);
			const bool isChanged = isGoing ? es_tile_go(now.get(), time) : es_tile_set_zoom(now.get(), time);
			check(isChanged == (zoom != old.mSelectedZoomPercent), "whether the zoom changes");
			old.mSelectedZoomPercent = zoom;
		}

		void checkLook(const OldTile::Properties& look, const EsTileCurrent& current)
		{
			const EsTileLook& rust = current.look;
			check(same(look.Size, rust.size) && std::equal(&look.Padding.x(), &look.Padding.x() + 4, rust.padding), "the size of a look");
			check(current.kind == look.look && rust.isAroundPicture == (look.SelectionMode == "image"), "the kind of a look");

			const auto& label = look.Label;
			check(same(label.pos, rust.label.place) && same(label.size, rust.label.size), "the place of a label");
			check(label.color == rust.label.color && label.backColor == rust.label.backColor && label.glowColor == rust.label.glowColor, "the colors of a label");
			check(label.glowSize == rust.label.glowSize && label.fontSize == rust.label.fontSize && label.autoScroll == rust.label.autoScroll, "the font of a label");
			check(label.Loaded == rust.label.isThere && label.Visible == rust.label.isVisible, "whether a label is there");

			for (int i = 0; i < ES_TILE_PICTURES; ++i)
			{
				static const char* const MODES[] = { "maxSize", "minSize", "size", "other" };
				const auto& image = look.Images[i];
				const EsTilePictureLook& picture = rust.pictures[i];
				check(same(image.pos, picture.place) && same(image.size, picture.size) && same(image.origin, picture.origin) && same(image.reflexion, picture.reflection), "the place of a picture");
				check(image.color == picture.color && image.colorEnd == picture.colorEnd && image.roundCorners == picture.roundCorners, "the colors of a picture");
				check(image.sizeMode == MODES[picture.fit] && image.Loaded == picture.isThere && image.customShader == current.shaders[i], "how a picture is drawn");
			}
		}

		// GridTileComponent::resize
		void resize()
		{
			const OldTile::Properties look = old.getCurrentProperties();
			const EsTileCurrent current = *es_tile_update(now.get());
			checkLook(look, current);

			old.place(look);
			std::copy_n(current.look.size, 2, now->place.size);
			check(same(old.imageOffset, current.places.place) && same(old.imageSize, current.places.size) && current.places.labelHeight == old.labelHeight, "the room of the picture");

			// The picture can find its own size
			if (below(2) == 0)
			{
				const float area[4] = { size(500), size(500), below(5) == 0 ? 0.0f : size(500), size(500) };
				old.imageOffset = Vector2f(area[0], area[1]);
				old.imageSize = Vector2f(area[2], area[3]);
				es_tile_set_picture(now.get(), area);
			}
			const EsTilePlaces& places = *es_tile_places(now.get());
			check(same(old.imageOffset, places.place) && same(old.imageSize, places.size), "the picture once it has its size");

			const float picture[4] = { size(500), size(500), size(500), size(500) };
			float expected[4] = {};
			float area[4] = {};
			const bool hasLabel = old.label(look, picture, expected);
			check(es_tile_label(now.get(), picture, area) == hasLabel && std::equal(area, area + 4, expected), "the label");
			old.video(look, expected);
			es_tile_video(now.get(), area);
			check(std::equal(area, area + 4, expected), "the video");
			const bool hasPicture = below(5) != 0;
			const int opacity = old.background(look, hasPicture, expected);
			check(es_tile_background(now.get(), hasPicture, area) == opacity && std::equal(area, area + 4, expected), "the background");
		}

		void draw()
		{
			// The old code cut the picture as if it did not play yet while it appeared without animation
			const bool isShownAtOnce = old.isFading && !old.ALLOWANIMATIONS;
			const bool wasFading = std::exchange(old.isFading, old.isFading && !isShownAtOnce);
			const OldTile::Properties& look = old.getCurrentProperties(false);
			old.isFading = wasFading;

			static const char* const MODES[] = { "maxSize", "minSize", "size", "other" };
			check(look.Images[0].sizeMode == MODES[es_tile_fit(now.get())], "how the picture takes its size");

			WidgetRecorder recorder;
			recorder.isOnScreen = below(6) != 0;
			const bool isTurned = below(6) == 0;
			now->place.rotation = isTurned ? 0.5f : 0.0f;
			now->isMoved = true;
			const float parent[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 20, 0, 1 };
			const EsWidgetCanvas canvas = recorder.canvas();
			float place[16];
			const bool isDrawn = es_widget_render(now.get(), parent, &canvas, place);
			check(isDrawn == (recorder.isOnScreen || isTurned), "whether it is drawn");
			if (!isDrawn || isTurned)
				return;

			std::vector<Drawing> drawings;
			float cut[4];
			const bool isCut = !options->hasTemplate && old.cut(look, Vector2f(place[12], place[13]), cut);
			if (isCut)
				drawings.push_back({ '[', { cut, cut + 4 }, {} });
			check(drawings == recorder.drawings, "the part of the screen of the picture");
			check(es_tile_end_picture(now.get(), false) == (isCut && !old.mLabelMerged), "the end of this part before the label");
			check(es_tile_end_picture(now.get(), true) == (isCut && old.mLabelMerged), "the end of this part after the label");
		}
	};
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
	{
		Tiles tiles;
		for (int change = 0; change < 4; ++change)
		{
			tiles.setVideo();
			if (below(2) == 0)
				tiles.select();
			tiles.setZoom();
			tiles.resize();
			tiles.draw();
		}
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
