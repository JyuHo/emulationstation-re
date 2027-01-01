#pragma once
#ifndef ES_RUST_SYSTEM_FEATURE_CHECKS_H
#define ES_RUST_SYSTEM_FEATURE_CHECKS_H

// The feature checks of a system (es-utils/src/system_feature_checks.rs): hasFeatures, getCustomFeatures,
// the fallback of isFeatureSupported and isNetplaySupported, and isCheevosSupported with its group recursion.
// C++ keeps the systems, their emulators and the cache of achievements; Rust decides through this host.

#include "es_rust_text.h"

extern "C"
{
	// Receives the opaque option of the host; it is only valid during the call.
	typedef void (*EsCustomFeatureAdd)(void* out, const void* feature);

	struct EsSystemFeatureChecksHost
	{
		void* context;   // given back to every callback

		bool (*isCollection)(void* context, void* system);
		bool (*hasPlatformIgnore)(void* context, void* system);
		bool (*isGameSystem)(void* context, void* system);
		bool (*isGroupSystem)(void* context, void* system);
		bool (*featuresLoaded)(void* context);
		void (*name)(void* context, void* system, void* out, EsAppend append);
		// False when the system has no environment, else gives its group (which can be empty).
		bool (*group)(void* context, void* system, void* out, EsAppend append);
		void (*resolvedEmulator)(void* context, void* system, void* out, EsAppend append);   // getEmulator()
		void (*resolvedCore)(void* context, void* system, void* out, EsAppend append);       // getCore()
		// False when the system has no environment, else gives its launch command.
		bool (*launchCommand)(void* context, void* system, void* out, EsAppend append);

		size_t (*emulatorCount)(void* context, void* system);
		void (*emulatorName)(void* context, void* system, size_t emulator, void* out, EsAppend append);
		uint32_t (*emulatorFeatures)(void* context, void* system, size_t emulator);
		size_t (*emulatorCustomCount)(void* context, void* system, size_t emulator);
		void (*emulatorCustoms)(void* context, void* system, size_t emulator, void* out, EsCustomFeatureAdd add);
		int32_t (*featureOrder)(void* context, const void* feature);

		size_t (*coreCount)(void* context, void* system, size_t emulator);
		void (*coreName)(void* context, void* system, size_t emulator, size_t core, void* out, EsAppend append);
		uint32_t (*coreFeatures)(void* context, void* system, size_t emulator, size_t core);
		bool (*coreNetplay)(void* context, void* system, size_t emulator, size_t core);
		size_t (*coreCustomCount)(void* context, void* system, size_t emulator, size_t core);
		void (*coreCustoms)(void* context, void* system, size_t emulator, size_t core, void* out, EsCustomFeatureAdd add);

		size_t (*systemCount)(void* context);
		void* (*systemAt)(void* context, size_t place);
		// Writes the cache of the system that es_system_cheevos_supported was called for; context points to an int.
		void (*setCheevosCache)(void* context, int32_t value);
		// Calls isCheevosSupported() on another system, which has its own cache.
		bool (*childCheevosSupported)(void* context, void* system);
	};

	bool es_system_has_features(const EsSystemFeatureChecksHost* host, void* system);
	void es_system_custom_features(const EsSystemFeatureChecksHost* host, void* system, EsText emulator, EsText core, void* out, EsCustomFeatureAdd add);
	bool es_system_feature_supported(const EsSystemFeatureChecksHost* host, void* system, EsText emulator, EsText core, uint32_t feature);
	bool es_system_netplay_supported(const EsSystemFeatureChecksHost* host, void* system);
	// `cached`: mIsCheevosSupported before the call (-1 when it is not known yet); the call updates it.
	bool es_system_cheevos_supported(const EsSystemFeatureChecksHost* host, void* system, int32_t cached);
}

#endif   // ES_RUST_SYSTEM_FEATURE_CHECKS_H
