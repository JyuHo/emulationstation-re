#pragma once
#ifndef ES_CORE_COMPONENTS_QR_CODE_COMPONENT_H
#define ES_CORE_COMPONENTS_QR_CODE_COMPONENT_H

#include "components/RustComponent.h"
#include <string>

// Renders a QR code for a short text (typically a URL), with a light quiet zone around it.
// It is written in Rust: rust/es-utils/src/qr_code.rs and qr_code_widget.rs
class QrCodeComponent : public RustComponent
{
  public:
	QrCodeComponent(Window* window);

	// Encodes the text. Returns false (and clears the code) if it cannot be encoded.
	bool setText(const std::string& text);
};

#endif   // ES_CORE_COMPONENTS_QR_CODE_COMPONENT_H
