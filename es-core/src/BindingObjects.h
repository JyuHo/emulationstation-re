#pragma once
#ifndef ES_CORE_BINDING_OBJECTS_H
#define ES_CORE_BINDING_OBJECTS_H

#include "es_rust_theme.h"

class IBindable;

IBindable* getGlobalBinding();
IBindable* getSettingsBinding();

// Gives the properties of the games, the systems and ES to the expressions of the themes, that are computed in
// Rust: rust/es-utils/src/bindings.rs
EsBinder makeBinder(IBindable* shown, bool fillsBlanks);

#endif   // ES_CORE_BINDING_OBJECTS_H
