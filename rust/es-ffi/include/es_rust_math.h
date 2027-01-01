#pragma once
#ifndef ES_RUST_MATH_H
#define ES_RUST_MATH_H

// Part of es_rust.h: the maths helpers of es-core/src/math/Misc.cpp (es-utils/src/math.rs).

#include <cstdint>

extern "C"
{
	float es_math_clamp(float min, float max, float number);
	float es_math_round(float number);
	uint32_t es_math_raster_size(float size);
	float es_math_lerp(float start, float end, float fraction);
	float es_math_smooth_step(float left, float right, float x);
	float es_math_smoother_step(float left, float right, float x);
	float es_math_ease_out_cubic(float time);
	float es_math_ease_out_quint(float time);
	float es_math_ease_out_expo(float time);
	float es_math_scroll_bounce(float delayTime, float scrollTime, float currentTime, float scrollLength);
	float es_math_scroll_loop(float delayTime, float scrollTime, float currentTime, float scrollLength);
}

#endif   // ES_RUST_MATH_H
