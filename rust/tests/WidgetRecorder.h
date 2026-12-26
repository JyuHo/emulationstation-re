#pragma once

// A renderer that writes down what a component written in Rust asks, to compare it with what the C++ class did.

#include "es_rust_label.h"
#include "es_rust_widget.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

// 'm' for a matrix (only its move), 'r' for a rectangle, 'o' with round corners, 'b' with a border, 'v' for a strip,
// 's' with a shader, 'c' for the children, 'p' to change what is behind, 'i' for a picture, '(' and ')' for its area,
// 'a' and 't' for its outlines, 'x' for a text, 'y' for its reflection, '[' and ']' for a part of the screen, 'l' for a line,
// 'g' for a gradient
struct Drawing
{
	char kind;
	std::vector<float> numbers;
	std::vector<unsigned int> colors;

	bool operator==(const Drawing&) const = default;
};

struct WidgetRecorder
{
	int width = 1280;
	int height = 720;
	bool isOnScreen = true;
	bool hasShaders = true;
	bool hasTexture = true;
	float text[3] = {};   // its size, then the height of a line
	bool hasText = false;
	int bindings = 0;   // how many times its texture was asked
	float matrix[16] = {};   // the last one
	std::vector<Drawing> drawings;
	float seen[2] = {};   // the last size whose place on the screen was asked

	static WidgetRecorder& of(void* context)
	{
		return *static_cast<WidgetRecorder*>(context);
	}

	static void add(void* context, char kind, const float* area, std::initializer_list<float> more, std::vector<unsigned int> colors)
	{
		Drawing drawing = { kind, { area, area + 4 }, std::move(colors) };
		drawing.numbers.insert(drawing.numbers.end(), more);
		of(context).drawings.push_back(std::move(drawing));
	}

	EsWidgetCanvas canvas()
	{
		EsWidgetCanvas result = {};
		result.context = this;
		result.screen = [](void* context, float* out)
		{
			out[0] = static_cast<float>(of(context).width);
			out[1] = static_cast<float>(of(context).height);
		};
		result.shows = [](void* context, const float*, const float* size)
		{
			of(context).seen[0] = size[0];
			of(context).seen[1] = size[1];
			return of(context).isOnScreen;
		};
		result.setMatrix = [](void* context, const float* matrix)
		{
			std::copy_n(matrix, 16, of(context).matrix);
			of(context).drawings.push_back({ 'm', { matrix[12], matrix[13] }, {} });
		};
		result.rect = [](void* context, const float* area, uint32_t color)
		{ add(context, 'r', area, {}, { color }); };
		result.roundRect = [](void* context, const float* area, float radius, uint32_t color)
		{ add(context, 'o', area, { radius }, { color }); };
		result.hasShaders = [](void* context)
		{ return of(context).hasShaders; };
		result.borderedRect = [](void* context, const float* area, const uint32_t* colors, float border, float radius)
		{ add(context, 'b', area, { border, radius }, { colors[0], colors[1] }); };
		result.bindTexture = [](void* context)
		{
			++of(context).bindings;
			return of(context).hasTexture;
		};
		result.strip = [](void* context, const EsWidgetVertex* vertices, size_t count, bool withShader)
		{
			Drawing drawing = { withShader ? 's' : 'v', {}, {} };
			for (size_t i = 0; i < count; ++i)
			{
				const EsWidgetVertex& vertex = vertices[i];
				drawing.numbers.insert(drawing.numbers.end(), { vertex.place[0], vertex.place[1], vertex.texture[0], vertex.texture[1] });
				drawing.colors.push_back(vertex.color);
			}
			of(context).drawings.push_back(std::move(drawing));
		};
		result.lines = [](void* context, const float (*lines)[4], size_t count, uint32_t color)
		{
			for (size_t i = 0; i < count; ++i)
				add(context, 'l', lines[i], {}, { color });
		};
		result.gradient = [](void* context, const float* area, const uint32_t* colors, bool isHorizontal, EsBlend blend)
		{ add(context, 'g', area, { static_cast<float>(isHorizontal), static_cast<float>(blend) }, { colors[0], colors[1] }); };
		result.pushArea = [](void* context, EsRect area)
		{ of(context).drawings.push_back({ '[', { static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.width), static_cast<float>(area.height) }, {} }); };
		result.popArea = [](void* context)
		{ of(context).drawings.push_back({ ']', {}, {} }); };
		result.changeBehind = [](void* context, const float* transform)
		{ of(context).drawings.push_back({ 'p', { transform[12], transform[13] }, {} }); };
		result.picture = [](void* context, const EsWidgetVertex* vertices, const EsPictureLook* look)
		{
			std::vector<unsigned int> colors = { static_cast<unsigned int>(look->isCut), static_cast<unsigned int>(look->hasShader) };
			std::vector<float> numbers = { look->saturation, look->radius };
			if (look->isCut)
				numbers.insert(numbers.end(), { look->cut.area[0], look->cut.area[1], look->cut.area[2], look->cut.area[3], look->cut.radius });
			for (int i = 0; i < 4; ++i)
			{
				numbers.insert(numbers.end(), { vertices[i].place[0], vertices[i].place[1], vertices[i].texture[0], vertices[i].texture[1] });
				colors.push_back(vertices[i].color);
			}
			of(context).drawings.push_back({ 'i', std::move(numbers), std::move(colors) });
		};
		result.clip = [](void* context, bool isOn)
		{ of(context).drawings.push_back({ isOn ? '(' : ')', {}, {} }); };
		result.outline = [](void* context, const float* transform, const float* area, bool isTarget)
		{ of(context).drawings.push_back({ isTarget ? 't' : 'a', { transform[12], transform[13], area[0], area[1], area[2], area[3] }, {} }); };
		result.text = &TEXT;
		return result;
	}

	static constexpr EsTextCanvas TEXT = {
		.size = [](void* context, float* out)
		{
			std::copy_n(of(context).text, 3, out);
			return of(context).hasText; },
		.draw = [](void* context, const float* transform, const int32_t* scroll)
		{
			Drawing drawing = { 'x', { transform, transform + 16 }, {} };
			if (scroll != nullptr)
				drawing.numbers.insert(drawing.numbers.end(), { static_cast<float>(scroll[0]), static_cast<float>(scroll[1]) });
			of(context).drawings.push_back(std::move(drawing)); },
		.reflection = [](void* context, const uint32_t* colors)
		{ of(context).drawings.push_back({ 'y', { of(context).matrix, of(context).matrix + 16 }, { colors[0], colors[1] } }); },
	};

	// As RustComponent::render, with a mark for the children
	void render(EsComponent* component, float x, float y)
	{
		const float parent[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, 0, 1 };
		const EsWidgetCanvas canvas = this->canvas();
		float place[16];
		if (!es_widget_render(component, parent, &canvas, place))
			return;
		drawings.push_back({ 'c', { place[12], place[13] }, {} });
		es_widget_render_over(component, place, &canvas);
	}
};
