// Compares the remaining rules of the components and menus moved to Rust (es_rust_core_components_a.h)
// with the C++ code they replaced (GuiComponent*.cpp, ComponentList*.cpp, ComponentTab*.cpp,
// ComponentGrid*.cpp, MenuComponent*.cpp, MultiLineMenuEntry.cpp, ScrollbarComponent.cpp,
// StackPanelComponent.cpp). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_render.h"
#include "es_rust_component.h"
#include "es_rust_widget.h"
#include "es_rust_table.h"
#include "es_rust_core_components_a.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261231);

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
			std::printf("FAILED %s\n", what.c_str());
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) && std::isnan(b))
			return true;
		return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
	}

	bool same2(const float a[2], const float b[2])
	{
		return sameFloat(a[0], b[0]) && sameFloat(a[1], b[1]);
	}

	bool same4(const float a[4], const float b[4])
	{
		return sameFloat(a[0], b[0]) && sameFloat(a[1], b[1]) && sameFloat(a[2], b[2]) && sameFloat(a[3], b[3]);
	}

	float randomFloat()
	{
		return static_cast<float>(below(2001) - 1000) / 64.0f;
	}

	std::pair<float, float> randomPair()
	{
		return { randomFloat(), randomFloat() };
	}

	EsText asText(const std::string& value)
	{
		return { reinterpret_cast<const uint8_t*>(value.data()), value.size() };
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	bool oldClipEmpty(const float clip[4])
	{
		return clip[0] == 0.0f && clip[1] == 0.0f && clip[2] == 0.0f && clip[3] == 0.0f;
	}

	void testGeometryAndClip()
	{
		for (int i = 0; i < 500; ++i)
		{
			const auto position = randomPair();
			const auto size = randomPair();
			const auto origin = randomPair();
			float got[2];
			es_components_center(&position.first, &size.first, &origin.first, got);
			const float expected[2] = { position.first - (size.first * origin.first) + size.first / 2.0f,
				position.second - (size.second * origin.second) + size.second / 2.0f };
			check(same2(got, expected), "center");
		}

		const float oldArea[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
		const float newArea[4] = { 1.0f, 2.0f, 3.0f, 5.0f };
		check(es_components_relayout_children(true, oldArea, newArea), "relayout children");
		check(!es_components_relayout_children(false, oldArea, newArea), "no children");
		check(!es_components_relayout_children(true, oldArea, oldArea), "same client");

		const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		const float clip[4] = { 1.0f, 2.0f, 3.0f, 4.0f };
		check(es_components_clip_action(true, zero, true) == ES_COMPONENT_CLIP_CHILDREN, "clip children first");
		check(es_components_clip_action(false, clip, false) == ES_COMPONENT_CLIP_RECT, "clip rect");
		check(es_components_clip_action(false, clip, true) == ES_COMPONENT_CLIP_NONE, "launch transition hides the clip");
		check(es_components_clip_action(false, zero, false) == ES_COMPONENT_CLIP_NONE, "empty clip");
		check(es_components_custom_clip_active(clip, false), "custom clip active");
		check(!es_components_custom_clip_active(clip, true), "no custom clip during launch");
		check(!es_components_custom_clip_active(zero, false), "empty custom clip");
		check(oldClipEmpty(zero), "old empty clip");
	}

	void testThemeValues()
	{
		for (int i = 0; i < 300; ++i)
		{
			const auto value = randomPair();
			const auto offset = randomPair();
			const auto scale = randomPair();
			float got[2];
			es_components_theme_pos(&value.first, &offset.first, &scale.first, got);
			const float expected[2] = { value.first * scale.first + offset.first, value.second * scale.second + offset.second };
			check(same2(got, expected), "theme position");

			const float axis = es_components_theme_axis(value.first, offset.first, scale.first);
			check(sameFloat(axis, value.first * scale.first + offset.first), "theme axis");

			const float one = es_components_theme_scaled(value.first, scale.first);
			check(sameFloat(one, value.first * scale.first), "theme scaled");

			es_components_theme_scaled_pair(&value.first, &scale.first, got);
			const float scaledExpected[2] = { value.first * scale.first, value.second * scale.second };
			check(same2(got, scaledExpected), "theme scaled pair");

			float padding[4] = { randomFloat() / 128.0f, randomFloat() / 128.0f, randomFloat() / 128.0f, randomFloat() / 128.0f };
			if (i % 7 == 0)
				padding[2] = 1.5f;
			float padded[4];
			es_components_theme_padding(padding, &scale.first, padded);
			const bool parts = std::fabs(padding[0]) < 1.0f && std::fabs(padding[1]) < 1.0f && std::fabs(padding[2]) < 1.0f && std::fabs(padding[3]) < 1.0f;
			const float paddedExpected[4] = { parts ? padding[0] * scale.first : padding[0], parts ? padding[1] * scale.second : padding[1],
				parts ? padding[2] * scale.first : padding[2], parts ? padding[3] * scale.second : padding[3] };
			check(same4(padded, paddedExpected), "theme padding");
		}

		for (uint32_t flags = 0; flags < 32; ++flags)
		{
			for (int has = 0; has < 2; ++has)
			{
				check(es_components_theme_origin_applies(flags, has != 0) == (has != 0 && ((flags & (1u << 3)) != 0 || ((flags & (1u << 1)) != 0 && (flags & (1u << 2)) != 0))), "origin applies values");
				for (int value = 0; value < 2; ++value)
				{
					check(es_components_theme_z_index(flags, has != 0, 4.0f, 1.0f) == (((flags & (1u << 13)) != 0 && has != 0) ? 4.0f : 1.0f), "z index");
					check(es_components_theme_visible(flags, has != 0, value != 0, false) == (((flags & (1u << 15)) != 0) ? (!has || value != 0) : false), "visible from false");
					check(es_components_theme_visible(flags, has != 0, value != 0, true) == (((flags & (1u << 15)) != 0) ? (!has || value != 0) : true), "visible from true");
				}
				check(es_components_theme_clip_children(has != 0, false, true) == (has != 0 ? false : true), "clip children keeps");
				check(es_components_theme_clip_children(has != 0, true, false) == (has != 0 ? true : false), "clip children sets");
			}
		}

		for (float fraction : { 0.0f, 0.1f, 0.25f, 0.5f, 0.75f, 0.999f, 1.0f })
		{
			const uint8_t expected = static_cast<uint8_t>(fraction * 255.0);
			check(es_components_theme_opacity(fraction) == expected, "theme opacity");
		}

		const float screen[2] = { 1280.0f, 720.0f };
		for (uint32_t flags = 0; flags < 8; ++flags)
			for (int has = 0; has < 2; ++has)
			{
				const float value[4] = { 0.1f, 0.2f, 0.3f, 0.4f };
				float got[4];
				es_components_theme_clip_rect(flags, has != 0, value, screen, got);
				float expected[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				if ((flags & (1u << 1)) != 0 && has != 0)
				{
					expected[0] = value[0] * screen[0];
					expected[1] = value[1] * screen[1];
					expected[2] = value[2] * screen[0];
					expected[3] = value[3] * screen[1];
				}
				check(same4(got, expected), "theme clip rect");
			}
	}

	void testMouseAndActions()
	{
		for (int visible = 0; visible < 2; ++visible)
			for (int contains = 0; contains < 2; ++contains)
				for (int was = 0; was < 2; ++was)
				{
					const EsComponentHover got = es_components_hover(visible != 0, contains != 0, was != 0);
					const bool oldOver = visible != 0 && contains != 0;
					uint8_t events = 0;
					if (!visible)
					{
						if (was)
							events = ES_COMPONENT_HOVER_LEAVE;
					}
					else if (contains)
					{
						events = ES_COMPONENT_HOVER_MOVE;
						if (!was)
							events |= ES_COMPONENT_HOVER_ENTER;
					}
					else if (was)
						events = ES_COMPONENT_HOVER_LEAVE;
					check(got.isOver == oldOver && got.events == events, "mouse hover");
				}

		check(es_components_action(asText("none"), false) == ES_COMPONENT_ACTION_HANDLED, "action none is handled");
		check(es_components_action(asText("back"), true) == ES_COMPONENT_ACTION_FORWARD, "action with parent forwards");
		check(es_components_action(asText("back"), false) == ES_COMPONENT_ACTION_IGNORED, "action without parent ignored");

		for (int button = -1; button < 4; ++button)
			for (int hasAction = 0; hasAction < 2; ++hasAction)
				for (int pressed = 0; pressed < 2; ++pressed)
					for (int wasPressed = 0; wasPressed < 2; ++wasPressed)
						for (int over = 0; over < 2; ++over)
						{
							const EsComponentClick got = es_components_click(button, hasAction != 0, pressed != 0, wasPressed != 0, over != 0);
							EsComponentClick expected = ES_COMPONENT_CLICK_IGNORED;
							if (button == 1 && hasAction)
							{
								if (pressed)
									expected = ES_COMPONENT_CLICK_CAPTURED;
								else if (wasPressed)
									expected = over ? ES_COMPONENT_CLICK_RELEASED_AND_ACTED : ES_COMPONENT_CLICK_RELEASED;
								else
									expected = ES_COMPONENT_CLICK_CONSUMED;
							}
							check(got == expected, "mouse click effect");
						}

		for (int button = -1; button < 4; ++button)
			for (int pressed = 0; pressed < 2; ++pressed)
				for (int capture = 0; capture < 2; ++capture)
				{
					const EsComponentListMouse got = es_components_list_mouse(button, pressed != 0, capture != 0);
					const EsComponentListMouse expected = button != 1 ? ES_COMPONENT_LIST_MOUSE_IGNORED
					    : pressed                                     ? ES_COMPONENT_LIST_MOUSE_PRESS
					    : capture                                     ? ES_COMPONENT_LIST_MOUSE_RELEASE
					                                                  : ES_COMPONENT_LIST_MOUSE_CONSUMED;
					check(got == expected, "list mouse click");
				}

		for (const std::string& name : { std::string("color_binding"), std::string("a_bindingb_binding"), std::string("_binding"), std::string("color"),
		         std::string("a_bindingb"), std::string(""), std::string("x_binding_binding_binding") })
		{
			std::string got;
			const bool isName = es_components_binding_name(asText(name), &got, append);
			const bool ends = name.size() >= 8 && name.compare(name.size() - 8, 8, "_binding") == 0;
			std::string expected;
			if (ends)
			{
				expected = name;
				for (size_t at = expected.find("_binding"); at != std::string::npos; at = expected.find("_binding", at))
					expected.erase(at, 8);
			}
			check(isName == ends && got == expected, "binding name " + name);
		}

		check(es_components_sound_property(asText("sound")), "sound property");
		check(!es_components_sound_property(asText("sound_binding")), "not a sound property");
		check(es_components_child_skipped(asText("shader")), "child shader skipped");
		check(!es_components_child_skipped(asText("text")), "child text kept");

		for (unsigned int mask = 0; mask < 256; ++mask)
		{
			const bool p = (mask & 1) != 0, x = (mask & 2) != 0, y = (mask & 4) != 0, s = (mask & 8) != 0, min = (mask & 16) != 0, max = (mask & 32) != 0, w = (mask & 64) != 0, h = (mask & 128) != 0;
			// The old code checked "w" twice, without changing the condition.
			uint8_t expected = 0;
			if (!p && !x && !y)
				expected |= 1;
			if (!s && !min && !max && !w && !h)
				expected |= 2;
			check(es_components_child_defaults(p, x, y, s, min, max, w, h) == expected, "child defaults");
		}

		for (int visible = 0; visible < 2; ++visible)
			for (uint32_t type = 0; type < 6; ++type)
				for (int bindings = 0; bindings < 2; ++bindings)
				{
					uint8_t expected = 0;
					if (visible)
						expected = static_cast<uint8_t>(1 | ((type == 3 || bindings) ? 2 : 0));
					check(es_components_extra_child_visit(visible != 0, type, bindings != 0) == expected, "extra child visit");
				}

		for (const std::string& tag : { std::string("GuiMenu"), std::string("GuiLoading"), std::string(""), std::string("guiLoading") })
			for (int current = 0; current < 2; ++current)
				check(es_components_help_updates_current(current != 0, asText(tag)) == (current != 0 && tag != "GuiLoading"), "help updates current");
	}

	std::vector<EsText> asViews(const std::vector<std::string>& texts)
	{
		std::vector<EsText> views;
		views.reserve(texts.size());
		for (const std::string& value : texts)
			views.push_back(asText(value));
		return views;
	}

	void testPromptsAndLists()
	{
		static const char* keys[] = { "up/down", "up/down/left/right", "left/right", "a", "" };
		for (int round = 0; round < 500; ++round)
		{
			std::vector<std::string> prompts;
			const int count = below(4);
			for (int i = 0; i < count; ++i)
				prompts.push_back(keys[below(std::size(keys))]);
			const std::vector<EsText> views = asViews(prompts);
			const size_t items = static_cast<size_t>(below(6));
			bool oldList = false;
			if (items > 1)
			{
				oldList = true;
				for (const std::string& prompt : prompts)
					if (prompt == "up/down" || prompt == "up/down/left/right")
					{
						oldList = false;
						break;
					}
			}
			check(es_components_list_move_prompt(items, { views.data(), views.size() }) == oldList, "list move prompt");

			const int width = below(5) - 1;
			const int height = below(5) - 1;
			bool vert = height > 1;
			bool horiz = width > 1;
			for (const std::string& prompt : prompts)
			{
				if (prompt == "up/down/left/right")
				{
					horiz = false;
					vert = false;
					break;
				}
				else if (prompt == "up/down")
					vert = false;
				else if (prompt == "left/right")
					horiz = false;
			}
			const EsComponentMovePrompt expected = horiz && vert ? ES_COMPONENT_MOVE_PROMPT_ALL
			    : horiz                                          ? ES_COMPONENT_MOVE_PROMPT_LEFT_RIGHT
			    : vert                                           ? ES_COMPONENT_MOVE_PROMPT_UP_DOWN
			                                                     : ES_COMPONENT_MOVE_PROMPT_NONE;
			check(es_components_grid_move_prompt(width, height, { views.data(), views.size() }) == expected, "grid move prompt");
		}

		for (int round = 0; round < 500; ++round)
		{
			std::vector<float> heights;
			const int count = below(6);
			for (int i = 0; i < count; ++i)
				heights.push_back(randomFloat());
			float expectedHeight = 0.0f;
			if (count == 1)
				expectedHeight = heights[0];
			else if (count > 1)
				for (float height : heights)
					if (height > expectedHeight)
						expectedHeight = height;
			check(sameFloat(es_components_list_row_height({ heights.data(), heights.size() }), expectedHeight), "list row height");

			float expectedWidth = 0.0f;
			for (float width : heights)
				if (width > expectedWidth)
					expectedWidth = width;
			check(sameFloat(es_components_tab_width({ heights.data(), heights.size() }), expectedWidth), "tab width");

			float expectedSum = 0.0f;
			for (float value : heights)
				expectedSum += value;
			check(sameFloat(es_components_sum_numbers({ heights.data(), heights.size() }), expectedSum), "sum numbers");
		}

		for (int selectable = 0; selectable < 2; ++selectable)
		{
			check(es_components_list_row_inset(selectable != 0) == (selectable ? 10.0f : 0.0f), "list row inset");
			check(es_components_list_row_room(100.0f, selectable != 0) == (selectable ? 80.0f : 100.0f), "list row room");
		}

		for (int cursor = -2; cursor < 5; ++cursor)
			for (int count = -1; count < 5; ++count)
			{
				check(es_components_cursor_in_range(cursor, count) == (cursor >= 0 && cursor < count), "cursor in range");
				for (int readOnly = 0; readOnly < 2; ++readOnly)
					check(es_components_can_say_selected(readOnly != 0, cursor, count) == (!readOnly && cursor >= 0 && cursor < count), "can say selected");
			}

		for (int cursor = -1; cursor < 4; ++cursor)
			for (int count = 1; count < 5; ++count)
				for (int first = 0; first < 2; ++first)
					for (int focused = 0; focused < 2; ++focused)
						for (int here = 0; here < 2; ++here)
						{
							const EsComponentAddRow expected = (here != 0 || (cursor == 0 && count == 2 && first == 0)) ? ES_COMPONENT_ADD_ROW_SELECT_LAST
							    : (focused != 0 && cursor == 0 && count == 1)                                           ? ES_COMPONENT_ADD_ROW_REFRESH
							                                                                                            : ES_COMPONENT_ADD_ROW_NONE;
							check(es_components_add_row_action(cursor, static_cast<size_t>(count), first != 0, focused != 0, here != 0) == expected, "add row action");
						}

		for (int count = 0; count < 5; ++count)
			for (int group = 0; group < 2; ++group)
			{
				check(es_components_remove_last_group(static_cast<size_t>(count), group != 0) == (count > 0 && group != 0), "remove last group");
				check(es_components_group_visible(group != 0, false) == (group != 0), "group visible forced");
				check(es_components_group_visible(false, group != 0) == (group != 0), "group visible from theme");
				check(es_components_group_visible(group != 0, true), "group visible always theme");
			}

		for (int rtl = 0; rtl < 2; ++rtl)
			for (int alignment = -2; alignment < 4; ++alignment)
				check(es_components_rtl_alignment(rtl != 0, alignment) == ((rtl != 0 && alignment == 0) ? 2 : alignment), "rtl alignment");

		for (int row = -1; row < 3; ++row)
			for (int cursor = -1; cursor < 3; ++cursor)
				for (int invert = 0; invert < 2; ++invert)
					check(es_components_tab_uses_normal_color(row, cursor, invert != 0) == (row != cursor || invert != 0), "tab color");
	}

	void testMenus()
	{
		for (int hasImage = 0; hasImage < 2; ++hasImage)
			for (int replace = 0; replace < 2; ++replace)
			{
				const EsMenuPicture got = es_components_menu_picture(hasImage != 0, replace != 0);
				const EsMenuPicture expected = !hasImage ? ES_MENU_NO_PICTURE : replace ? ES_MENU_PICTURE_INSTEAD
				                                                                        : ES_MENU_PICTURE_BESIDE;
				check(got == expected, "menu picture");
			}

		for (int has = 0; has < 2; ++has)
			for (int multi = 0; multi < 2; ++multi)
				check(es_components_menu_description_always(has != 0, multi != 0) == (has && !multi), "description always updates");

		for (int down = 0; down < 2; ++down)
			for (int up = 0; up < 2; ++up)
				for (int buttons = 0; buttons < 2; ++buttons)
				{
					const EsComponentMenuMove expected = down ? ES_COMPONENT_MENU_MOVE_DOWN
					    : up                                  ? (buttons ? ES_COMPONENT_MENU_MOVE_UP_WITH_BUTTONS : ES_COMPONENT_MENU_MOVE_UP_TO_LIST)
					                                          : ES_COMPONENT_MENU_MOVE_NONE;
					check(es_components_menu_unhandled(down != 0, up != 0, buttons != 0) == expected, "menu unhandled");
				}

		for (int tabs = 0; tabs < 2; ++tabs)
			for (int count = -1; count < 3; ++count)
				for (int buttons = 0; buttons < 2; ++buttons)
					for (int lr = 0; lr < 2; ++lr)
						check(es_components_menu_tabs_take(tabs != 0, count, buttons != 0, lr != 0) == (tabs != 0 && count > 0 && !buttons && lr != 0), "menu tabs take");

		for (int hat = 0; hat < 2; ++hat)
			for (int value = -2; value < 3; ++value)
				check(es_components_menu_tabs_consume(hat != 0, value) == (!hat || value != 0), "menu tabs consume");
	}

	void testStackAndAnimations()
	{
		for (const std::string& power : { std::string(""), std::string("instant"), std::string("enabled"), std::string("INSTANT") })
			for (const std::string& style : { std::string(""), std::string("instant"), std::string("fade") })
				check(es_components_instant_transition(asText(power), asText(style)) == (power == "instant" || style == "instant"), "instant transition");

		for (const std::string& orientation : { std::string("vertical"), std::string("horizontal"), std::string(""), std::string("VERTICAL") })
			check(es_components_stack_orientation(asText(orientation)) == (orientation != "vertical"), "stack orientation");

		const float screen[2] = { 1000.0f, 500.0f };
		const float parent[2] = { 300.0f, 200.0f };
		for (float value : { -1.0f, -0.5f, 0.0f, 0.1f, 0.5f, 0.999f, 1.0f, 1.5f, 2.0f })
			for (int horizontal = 0; horizontal < 2; ++horizontal)
				for (int hasParent = 0; hasParent < 2; ++hasParent)
				{
					float expected = value;
					if (value > 0.0f && value < 1.0f)
						expected *= horizontal ? (hasParent ? parent[1] : screen[1]) : (hasParent ? parent[0] : screen[0]);
					check(sameFloat(es_components_stack_separator(value, horizontal != 0, hasParent ? parent : nullptr, screen), expected), "stack separator");
				}

		for (int horizontal = 0; horizontal < 2; ++horizontal)
			for (int picture = 0; picture < 2; ++picture)
				for (int text = 0; text < 2; ++text)
				{
					const EsComponentStackKind expected = picture ? ES_COMPONENT_STACK_PICTURE : (horizontal && text) ? ES_COMPONENT_STACK_TEXT
					                                                                                                  : ES_COMPONENT_STACK_NORMAL;
					check(es_components_stack_kind(horizontal != 0, picture != 0, text != 0) == expected, "stack kind");
					check(es_components_stack_is_text(horizontal != 0, text != 0) == (horizontal != 0 && text != 0), "stack is text");
				}

		for (int round = 0; round < 500; ++round)
		{
			const auto stack = randomPair();
			const auto child = randomPair();
			const float room = randomFloat();
			for (int horizontal = 0; horizontal < 2; ++horizontal)
			{
				float got[2];
				es_components_stack_child_size(horizontal != 0, &stack.first, room, &child.first, got);
				const float expectedSize[2] = { horizontal ? room : stack.first, horizontal ? stack.second : child.second };
				check(same2(got, expectedSize), "stack child size");

				es_components_stack_picture_max(horizontal != 0, &child.first, &stack.first, got);
				const float expectedMax[2] = { horizontal ? child.first : stack.first, horizontal ? stack.second : child.second };
				check(same2(got, expectedMax), "stack picture max");
			}

			const float natural = randomFloat();
			const float height = randomFloat();
			float textSize[2];
			es_components_stack_text_size(room, natural, height, textSize);
			const float expectedText[2] = { std::min(room, natural), height };
			check(same2(textSize, expectedText), "stack text size");

			const auto before = randomPair();
			const auto after = randomPair();
			const auto last = randomPair();
			const bool expectedLayout = !(sameFloat(before.first, after.first) && sameFloat(before.second, after.second)) ||
			    (!(sameFloat(last.first, 0.0f) && sameFloat(last.second, 0.0f)) && !(sameFloat(last.first, after.first) && sameFloat(last.second, after.second)));
			check(es_components_stack_needs_layout(&before.first, &after.first, &last.first) == expectedLayout, "stack needs layout");
		}

		for (int round = 0; round < 300; ++round)
		{
			const auto from = randomPair();
			const auto to = randomPair();
			const uint32_t flags = static_cast<uint32_t>(below(32));
			const bool instant = yes();
			const EsComponentAppearStart start = es_components_appear_start(&from.first, &to.first, flags, instant);
			const bool usesOpacity = (flags & 4) == 4;
			const bool usesScale = (flags & 2) == 2;
			const std::pair<float, float> expectedFrom = (flags & 1) != 0 ? from : to;
			check(sameFloat(start.from[0], expectedFrom.first) && sameFloat(start.from[1], expectedFrom.second), "appear start from");
			check(start.isInstant == instant && start.usesOpacity == usesOpacity && start.usesScale == usesScale, "appear start flags");

			const auto size = randomPair();
			const float baseScale = randomFloat();
			const uint8_t baseOpacity = static_cast<uint8_t>(below(256));
			const float percent = static_cast<float>(below(1001)) / 1000.0f;
			const float currentScale = randomFloat();
			const bool over = yes();
			const EsComponentAppearFrame frame = es_components_appear_frame(&from.first, &to.first, usesOpacity, usesScale, baseScale, baseOpacity, percent, &size.first,
			    currentScale, over);
			const float scale = percent * baseScale;
			const float effectiveScale = usesScale ? scale : currentScale;
			const bool hasPosition = effectiveScale != 0.0f || over;
			auto whileGrowing = [&](const std::pair<float, float>& corner)
			{
				return std::pair<float, float>{ corner.first + size.first / 2.0f - size.first / 2.0f * effectiveScale,
					corner.second + size.second / 2.0f - size.second / 2.0f * effectiveScale };
			};
			const auto a = whileGrowing(from);
			const auto b = whileGrowing(to);
			const float position[2] = { a.first * (1.0f - percent) + b.first * percent, a.second * (1.0f - percent) + b.second * percent };
			check(frame.hasOpacity == usesOpacity, "appear opacity flag");
			check(frame.opacity == static_cast<uint8_t>(percent * static_cast<float>(baseOpacity)), "appear opacity");
			check(frame.hasScale == usesScale && sameFloat(frame.scale, scale), "appear scale");
			check(frame.hasPosition == hasPosition, "appear position flag");
			if (hasPosition)
				check(same2(frame.position, position), "appear position");
			else
				check(frame.position[0] == 0.0f && frame.position[1] == 0.0f, "appear no position");
		}

		for (uint32_t color : { 0u, 0x112233FFu, 0xFFFFFFFFu, 0x00000000u, 0xABCDEF12u, 0x01020304u })
		{
			const uint32_t alpha = color & 0xFF;
			const uint32_t expected = (color & 0xFFFFFF00u) | ((alpha * 192u) / 255u);
			check(es_components_multiline_color(color) == expected, "multiline color");
		}

		for (float value : { 0.0f, 0.4f, 0.5f, 1.5f, 2.5f, -2.5f, -0.0f, 100.49f, 100.5f, 12345.0f, 1e20f })
			for (const std::string& suffix : { std::string(""), std::string(" %"), std::string(" ms") })
			{
				char buffer[32];
				std::snprintf(buffer, sizeof(buffer), "%.0f", value);
				const std::string expected = std::string(buffer) + suffix;
				std::string got;
				es_components_slider_speech(value, asText(suffix), &got, append);
				check(got == expected, "slider speech " + suffix);
			}

		check(!es_components_storyboard_has(nullptr, asText(""), false), "no storyboard player has empty");
		check(!es_components_storyboard_has(nullptr, asText("in"), false), "no storyboard player has event");
		check(es_components_storyboard_select(nullptr, asText(""), false) == ES_COMPONENT_STORYBOARD_MISSING, "select missing storyboard");
		check(es_components_storyboard_select(nullptr, asText("in"), true) == ES_COMPONENT_STORYBOARD_REPLACE, "select existing storyboard");
		check(!es_components_storyboard_running(nullptr, asText("")), "no storyboard running");
		check(!es_components_storyboard_running(nullptr, asText("in")), "no storyboard running event");
	}

	struct Capture
	{
		float area[4];
		float radius;
		uint32_t color;
		bool round;
	};

	struct FakeDrawing
	{
		std::vector<Capture> draws;
		std::vector<std::array<float, 4>> lines;
		uint32_t lineColor = 0;
		float screen[2] = { 1000.0f, 500.0f };
	};

	FakeDrawing* drawingOf(const EsWidgetCanvas* canvas)
	{
		return static_cast<FakeDrawing*>(canvas->context);
	}

	bool fakeBind(const EsWidgetCanvas*, const EsTexture*)
	{
		return true;
	}

	void fakeScreen(const EsWidgetCanvas* canvas, float out[2])
	{
		out[0] = drawingOf(canvas)->screen[0];
		out[1] = drawingOf(canvas)->screen[1];
	}

	bool fakeShows(const EsWidgetCanvas*, const float[16], const float[2])
	{
		return true;
	}

	void fakeSetMatrix(const EsWidgetCanvas*, const float[16]) {}

	void fakeRect(const EsWidgetCanvas* canvas, const float area[4], uint32_t color)
	{
		FakeDrawing* drawing = drawingOf(canvas);
		drawing->draws.push_back({ { area[0], area[1], area[2], area[3] }, 0.0f, color, false });
	}

	void fakeRoundRect(const EsWidgetCanvas* canvas, const float area[4], float radius, uint32_t color)
	{
		FakeDrawing* drawing = drawingOf(canvas);
		drawing->draws.push_back({ { area[0], area[1], area[2], area[3] }, radius, color, true });
	}

	void fakeLines(const EsWidgetCanvas* canvas, const float (*lines)[4], size_t count, uint32_t color)
	{
		FakeDrawing* drawing = drawingOf(canvas);
		drawing->lineColor = color;
		for (size_t i = 0; i < count; ++i)
			drawing->lines.push_back({ lines[i][0], lines[i][1], lines[i][2], lines[i][3] });
	}

	EsWidgetDrawing fakeDrawing()
	{
		EsWidgetDrawing drawing = {};
		drawing.bind = fakeBind;
		drawing.screen = fakeScreen;
		drawing.shows = fakeShows;
		drawing.setMatrix = fakeSetMatrix;
		drawing.rect = fakeRect;
		drawing.roundRect = fakeRoundRect;
		drawing.lines = fakeLines;
		return drawing;
	}

	const float IDENTITY[16] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };

	void makeBar(EsComponent** bar)
	{
		*bar = es_component_new(nullptr);
		es_scrollbar_init(*bar);
	}

	void prepareBar(EsComponent* bar)
	{
		const float list[4] = { 10.0f, 20.0f, 100.0f, 50.0f };
		const float screen[2] = { 1000.0f, 500.0f };
		es_scrollbar_follow(bar, list, screen, true);
		es_scrollbar_set_range(bar, 0.0f, 100.0f, 50.0f);
		es_scrollbar_set_position(bar, 10.0f);
		es_scrollbar_show(bar);
	}

	FakeDrawing drawBar(EsComponent* bar, bool* rendered)
	{
		FakeDrawing fake;
		EsWidgetDrawing drawing = fakeDrawing();
		EsWidgetCanvas canvas = {};
		canvas.context = &fake;
		canvas.drawing = &drawing;
		float place[16];
		*rendered = es_widget_render(bar, IDENTITY, &canvas, place);
		return fake;
	}

	bool sameDraw(const FakeDrawing& a, const FakeDrawing& b)
	{
		if (a.draws.size() != b.draws.size())
			return false;
		for (size_t i = 0; i < a.draws.size(); ++i)
			if (a.draws[i].color != b.draws[i].color || a.draws[i].round != b.draws[i].round || !sameFloat(a.draws[i].radius, b.draws[i].radius) || !same4(a.draws[i].area, b.draws[i].area))
				return false;
		return true;
	}

	void appliesOldTheme(EsComponent* bar, bool hasColor, uint32_t color, bool hasSize, float size, bool hasCorner, float corner, const std::string& alignment)
	{
		if (hasColor)
		{
			es_scrollbar_enable(bar, true);
			es_scrollbar_set_color(bar, color);
		}
		if (hasSize)
			es_scrollbar_set_thickness(bar, size);
		if (hasCorner)
			es_scrollbar_set_corner(bar, corner);
		es_scrollbar_set_side(bar, asText(alignment));
	}

	void appliesOldMenu(EsComponent* bar, bool hasTheme, uint32_t scrollbarColor, uint32_t textColor, float size, float corner, const std::string& alignment)
	{
		const bool enabled = hasTheme && scrollbarColor != 0;
		es_scrollbar_enable(bar, enabled);
		if (!enabled)
			return;
		const uint32_t color = scrollbarColor == 1 ? ((textColor & 0xFFFFFF00u) | 0x50u) : scrollbarColor;
		es_scrollbar_set_color(bar, color);
		es_scrollbar_set_thickness(bar, size);
		es_scrollbar_set_corner(bar, corner);
		es_scrollbar_set_side(bar, asText(alignment));
	}

	void testScrollbars()
	{
		static const char* alignments[] = { "", "outer", "inner", "left", "right", "innerleft", "outerleft", "top", "outerright" };
		for (int round = 0; round < 200; ++round)
		{
			EsComponent* now = nullptr;
			EsComponent* old = nullptr;
			makeBar(&now);
			makeBar(&old);

			const bool hasColor = yes();
			const uint32_t color = static_cast<uint32_t>(below(5)) == 0 ? 0u : static_cast<uint32_t>(below(0x1000000) | 0x100u);
			const bool hasSize = yes();
			const float size = static_cast<float>(below(40) + 1) / 1000.0f;
			const bool hasCorner = yes();
			const float corner = static_cast<float>(below(40)) / 100.0f;
			const std::string alignment = alignments[below(std::size(alignments))];

			es_components_scrollbar_from_theme(now, hasColor, color, hasSize, size, hasCorner, corner, asText(alignment));
			appliesOldTheme(old, hasColor, color, hasSize, size, hasCorner, corner, alignment);
			check(es_scrollbar_is_enabled(now) == es_scrollbar_is_enabled(old), "theme scrollbar enabled");
			prepareBar(now);
			prepareBar(old);
			bool renderedNow = false, renderedOld = false;
			FakeDrawing gotNow = drawBar(now, &renderedNow);
			FakeDrawing gotOld = drawBar(old, &renderedOld);
			check(renderedNow == renderedOld && sameDraw(gotNow, gotOld), "theme scrollbar draw");

			// The style fields are visible even when the theme does not enable the bar.
			es_scrollbar_enable(now, true);
			es_scrollbar_enable(old, true);
			es_scrollbar_set_color(now, 0x11223344u);
			es_scrollbar_set_color(old, 0x11223344u);
			prepareBar(now);
			prepareBar(old);
			gotNow = drawBar(now, &renderedNow);
			gotOld = drawBar(old, &renderedOld);
			check(renderedNow == renderedOld && sameDraw(gotNow, gotOld), "theme scrollbar style");

			es_component_free(now);
			es_component_free(old);
		}

		for (int round = 0; round < 200; ++round)
		{
			EsComponent* now = nullptr;
			EsComponent* old = nullptr;
			makeBar(&now);
			makeBar(&old);

			const bool hasTheme = yes();
			const uint32_t scrollbarColor = static_cast<uint32_t>(below(5)) == 0 ? 0u : static_cast<uint32_t>(below(2) == 0 ? 1 : below(0x1000000) | 1);
			const uint32_t textColor = static_cast<uint32_t>(below(0x1000000) | 0x100u);
			const float size = static_cast<float>(below(40) + 1) / 1000.0f;
			const float corner = static_cast<float>(below(40)) / 100.0f;
			const std::string alignment = alignments[below(std::size(alignments))];

			es_components_scrollbar_from_menu(now, hasTheme, scrollbarColor, textColor, size, corner, asText(alignment));
			appliesOldMenu(old, hasTheme, scrollbarColor, textColor, size, corner, alignment);
			check(es_scrollbar_is_enabled(now) == es_scrollbar_is_enabled(old), "menu scrollbar enabled");
			prepareBar(now);
			prepareBar(old);
			bool renderedNow = false, renderedOld = false;
			FakeDrawing gotNow = drawBar(now, &renderedNow);
			FakeDrawing gotOld = drawBar(old, &renderedOld);
			check(renderedNow == renderedOld && sameDraw(gotNow, gotOld), "menu scrollbar draw");

			es_scrollbar_enable(now, true);
			es_scrollbar_enable(old, true);
			es_scrollbar_set_color(now, 0x11223344u);
			es_scrollbar_set_color(old, 0x11223344u);
			prepareBar(now);
			prepareBar(old);
			gotNow = drawBar(now, &renderedNow);
			gotOld = drawBar(old, &renderedOld);
			check(renderedNow == renderedOld && sameDraw(gotNow, gotOld), "menu scrollbar style");

			es_component_free(now);
			es_component_free(old);
		}
	}

	void testGridSeparators()
	{
		for (int debug = 0; debug < 2; ++debug)
			for (uint32_t separator : { 0u, 0xFF00FF00u, 0x11223344u })
			{
				EsComponent* now = es_component_new(nullptr);
				EsComponent* old = es_component_new(nullptr);
				const int32_t count[2] = { 2, 1 };
				es_table_init(now, count);
				es_table_init(old, count);
				const EsLength column = { 50.0f, true };
				const EsLength row = { 40.0f, true };
				for (int32_t i = 0; i < 2; ++i)
				{
					es_table_set_length(now, ES_TABLE_COLUMN, i, column);
					es_table_set_length(old, ES_TABLE_COLUMN, i, column);
				}
				es_table_set_length(now, ES_TABLE_ROW, 0, row);
				es_table_set_length(old, ES_TABLE_ROW, 0, row);
				const EsCell cell = { { 0, 0 }, { 1, 1 }, false };
				es_table_add(now, &cell, 1, 0);
				es_table_add(old, &cell, 1, 0);
				now->place.size[0] = 100.0f;
				now->place.size[1] = 40.0f;
				old->place.size[0] = 100.0f;
				old->place.size[1] = 40.0f;

				es_components_grid_separators(now, debug != 0, separator);
				es_table_update_lines(old, debug ? 0xFFFF00FFu : separator, debug != 0);

				FakeDrawing gotNow;
				FakeDrawing gotOld;
				EsWidgetDrawing drawing = fakeDrawing();
				EsWidgetCanvas canvas = {};
				canvas.context = &gotNow;
				canvas.drawing = &drawing;
				es_widget_render_over(now, IDENTITY, &canvas);
				canvas.context = &gotOld;
				es_widget_render_over(old, IDENTITY, &canvas);

				check(gotNow.lineColor == gotOld.lineColor && gotNow.lines == gotOld.lines, "grid separators");
				es_component_free(now);
				es_component_free(old);
			}
	}
}   // namespace

int main()
{
	testGeometryAndClip();
	testThemeValues();
	testMouseAndActions();
	testPromptsAndLists();
	testMenus();
	testStackAndAnimations();
	testScrollbars();
	testGridSeparators();

	if (failures != 0)
	{
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("OK: the same as the C++ code\n");
	return 0;
}
