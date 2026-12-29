#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_CANVAS_H
#define ES_CORE_COMPONENTS_RUST_CANVAS_H

#include "es_rust_widget.h"
#include "math/Transform4x4f.h"

class RustComponent;

// The screen, for a component that is written in Rust (rust/es-ffi/src/canvas.rs)
EsWidgetCanvas rustCanvas(RustComponent* component);
void addOwner(EsWidgetCanvas& canvas);   // what the component does

Transform4x4f rustTransform(const float* numbers);
const float* rustNumbers(const Transform4x4f& transform);

#endif   // ES_CORE_COMPONENTS_RUST_CANVAS_H
