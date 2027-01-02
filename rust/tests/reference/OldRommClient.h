#pragma once

// The C++ code of the client of RomM and of the pairing, before they were ported to Rust.

#include "romm/RommConfig.h"
#include "romm/RommJson.h"
#include "romm/RommUrl.h"

#include <atomic>
#include <functional>
#include <string>

namespace OldRomm
{
	using Romm::normalizeUrl;
	using Romm::RommConfig;
	namespace Json = Romm::Json;

	std::string newClientDeviceId();
	std::string getDeviceName();

	struct HttpResult
	{
		int status = 0;        // HTTP status, or 3/4 (HttpReq IO errors), or -1 when cancelled / timed out
		std::string body;      // response body (success) or error body / message (failure)
		bool cancelled = false;

		bool ok() const { return status >= 200 && status <= 299; }
		bool unauthorized() const { return status == 401 || status == 403; }
	};

	// Thin synchronous client over HttpReq. Meant to be used from worker threads.
	class RommClient
	{
	public:
		RommClient(const std::string& baseUrl, const std::string& token, bool allowSelfSigned);
		explicit RommClient(const RommConfig& config);

		// timeoutSeconds: 0 for the default
		HttpResult get(const std::string& pathAndQuery, const std::atomic<bool>* cancel = nullptr, int timeoutSeconds = 0, bool quietErrors = false);
		// quietErrors: HTTP errors that are an expected answer (device pairing polls) are logged at debug level only
		HttpResult postJson(const std::string& path, const std::string& json, const std::atomic<bool>* cancel = nullptr, bool quietErrors = false);

		HttpResult postMultipart(const std::string& path, const std::string& body, const std::string& boundary, const std::atomic<bool>* cancel = nullptr);

		// Streams to destFile (HttpReq writes destFile.tmp then renames it on success).
		HttpResult download(const std::string& pathAndQuery, const std::string& destFile,
			const std::function<void(int percent, long long bytes)>& progress, const std::atomic<bool>* cancel);

		std::string url(const std::string& pathAndQuery) const;
		const std::string& baseUrl() const { return mBaseUrl; }

	private:
		HttpResult perform(const std::string& pathAndQuery, const std::string* postData, const std::string& outputFile,
			const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, int timeoutSeconds, bool stallTimeout, bool quietErrors = false,
			const std::string& contentType = "application/json");

		std::string mBaseUrl;
		std::string mToken;
		bool mAllowSelfSigned;
	};

	// multipart/form-data, binary safe
	class MultipartBody
	{
	public:
		MultipartBody();
		void addField(const std::string& name, const std::string& value, const std::string& contentType = "application/json");
		void addFile(const std::string& name, const std::string& fileName, const std::string& content);
		std::string finish();
		const std::string& boundary() const { return mBoundary; }

	private:
		std::string mBoundary;
		std::string mBody;
	};

	// Extracts {"detail": "..."} from a FastAPI error body (or returns the body itself)
	std::string errorDetail(const HttpResult& result);

	// Scopes requested at pairing time. ES-RE asks for read-only access for the catalog,
	// metadata, covers and downloads; write scopes are added when a feature needs them.
	extern const char* const PAIRING_SCOPES[];

	struct ServerInfo
	{
		bool reachable = false;
		std::string version;
		bool supportsDevicePairing = false;  // RomM 5.0+
		std::string error;
	};

	struct PairingRequest
	{
		bool ok = false;
		std::string error;
		std::string deviceCode;
		std::string userCode;
		std::string verificationUrl;   // full URL, carries the user code (for the QR code)
		std::string pairingPageUrl;    // full URL without the code (to type by hand)
		int interval = 5;              // seconds
		int expiresIn = 900;           // seconds
	};

	enum class PollState { PENDING, SLOW_DOWN, DENIED, EXPIRED, APPROVED, FAILED };

	// GET /api/heartbeat (no auth)
	ServerInfo probeServer(const std::string& url, bool allowSelfSigned, const std::atomic<bool>* cancel = nullptr);

	// POST /api/auth/device/init. Generates and stores config.clientDeviceId when missing.
	PairingRequest startDevicePairing(RommConfig& config, const std::atomic<bool>* cancel = nullptr);

	// POST /api/auth/device/token, one poll. On APPROVED, config holds the new token and is saved.
	PollState pollDevicePairing(RommConfig& config, const std::string& deviceCode, std::string& error, const std::atomic<bool>* cancel = nullptr);

	// POST /api/client-tokens/exchange (pairing code created in the RomM web UI). Saves config on success.
	bool exchangePairingCode(RommConfig& config, const std::string& code, std::string& error, const std::atomic<bool>* cancel = nullptr);

	// GET /api/users/me, fills config.username (best effort)
	void refreshUsername(RommConfig& config, const std::atomic<bool>* cancel = nullptr);
}   // namespace OldRomm
