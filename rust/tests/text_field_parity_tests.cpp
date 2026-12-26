// Compares the field where a text is typed in Rust with the C++ code it replaced (reference/OldTextField.h).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTextField.h"

#include "ComponentState.h"
#include "WidgetRecorder.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	const char* const TYPED[] = { "a", "é", "Zelda", "\b", "\b", "ㅎ", "ㅏ", "ㄴ", "ㄱ", "ㅡ", "ㄹ", "ㅘ", "한", "글", "게임", " ", "\r\n", "ドラ", "", "\xf0\x9f\x8e\xae" };

	// The two fields, that are given the same things
	struct Fields
	{
		OldTextField::TextEditComponent old;
		ComponentState now;

		Fields()
		{
			old.font.height = 10 + below(400) / 7.0f;
			old.mColor = generator();
			es_field_init(now.get(), old.font.height, old.mColor);
			resize();
		}

		void resize()
		{
			old.mSize = Vector2f(30 + below(5000) / 9.0f, old.font.height * (below(2) == 0 ? 1.1f : 1 + below(500) / 100.0f));
			now->place.size[0] = old.mSize.x();
			now->place.size[1] = old.mSize.y();
			check((es_field_wrap(now.get()) != 0) == old.isMultiline(), "several lines");
			placeCursor(false);
		}

		// TextEditComponent::placeCursor
		void placeCursor(bool isFollowed)
		{
			const float wrap = es_field_wrap(now.get());
			const auto [text, cursor] = es_field_text(now.get());
			const std::string whole = Utils::RustText::text(text);
			const Vector2f offset = wrap != 0 ? old.font.getWrappedTextCursorOffset(whole, wrap, cursor) : Vector2f(old.font.sizeText(whole.substr(0, cursor)).x(), 0);
			const float place[2] = { offset.x(), offset.y() };
			es_field_set_place(now.get(), &place, isFollowed);
		}

		void type()
		{
			const char* text = TYPED[below(std::size(TYPED))];
			old.textInput(text);
			es_field_type(now.get(), Utils::RustText::view(text));
			placeCursor(true);
		}

		void press()
		{
			const bool isKeyboard = below(2) == 0;
			const int keys[] = { SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN, SDLK_RETURN, SDLK_ESCAPE, SDLK_HOME, SDLK_END, SDLK_DELETE, SDLK_A };
			const char* names[] = { "left", "right", "up", "down", "ok", "start" };
			const int choice = below(10);
			const OldTextField::Pad pad = { isKeyboard ? OldTextField::DEVICE_KEYBOARD : 0, names[choice % 6] };
			const OldTextField::Input input = { isKeyboard ? keys[choice] : 1000 + choice, below(4) != 0 };

			// pressOf of TextEditComponentInput.cpp
			EsFieldPress press = {};
			press.isKeyboard = isKeyboard;
			press.isDown = input.value != 0;
			press.isOk = pad.mapped == "ok";
			const int arrow = isKeyboard ? choice : choice % 6;
			press.isVertical = arrow == 2 || arrow == 3;
			press.side = arrow == 0 ? -1 : (arrow == 1 ? 1 : 0);
			if (isKeyboard && choice >= 4 && choice < 9)
				press.key = static_cast<EsFieldKey>(choice - 3);

			const bool wasUsed = old.input(pad, input);
			const EsFieldReply reply = es_field_press(now.get(), press);
			check(reply.isUsed == wasUsed, "use of a key");
			if (reply.change != EsFieldChange::Nothing)
				placeCursor(true);
			if (reply.change == EsFieldChange::Erase)
			{
				es_field_type(now.get(), Utils::RustText::view("\b"));
				placeCursor(true);
			}
			if (reply.editing != EsFieldEditing::Same)
				es_field_edit(now.get(), reply.editing == EsFieldEditing::Start, false);
		}

		void change()
		{
			switch (below(12))
			{
			case 0:
			{
				const std::string text = below(3) == 0 ? "" : "한글 texte été\nドラゴン";
				old.setValue(text);
				es_field_set_text(now.get(), Utils::RustText::view(text));
				placeCursor(false);
				old.setCursor(text.size());
				es_field_set_cursor(now.get(), text.size());
				placeCursor(true);
				break;
			}
			case 1:
				resize();
				break;
			case 2:
				old.mFocused = below(2) == 0;
				es_field_focus(now.get(), old.mFocused);
				break;
			case 3:
				old.mEditing = below(4) != 0;
				es_field_edit(now.get(), old.mEditing, false);
				break;
			case 4:
			case 5:
			case 6:
			{
				const int time = below(5) == 0 ? below(1200) : below(40);
				old.update(time);
				es_widget_update(now.get(), time);
				while (es_field_repeat(now.get()))
					placeCursor(true);
				break;
			}
			case 7:
			case 8:
				press();
				break;
			default:
				type();
				break;
			}
		}

		void compare()
		{
			const auto [text, cursor] = es_field_text(now.get());
			check(Utils::RustText::text(text) == old.mText, "text");
			check(cursor == old.mCursor, "cursor");
			check(es_field_is_editing(now.get()) == old.mEditing, "editing");

			using Renderer = OldTextField::Renderer;
			old.mOpacity = now->place.opacity = below(256);
			const float parent[2] = { (below(4000) - 1000) / 7.0f, (below(4000) - 1000) / 7.0f };
			Transform4x4f transform = Transform4x4f::Identity();
			transform.translate(Vector3f(parent[0], parent[1], 0));
			Renderer::isVisible = below(10) != 0;
			Renderer::color = 0;
			old.render(transform);

			WidgetRecorder recorder;
			recorder.isOnScreen = Renderer::isVisible;
			recorder.render(now.get(), parent[0], parent[1]);
			std::vector<Drawing> expected;
			if (Renderer::isVisible)
			{
				const float* matrix = &Renderer::matrix.r0().x();
				const Vector2i pos = Renderer::clipPos;
				const Vector2i dim = Renderer::clipDim;
				expected.push_back({ 'c', { parent[0], parent[1] }, {} });
				expected.push_back({ '[', { (float)pos.x(), (float)pos.y(), (float)dim.x(), (float)dim.y() }, {} });
				expected.push_back({ 'm', { matrix[12], matrix[13] }, {} });
				expected.push_back({ 'x', { matrix, matrix + 16 }, {} });
				expected.push_back({ ']', {}, {} });
				const bool isSeen = !old.mEditing || old.mBlinkTime < BLINKTIME / 2 || old.mCursorRepeatDir != 0;
				if (isSeen)
					expected.push_back({ 'r', { Renderer::rect, Renderer::rect + 4 }, { Renderer::color } });
			}
			check(recorder.drawings == expected, "drawing");
		}
	};
}   // namespace

int main()
{
	for (int i = 0; i < 3000; ++i)
	{
		Fields fields;
		for (int step = 0; step < 100; ++step)
		{
			fields.change();
			fields.compare();
		}
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
