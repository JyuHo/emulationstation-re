// Compares the lists of the games in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTextList.h"

#include "ComponentState.h"
#include "es_rust.h"
#include "es_rust_text_list.h"

#include <cstdio>
#include <functional>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	using Contains = std::function<bool(float, float)>;

	bool isUnder(void* context, const float* area)
	{
		return (*static_cast<const Contains*>(context))(area[1], area[3]);
	}

	struct Lists
	{
		OldTextList::List old;
		ComponentState now;
		EsTextListOptions* options;
		std::vector<Vector2f> sizes;

		Lists()
		    : options(es_text_list_init(now.get()))
		{
			for (int i = 0; i < 5; ++i)
				sizes.emplace_back(number(900), number(60));
			// The rows are found with the mouse by adding their heights in the old code: in Rust, as where they are drawn.
			// These heights are exact both ways
			old.mSize = Vector2f(number(900), static_cast<float>(32 * (1 + below(20))));
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			checkDefaults();
			setOptions();
			old.count = below(12) == 0 ? 0 : 1 + below(60);
			old.mCursor = old.count == 0 ? 0 : below(old.count);
			moveCursor();
		}

		void checkDefaults()
		{
			check(options->colors[0] == old.mColors[0] && options->colors[1] == old.mColors[1] && options->selector == old.mSelectorColor && options->selectorEnd == old.mSelectorColorEnd && options->selected == old.mSelectedColor, "default colors");
			check(options->alignment == old.mAlignment - 1 && options->lines == old.mLineCount && options->lineSpacing == old.mLineSpacing && options->margin == 0.0f && options->selectorTop == 0.0f, "default place");
			check(options->isHorizontal && !options->hasExtra && !options->hasExtraSelected && !options->hasTemplates && !options->isPointed, "default choices");
		}

		void setOptions()
		{
			const int8_t alignment = static_cast<int8_t>(below(3) - 1);
			old.mAlignment = alignment + 1;
			options->alignment = alignment;
			old.mLineCount = options->lines = below(2) == 0 ? below(3) - 1 : 1 << below(5);
			old.fontHeight = options->letters = static_cast<float>(8 + below(160)) / 4.0f;
			old.mLineSpacing = options->lineSpacing = static_cast<float>(4 + below(5)) / 4.0f;
			old.mHorizontalMargin = options->margin = below(3) == 0 ? 0.0f : number(40);
			old.mSelectorHeight = options->selectorHeight = number(60);
			old.mSelectorOffsetY = options->selectorTop = number(20) - 10.0f;
			old.mSelectorColor = options->selector = generator();
			old.mSelectorColorEnd = options->selectorEnd = generator();
			old.mSelectorColorGradientHorizontal = options->isHorizontal = below(2) == 0;
			old.mSelectedColor = options->selected = below(3) == 0 ? 0 : generator();
			old.mBonusColor = options->extra = generator();
			old.mHasBonusColor = options->hasExtra = below(2) == 0;
			old.mBonusSelectedColor = options->extraSelected = generator();
			old.mHasBonusSelectedColor = options->hasExtraSelected = below(2) == 0;
			old.mColors[0] = options->colors[0] = generator();
			old.mColors[1] = options->colors[1] = generator();
			old.hasTemplates = options->hasTemplates = below(3) == 0;
			check(es_text_list_row_height(now.get()) == old.getRowHeight(), "height of a row");
		}

		void tell()
		{
			es_text_list_set_rows(now.get(), static_cast<size_t>(old.count), old.mCursor);
		}

		// As TextListComponent::onCursorChanged
		void select()
		{
			tell();
			es_text_list_stop_text(now.get());
			es_text_list_follow(now.get());
		}

		void moveCursor()
		{
			old.onCursorChanged();
			select();
		}

		void point()
		{
			const float y = number(640);
			const Contains contains = [&](float top, float height)
			{ return y >= top && y < top + height; };
			if (below(6) == 0)
			{
				old.mHotRow = -1;
				es_text_list_point(now.get(), nullptr, nullptr);
				return;
			}
			old.hitTest(contains);
			es_text_list_point(now.get(), const_cast<Contains*>(&contains), isUnder);
		}

		void mouse()
		{
			const int y = below(640);
			const int row = es_text_list_press(now.get(), y);
			check(row == old.mHotRow, "row under the mouse");
			old.press(y);
			if (row >= 0)
			{
				const float camera = es_text_list_camera(now.get());
				select();
				es_text_list_set_camera(now.get(), camera);
			}
			for (int i = below(4); i > 0; --i)
			{
				if (below(2) == 0)
				{
					const int elapsed = below(900);
					check(old.hold(elapsed) == es_text_list_is_kept(now.get(), elapsed), "button that is kept");
				}
				else if (below(2) == 0)
				{
					const int to = below(640);
					old.drag(to);
					es_text_list_drag(now.get(), to);
				}
				else
					point();
				checkCamera("mouse");
			}
			if (below(4) == 0)
			{
				old.mTimeHoldingButton = -1;
				es_text_list_stop_press(now.get());
				check(old.hold(2000) == es_text_list_is_kept(now.get(), 2000), "button that is not kept any more");
			}
			check(old.release() == es_text_list_release(now.get()), "click");
			check(!es_text_list_is_kept(now.get(), 2000), "button once it is released");
		}

		void checkCamera(const std::string& what)
		{
			check(es_text_list_camera(now.get()) == old.mCameraOffset, "place of the list, " + what);
		}

		void moveText()
		{
			const int elapsed = below(4000);
			const float letters = 10.0f + number(60);
			const float length = sizes[old.mCursor % sizes.size()].x();
			OldText::goAround(old.mMarquee, elapsed, length, old.mSize.x() - old.mHorizontalMargin * 2, letters, 3000.0f, false);
			es_text_list_move_text(now.get(), elapsed, length, letters);
		}

		void draw()
		{
			Transform4x4f place = Transform4x4f::Identity();
			place.translate(10.0f, 20.0f);
			now->place.opacity = static_cast<unsigned char>(below(3) == 0 ? 255 : below(256));
			WidgetRecorder recorder;
			recorder.isOnScreen = below(9) != 0;
			options->isPointed = below(4) == 0;
			old.render(place, now->place.opacity, recorder.isOnScreen, options->isPointed, sizes);

			const EsWidgetCanvas canvas = recorder.canvas();
			float matrix[16];
			std::vector<int> rows;
			if (es_widget_render(now.get(), &place.r0().x(), &canvas, matrix))
			{
				int32_t seen[2];
				es_text_list_seen(now.get(), seen);
				for (int row = seen[0]; row < seen[1]; ++row)
				{
					rows.push_back(row);
					es_text_list_draw_bar(now.get(), static_cast<size_t>(row), matrix, &canvas);
				}
				es_widget_render_over(now.get(), matrix, &canvas);
			}
			check(old.drawings == recorder.drawings, "drawing");
			checkTexts(rows);
			old.drawings.clear();
			old.texts.clear();
			old.tops.clear();
		}

		void checkTexts(const std::vector<int>& rows)
		{
			check(rows.size() == old.texts.size(), "rows on the screen");
			for (size_t i = 0; i < std::min(rows.size(), old.texts.size()); ++i)
			{
				const OldTextList::Text& text = old.texts[i];
				const auto row = static_cast<size_t>(rows[i]);
				EsRowText result;
				es_text_list_text(now.get(), row, &sizes[row % sizes.size()].x(), row % 2, &result);
				check(text.row == rows[i] && old.tops[i].second == es_text_list_top(now.get(), row), "top of a row");
				check(text.color == result.color && text.hasBonus == result.hasExtra && (!text.hasBonus || text.bonus == result.extra), "colors of a text");
				check(text.place == Vector2f(result.place[0], result.place[1]), "place of a text");
				check(text.repeated == result.isRepeated && (!text.repeated || text.again == result.again), "text that follows its end");
			}
		}
	};

	void lists()
	{
		Lists lists;
		OldTextList::List& old = lists.old;
		for (int i = 0; i < 8; ++i)
		{
			switch (below(5))
			{
			case 0:
				lists.setOptions();
				old.updateCameraOffset();
				lists.tell();
				es_text_list_follow(lists.now.get());
				break;
			case 1:
				old.mCursor = old.count == 0 ? 0 : below(old.count);
				lists.moveCursor();
				break;
			case 2:
				lists.point();
				lists.mouse();
				break;
			case 3:
				lists.point();
				break;
			default:
				lists.moveText();
			}
			lists.checkCamera("change");
			lists.draw();
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
		lists();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
