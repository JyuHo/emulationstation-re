// Compares the rows and the tabs of the menus in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldMenuStrip.h"

#include "ComponentState.h"
#include "es_rust.h"

#include <cstdio>
#include <functional>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	unsigned int color()
	{
		return below(4) == 0 ? 0 : (below(6) == 0 ? 0x11223300 : generator());
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	using Contains = std::function<bool(float, float, float, float)>;

	bool isUnder(void* context, const float* area)
	{
		return (*static_cast<const Contains*>(context))(area[0], area[1], area[2], area[3]);
	}

	template <typename Old>
	struct Strips
	{
		static constexpr bool IS_TABS = std::is_same_v<Old, OldMenuStrip::Tabs>;
		Old old;
		ComponentState now;

		Strips()
		{
			es_strip_init(now.get(), IS_TABS);
			old.mSize = Vector2f(number(900), number(IS_TABS ? 60 : 500));
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			setRows();
			old.mCursor = old.mEntries.empty() ? 0 : below(static_cast<int>(old.mEntries.size()));
			select();
		}

		void setRows()
		{
			old.mEntries.resize(below(12) == 0 ? 0 : 1 + below(20));
			for (auto& row : old.mEntries)
				row = { below(9) == 0 ? 0.0f : number(IS_TABS ? 300 : 90), IS_TABS || below(4) != 0, !IS_TABS && below(5) == 0 };
			// The old one kept a row that was gone, and stopped with an exception once it was clicked
			if (old.mHotRow >= static_cast<int>(old.mEntries.size()))
				old.mHotRow = -1;
			old.mCursor = std::min(old.mCursor, std::max(0, static_cast<int>(old.mEntries.size()) - 1));
			tell();
		}

		void tell()
		{
			std::vector<EsStripRow> rows;
			for (const auto& row : old.mEntries)
				rows.push_back({ row.length, row.selectable, row.group });
			es_strip_set_rows(now.get(), { rows.data(), rows.size() }, old.mCursor);
		}

		void select()
		{
			tell();
			old.updateSelector();
			old.updateCameraOffset();
			es_strip_select(now.get());
		}

		void changeState()
		{
			old.mFocused = below(3) != 0;
			old.mReadOnly = !IS_TABS && below(5) == 0;
			es_strip_set_focused(now.get(), old.mFocused);
			es_strip_set_read_only(now.get(), old.mReadOnly);
			check(es_strip_is_focused(now.get()) == old.mFocused && es_strip_is_read_only(now.get()) == old.mReadOnly, "state");
			old.style = { color(), color(), color(), color(), color(), below(2) == 0 };
			const EsStripStyle style = { old.style.selectorColor, old.style.selectorGradientColor, old.style.bgColor, old.style.separatorColor, old.style.groupSeparatorColor, old.style.selectorGradientHorz };
			es_strip_set_style(now.get(), &style);
		}

		void point()
		{
			const float x = number(900);
			const float y = number(500);
			const Contains contains = [&](float left, float top, float width, float height)
			{ return IS_TABS ? x >= left && x < left + width : y >= top && y < top + height; };
			if (below(6) == 0)
			{
				old.mHotRow = -1;
				es_strip_point(now.get(), nullptr, nullptr);
				return;
			}
			old.hitTest(contains);
			es_strip_point(now.get(), const_cast<Contains*>(&contains), isUnder);
		}

		void checkPlace(const std::string& what)
		{
			check(es_strip_camera(now.get()) == old.mCameraOffset, what + ": camera " + std::to_string(old.mCameraOffset) + " " + std::to_string(es_strip_camera(now.get())));
			check(es_strip_total(now.get()) == old.total(), what + ": length");
		}

		void draw()
		{
			Transform4x4f place = Transform4x4f::Identity();
			place.translate(10.0f, 20.0f);
			now->place.opacity = static_cast<unsigned char>(below(3) == 0 ? 255 : below(256));

			WidgetRecorder recorder;
			const EsWidgetCanvas canvas = recorder.canvas();
			float matrix[16];
			int32_t seen[2] = {};
			const Transform4x4f parent = place;
			if (es_widget_render(now.get(), &parent.r0().x(), &canvas, matrix))
			{
				recorder.drawings.push_back({ 'c', { matrix[12], matrix[13] }, {} });
				es_strip_seen(now.get(), seen);
				if (IS_TABS)
					es_strip_render_selector(now.get(), matrix, &canvas);
				es_widget_render_over(now.get(), matrix, &canvas);
			}
			drawOld(place, seen);
			check(old.drawings == recorder.drawings, IS_TABS ? "drawing of tabs" : "drawing of rows");
			old.drawings.clear();
		}

		void drawOld(const Transform4x4f& place, const int32_t* seen)
		{
			if constexpr (IS_TABS)
				check(old.render(place, 1280.0f) == seen[1] && seen[0] == 0, "tabs on the screen");
			else
			{
				const bool showsMouse = below(2) == 0;
				const auto looks = old.render(place, now->place.opacity, showsMouse);
				check(static_cast<int>(looks.size()) == seen[1] - seen[0], "rows on the screen");
				for (const auto& [row, look] : looks)
					check(row >= seen[0] && row < seen[1] && es_strip_look(now.get(), row, showsMouse) == look, "look of a row");
			}
		}
	};

	void mouse(Strips<OldMenuStrip::List>& list)
	{
		OldMenuStrip::List& old = list.old;
		EsComponent* now = list.now.get();
		const int y = below(500);
		const int row = es_strip_press(now, y);
		check(row == old.mHotRow, "row under the mouse");
		old.press(y);
		if (row >= 0)
		{
			const float camera = es_strip_camera(now);
			list.tell();
			es_strip_select(now);
			es_strip_set_camera(now, camera);
		}
		list.checkPlace("press");

		for (int moves = below(3); moves > 0; --moves)
		{
			const int to = below(500);
			old.drag(to);
			es_strip_drag(now, to);
			list.checkPlace("drag");
		}
		if (below(3) == 0)
			list.point();
		// Without a row, the old one clicked only when nothing was selected
		check(old.release() == es_strip_release(now), "click");
		es_strip_drag(now, 0);
		list.checkPlace("after the click");
	}

	void rows()
	{
		Strips<OldMenuStrip::List> list;
		OldMenuStrip::List& old = list.old;
		for (int i = 0; i < 8; ++i)
		{
			list.changeState();
			switch (below(5))
			{
			case 0:
				// The bar stays where it was until the cursor moves
				list.setRows();
				old.updateCameraOffset();
				es_strip_follow(list.now.get());
				break;
			case 1:
				mouse(list);
				break;
			case 2:
			{
				const int by = below(13) - 6;
				const int before = old.mCursor;
				const int row = es_strip_wheel(list.now.get(), by);
				const bool isMoved = old.onMouseWheel(by);
				check(isMoved ? row == old.mCursor : (row == -1 && old.mCursor == before), "wheel");
				list.select();
				break;
			}
			case 3:
				if (!old.mEntries.empty())
					old.mCursor = below(static_cast<int>(old.mEntries.size()));
				list.select();
				break;
			default:
				list.point();
			}
			list.checkPlace("rows");
			list.draw();
		}
	}

	void tabs()
	{
		Strips<OldMenuStrip::Tabs> tabs;
		OldMenuStrip::Tabs& old = tabs.old;
		for (int i = 0; i < 6; ++i)
		{
			tabs.changeState();
			if (below(3) == 0 && !old.mEntries.empty())
			{
				old.mCursor = below(static_cast<int>(old.mEntries.size()));
				tabs.select();
			}
			tabs.point();
			check(es_strip_press(tabs.now.get(), 0) == old.mHotRow, "tab under the mouse");
			tabs.checkPlace("tabs");
			tabs.draw();
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		rows();
		tabs();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
