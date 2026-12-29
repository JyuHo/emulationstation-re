#pragma once
#ifndef ES_RUST_POST_PROCESS_SHADER_H
#define ES_RUST_POST_PROCESS_SHADER_H

// Part of es_rust.h: the screen shaders of the themes (es-utils/src/post_process_shader.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsPostProcessShader;
	// One property of an element of a theme
	struct EsPostProcessShaderProperty
	{
		EsText name;
		bool isString;   // its type is String
		EsText text;     // its string value, also given for `path` when its type is not String
	};
	enum EsPostProcessShaderAction : uint8_t
	{
		ES_POST_PROCESS_SHADER_SKIP,
		ES_POST_PROCESS_SHADER_APPLY,
		ES_POST_PROCESS_SHADER_CAPTURE
	};
	struct EsPostProcessShaderPlan
	{
		EsPostProcessShaderAction action;
		bool drawDebug;   // draw the debug rectangle before the shader
	};
	EsPostProcessShader* es_post_process_shader_new();
	void es_post_process_shader_free(EsPostProcessShader* shader);
	void es_post_process_shader_apply_theme(EsPostProcessShader* shader, const EsPostProcessShaderProperty* properties, size_t count);
	void es_post_process_shader_path(const EsPostProcessShader* shader, void* out, EsAppend append);
	void es_post_process_shader_parameters(const EsPostProcessShader* shader, void* out, void (*add)(void* out, EsText name, EsText value));
	bool es_post_process_shader_get_property(const EsPostProcessShader* shader, EsText name, void* out, EsAppend append);   // false: the property of GuiComponent
	bool es_post_process_shader_set_property(EsPostProcessShader* shader, EsText name, bool isString, EsText value);        // false: the property of GuiComponent
	bool es_post_process_shader_should_render(const EsPostProcessShader* shader, bool isVisible);
	EsPostProcessShaderPlan es_post_process_shader_plan(const EsPostProcessShader* shader, bool isOnScreen, const float clipRect[4], bool isLaunchTransitionRunning, bool isDebugImage);
	bool es_post_process_shader_has_texture(uint32_t textureId);   // whether the texture number is not (unsigned int)-1
}

#endif   // ES_RUST_POST_PROCESS_SHADER_H
