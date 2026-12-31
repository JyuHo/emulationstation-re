// Pairs this device with a RomM server: from the page of the server, or with a code for the older ones. The token, its
// expiry, the device id and what it allows are kept in the RomM configuration. What the server answers is read in Rust:
// rust/es-utils/src/romm_client.rs.

#include "romm/RommAuth.h"
#include "romm/RommClient.h"
#include "romm/RommUrl.h"

#include "EmulationStation.h"
#include "Log.h"
#include "es_rust_romm_client.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace Romm
{
	static void setToken(void* out, const EsRommToken* token)
	{
		auto& config = *static_cast<RommConfig*>(out);
		config.token = text(token->token);
		config.tokenExpiresAt = text(token->expiresAt);
		config.deviceId = text(token->device);
		config.scopes = text(token->scopes);
		config.pairedUrl = config.baseUrl();
	}

	ServerInfo probeServer(const std::string& url, bool allowSelfSigned, const std::atomic<bool>* cancel)
	{
		ServerInfo info;

		if (normalizeUrl(url).empty())
		{
			info.error = "no server address";
			return info;
		}

		RommClient client(url, "", allowSelfSigned);
		HttpResult res = client.get("/api/heartbeat", cancel);
		if (!res.ok())
		{
			info.error = errorDetail(res);
			return info;
		}

		info.reachable = true;

		info.supportsDevicePairing = es_romm_version(view(res.body), &info.version, append);
		return info;
	}

	PairingRequest startDevicePairing(RommConfig& config, const std::atomic<bool>* cancel)
	{
		PairingRequest ret;

		if (config.clientDeviceId.empty())
			config.clientDeviceId = newClientDeviceId();

		const std::string name = getDeviceName();
		std::string body;
		es_romm_pairing_request(view(config.clientDeviceId), view(name), view(PROGRAM_VERSION_STRING), &body, append);

		RommClient client(config.baseUrl(), "", config.allowSelfSigned);
		HttpResult res = client.postJson("/api/auth/device/init", body, cancel);
		if (!res.ok())
		{
			ret.error = errorDetail(res);
			return ret;
		}

		auto set = [](void* out, const EsRommInvitation* invitation)
		{
			auto& request = *static_cast<PairingRequest*>(out);
			request.deviceCode = text(invitation->deviceCode);
			request.userCode = text(invitation->userCode);
			request.pairingPageUrl = text(invitation->page);
			request.verificationUrl = text(invitation->address);
			request.interval = invitation->interval;
			request.expiresIn = invitation->expiresIn;
		};
		const std::string server = config.baseUrl();
		if (!es_romm_invitation(view(server), view(res.body), &ret, set))
		{
			ret.error = "invalid server response";
			return ret;
		}

		ret.ok = !ret.deviceCode.empty() && !ret.userCode.empty();
		if (!ret.ok)
			ret.error = "invalid server response";

		// Keep the generated device identifier even if the pairing is never completed
		config.saveCredentials();
		return ret;
	}

	PollState pollDevicePairing(RommConfig& config, const std::string& deviceCode, std::string& error, const std::atomic<bool>* cancel)
	{
		RommClient client(config.baseUrl(), "", config.allowSelfSigned);
		std::string body;
		es_romm_device_token_request(view(deviceCode), &body, append);
		// "authorization_pending" / "slow_down" are expected while the user approves: not worth a warning
		HttpResult res = client.postJson("/api/auth/device/token", body, cancel, true);

		if (res.ok())
		{
			if (!es_romm_token(view(res.body), false, &config, setToken))
			{
				error = "invalid server response";
				return PollState::FAILED;
			}

			refreshUsername(config, cancel);
			config.saveCredentials();
			return PollState::APPROVED;
		}

		if (res.cancelled)
		{
			error = "cancelled";
			return PollState::FAILED;
		}

		const std::string detail = errorDetail(res);
		const auto state = static_cast<PollState>(es_romm_refusal(res.status, view(detail)));   // the same order
		if (state != PollState::FAILED)
			return state;

		LOG(LogWarning) << "RomM: device pairing failed : " << res.status << " " << detail;
		error = detail;
		return PollState::FAILED;
	}

	bool exchangePairingCode(RommConfig& config, const std::string& code, std::string& error, const std::atomic<bool>* cancel)
	{
		std::string trimmed = Utils::String::trim(code);
		if (trimmed.empty())
		{
			error = "no pairing code entered";
			return false;
		}

		RommClient client(config.baseUrl(), "", config.allowSelfSigned);
		std::string body;
		es_romm_code_exchange_request(view(trimmed), &body, append);
		HttpResult res = client.postJson("/api/client-tokens/exchange", body, cancel);
		if (!res.ok())
		{
			const std::string detail = errorDetail(res);
			es_romm_exchange_error(res.status, view(detail), &error, append);
			return false;
		}

		if (!es_romm_token(view(res.body), true, &config, setToken))
		{
			error = "invalid server response";
			return false;
		}
		config.deviceId = "";

		// Check that the token can actually read the library
		RommClient authed(config);
		HttpResult check = authed.get("/api/platforms", cancel);
		if (!check.ok())
		{
			error = errorDetail(check);
			config.token = "";
			config.pairedUrl = "";
			return false;
		}

		refreshUsername(config, cancel);
		config.saveCredentials();
		return true;
	}

	void refreshUsername(RommConfig& config, const std::atomic<bool>* cancel)
	{
		RommClient client(config);
		HttpResult res = client.get("/api/users/me", cancel);
		if (!res.ok())
			return;

		std::string username;
		es_romm_user_name(view(res.body), &username, append);
		if (!username.empty())
			config.username = username;
	}
}
