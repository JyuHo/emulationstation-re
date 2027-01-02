#include "romm/RommAuth.h"
#include "es_rust.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

// Pairs this device with a RomM server. The requests and the credentials are in Rust: rust/es-utils/src/romm_account.rs.

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace Romm
{
	static EsRommAccount account(RommConfig& config, const std::atomic<bool>* cancel)
	{
		auto set = [](void* out, const EsRommCredentials* credentials) noexcept
		{ static_cast<RommConfig*>(out)->setCredentials(*credentials); };
		return { host(), view(config.url), config.credentials(), config.allowSelfSigned, cancel, &config, set };
	}

	ServerInfo probeServer(const std::string& url, bool allowSelfSigned, const std::atomic<bool>* cancel)
	{
		ServerInfo info;
		auto set = [](void* out, const EsRommServer* server) noexcept
		{ *static_cast<ServerInfo*>(out) = { server->isReachable, text(server->version), server->canPair, text(server->error) }; };
		es_romm_probe(host(), view(url), allowSelfSigned, cancel, &info, set);
		return info;
	}

	PairingRequest startDevicePairing(RommConfig& config, const std::atomic<bool>* cancel)
	{
		PairingRequest request;
		auto set = [](void* out, const EsRommInvitation* invitation) noexcept
		{
			auto& request = *static_cast<PairingRequest*>(out);
			request.deviceCode = text(invitation->deviceCode);
			request.userCode = text(invitation->userCode);
			request.pairingPageUrl = text(invitation->page);
			request.verificationUrl = text(invitation->address);
			request.interval = invitation->interval;
			request.expiresIn = invitation->expiresIn;
		};
		const EsRommAccount paired = account(config, cancel);
		request.ok = es_romm_pairing_start(&paired, &request, set, &request.error, append);
		return request;
	}

	PollState pollDevicePairing(RommConfig& config, const std::string& deviceCode, std::string& error, const std::atomic<bool>* cancel)
	{
		const EsRommAccount paired = account(config, cancel);
		std::string wrong;
		const auto state = static_cast<PollState>(es_romm_pairing_poll(&paired, view(deviceCode), &wrong, append));   // the same order
		if (state == PollState::FAILED)
			error = wrong;
		return state;
	}

	bool exchangePairingCode(RommConfig& config, const std::string& code, std::string& error, const std::atomic<bool>* cancel)
	{
		const EsRommAccount paired = account(config, cancel);
		std::string wrong;
		const bool isPaired = es_romm_pairing_exchange(&paired, view(code), &wrong, append);
		if (!isPaired)
			error = wrong;
		return isPaired;
	}
}   // namespace Romm
