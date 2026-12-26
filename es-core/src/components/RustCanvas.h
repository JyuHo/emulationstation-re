#pragma once
#ifndef ES_CORE_COMPONENTS_RUST_CANVAS_H
#define ES_CORE_COMPONENTS_RUST_CANVAS_H

#include "es_rust_widget.h"
#include "math/Transform4x4f.h"

class RustComponent;

// The renderer, for a component that is written in Rust
EsWidgetCanvas rustCanvas(RustComponent* component);
void addAreas(EsWidgetCanvas& canvas);
void addShapes(EsWidgetCanvas& canvas);
void addTextures(EsWidgetCanvas& canvas);   // what it does with the texture of the component

Transform4x4f rustTransform(const float* numbers);
const float* rustNumbers(const Transform4x4f& transform);

#endif   // ES_CORE_COMPONENTS_RUST_CANVAS_H
