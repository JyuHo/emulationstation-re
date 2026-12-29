#include "components/QrCodeComponent.h"

#include "Log.h"
#include "es_rust_qr.h"
#include "utils/RustText.h"

QrCodeComponent::QrCodeComponent(Window* window)
    : RustComponent(window)
{
	es_qr_init(state());
}

bool QrCodeComponent::setText(const std::string& text)
{
	const bool ok = es_qr_set_text(state(), Utils::RustText::view(text));
	if (!ok && !text.empty())
		LOG(LogError) << "QrCodeComponent: unable to encode text";
	return ok;
}
