#include "OldRommClient.h"

#include "EmulationStation.h"
#include "HttpReq.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <thread>

namespace OldRomm
{
	static const int API_TIMEOUT_SECONDS = 120;        // whole request
	static const int DOWNLOAD_STALL_SECONDS = 60;      // no byte received for that long

	RommClient::RommClient(const std::string& baseUrl, const std::string& token, bool allowSelfSigned)
		: mBaseUrl(normalizeUrl(baseUrl)), mToken(token), mAllowSelfSigned(allowSelfSigned)
	{
	}

	RommClient::RommClient(const RommConfig& config)
		: RommClient(config.baseUrl(), config.token, config.allowSelfSigned)
	{
	}

	std::string RommClient::url(const std::string& pathAndQuery) const
	{
		// RomM's download paths can hold spaces
		std::string path = Utils::String::replace(pathAndQuery, " ", "%20");

		if (path.empty() || path[0] != '/')
			return mBaseUrl + "/" + path;

		return mBaseUrl + path;
	}

	HttpResult RommClient::get(const std::string& pathAndQuery, const std::atomic<bool>* cancel, int timeoutSeconds, bool quietErrors)
	{
		return perform(pathAndQuery, nullptr, "", nullptr, cancel, timeoutSeconds > 0 ? timeoutSeconds : API_TIMEOUT_SECONDS, false, quietErrors);
	}

	HttpResult RommClient::postMultipart(const std::string& path, const std::string& body, const std::string& boundary, const std::atomic<bool>* cancel)
	{
		return perform(path, &body, "", nullptr, cancel, API_TIMEOUT_SECONDS, false, false, "multipart/form-data; boundary=" + boundary);
	}

	MultipartBody::MultipartBody()
	{
		static std::atomic<unsigned> counter(0);
		mBoundary = "----es-romm-" + std::to_string((unsigned long long)time(nullptr)) + "-" + std::to_string(++counter);
	}

	void MultipartBody::addField(const std::string& name, const std::string& value, const std::string& contentType)
	{
		mBody += "--" + mBoundary + "\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\nContent-Type: " + contentType + "\r\n\r\n" + value + "\r\n";
	}

	void MultipartBody::addFile(const std::string& name, const std::string& fileName, const std::string& content)
	{
		std::string safeName = Utils::String::replace(Utils::String::replace(fileName, "\"", "_"), "\r", "");
		safeName = Utils::String::replace(safeName, "\n", "");
		mBody += "--" + mBoundary + "\r\nContent-Disposition: form-data; name=\"" + name + "\"; filename=\"" + safeName +
			"\"\r\nContent-Type: application/octet-stream\r\n\r\n";
		mBody += content;
		mBody += "\r\n";
	}

	std::string MultipartBody::finish()
	{
		return mBody + "--" + mBoundary + "--\r\n";
	}

	HttpResult RommClient::postJson(const std::string& path, const std::string& json, const std::atomic<bool>* cancel, bool quietErrors)
	{
		return perform(path, &json, "", nullptr, cancel, API_TIMEOUT_SECONDS, false, quietErrors);
	}

	HttpResult RommClient::download(const std::string& pathAndQuery, const std::string& destFile,
		const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel)
	{
		auto start = std::chrono::steady_clock::now();
		HttpResult result = perform(pathAndQuery, nullptr, destFile, progress, cancel, DOWNLOAD_STALL_SECONDS, true);

		// Games (not media): size, time and speed, to compare with other tools
		long long size = result.ok() ? (long long)Utils::FileSystem::getFileSize(destFile) : 0;
		if (size >= 1024 * 1024)
		{
			double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			char line[160];
			snprintf(line, sizeof(line), "%.1f MB in %.1f s (%.1f MB/s)", size / 1e6, seconds, seconds > 0 ? size / 1e6 / seconds : 0.0);
			LOG(LogInfo) << "RomM: downloaded " << Utils::FileSystem::getFileName(destFile) << ": " << line;
		}

		return result;
	}

	HttpResult RommClient::perform(const std::string& pathAndQuery, const std::string* postData, const std::string& outputFile,
		const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, int timeoutSeconds, bool stallTimeout, bool quietErrors,
		const std::string& contentType)
	{
		HttpResult result;

		HttpReqOptions options;
		options.useCookieManager = false;
		options.outputFilename = outputFile;
		options.verifySsl = Utils::String::startsWith(Utils::String::toLower(mBaseUrl), "https://") && !mAllowSelfSigned;
		options.acceptCompressed = outputFile.empty(); // API responses only, never rom files
		options.quietErrors = quietErrors;
		options.customHeaders.push_back("Accept: application/json");

		if (!mToken.empty())
			options.customHeaders.push_back("Authorization: Bearer " + mToken);

		if (postData != nullptr)
		{
			options.customHeaders.push_back("Content-Type: " + contentType);
			// HttpReq only switches to POST when there is data: an empty JSON object is still valid JSON
			options.dataToPost = postData->empty() ? std::string("{}") : *postData;
		}

		std::string fullUrl = url(pathAndQuery);
		std::unique_ptr<HttpReq> req(new HttpReq(fullUrl, &options));

		auto start = std::chrono::steady_clock::now();
		auto lastActivity = start;
		long long lastPosition = -1;

		while (req->status() == HttpReq::REQ_IN_PROGRESS)
		{
			if (cancel != nullptr && cancel->load())
			{
				result.status = -1;
				result.cancelled = true;
				result.body = "cancelled";
				return result; // deleting the request aborts the transfer and removes the temporary file
			}

			auto now = std::chrono::steady_clock::now();
			bool moved = false;

			if (progress != nullptr || stallTimeout)
			{
				long long position = (long long)req->getPosition();
				if (position != lastPosition)
				{
					moved = true;
					lastPosition = position;
					lastActivity = now;

					if (progress != nullptr)
						progress(req->getPercent(), position < 0 ? 0 : position);
				}
			}

			auto reference = stallTimeout ? lastActivity : start;
			if (std::chrono::duration_cast<std::chrono::seconds>(now - reference).count() > timeoutSeconds)
			{
				LOG(LogWarning) << "RomM: request timed out " << fullUrl;
				result.status = -1;
				result.body = "timeout";
				return result;
			}

			// Data only moves when status() runs, and over HTTPS one call reads a part of what is
			// waiting: poll again at once while the transfer moves, pause only when it does not
			if (!moved)
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}

		result.status = (int)req->status();

		if (result.ok())
			result.body = outputFile.empty() ? req->getContent() : "";
		else
		{
			result.body = req->getErrorMsg();
			if (quietErrors)
			{
				LOG(LogDebug) << "RomM: " << fullUrl << " -> " << result.status << " " << result.body.substr(0, 300);
			}
			else
			{
				LOG(LogWarning) << "RomM: " << fullUrl << " -> " << result.status << " " << result.body.substr(0, 300);
			}
		}

		return result;
	}

	std::string errorDetail(const HttpResult& result)
	{
		if (result.cancelled)
			return "cancelled";

		Utils::Json::Document doc;
		if (doc.parse(result.body))
		{
			const Utils::Json::Value detail = doc.root()["detail"];
			if (detail.isText())
				return Json::str(doc.root(), "detail");

			if (detail.isArray() && detail.size() > 0 && detail.children()[0].isObject())
				return Json::str(detail.children()[0], "msg");
		}

		if (result.body.empty())
			return "HTTP " + std::to_string(result.status);

		return result.body.substr(0, 200);
	}

	const char* const PAIRING_SCOPES[] = {
		// Read scopes: catalog, metadata, covers, downloads and saves.
		// Write scopes: play sessions and save uploads; devices for save negotiation.
		"me.read", "platforms.read", "roms.read", "collections.read", "firmware.read",
		"assets.read", "assets.write", "devices.read", "devices.write", "roms.user.write",
		nullptr
	};

	static int majorVersion(const std::string& version)
	{
		std::string v = version;
		if (!v.empty() && (v[0] == 'v' || v[0] == 'V'))
			v = v.substr(1);

		auto end = v.find_first_not_of("0123456789");
		v = v.substr(0, end);
		if (v.empty())
			return -1;

		return atoi(v.c_str());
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

		Utils::Json::Document doc;
		doc.parse(res.body);
		info.version = Json::str(doc.root()["SYSTEM"], "VERSION");

		info.supportsDevicePairing = majorVersion(info.version) >= 5;
		return info;
	}

	PairingRequest startDevicePairing(RommConfig& config, const std::atomic<bool>* cancel)
	{
		PairingRequest ret;

		if (config.clientDeviceId.empty())
			config.clientDeviceId = newClientDeviceId();

		std::string scopes;
		for (int i = 0; PAIRING_SCOPES[i] != nullptr; i++)
		{
			if (!scopes.empty())
				scopes += ',';

			scopes += std::string("\"") + PAIRING_SCOPES[i] + "\"";
		}

		std::string body = "{"
			"\"client_device_identifier\":\"" + Json::escape(config.clientDeviceId) + "\","
			"\"name\":\"" + Json::escape(getDeviceName()) + "\","
			"\"client\":\"emulationstation-re\","
			"\"platform\":\"linux\","
			"\"client_version\":\"" + Json::escape(PROGRAM_VERSION_STRING) + "\","
			"\"requested_scopes\":[" + scopes + "]"
			"}";

		RommClient client(config.baseUrl(), "", config.allowSelfSigned);
		HttpResult res = client.postJson("/api/auth/device/init", body, cancel);
		if (!res.ok())
		{
			ret.error = errorDetail(res);
			return ret;
		}

		Utils::Json::Document doc;
		if (!doc.parse(res.body) || !doc.root().isObject())
		{
			ret.error = "invalid server response";
			return ret;
		}

		ret.deviceCode = Json::str(doc.root(), "device_code");
		ret.userCode = Json::str(doc.root(), "user_code");

		std::string path = Json::str(doc.root(), "verification_path");
		std::string pathComplete = Json::str(doc.root(), "verification_path_complete");

		// Paths are relative to the web UI: join them with the origin we were configured with
		ret.pairingPageUrl = path.empty() ? config.baseUrl() : client.url(path);
		ret.verificationUrl = pathComplete.empty() ? ret.pairingPageUrl : client.url(pathComplete);

		ret.interval = Json::smallInteger(doc.root(), "interval", 5);
		if (ret.interval <= 0)
			ret.interval = 5;

		ret.expiresIn = Json::smallInteger(doc.root(), "expires_in", 900);
		if (ret.expiresIn <= 0)
			ret.expiresIn = 900;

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
		// "authorization_pending" / "slow_down" are expected while the user approves: not worth a warning
		HttpResult res = client.postJson("/api/auth/device/token", "{\"device_code\":\"" + Json::escape(deviceCode) + "\"}", cancel, true);

		if (res.ok())
		{
			Utils::Json::Document doc;
			doc.parse(res.body);

			std::string token = Json::str(doc.root(), "access_token");
			if (token.empty())
			{
				error = "invalid server response";
				return PollState::FAILED;
			}

			config.token = token;
			config.tokenExpiresAt = Json::str(doc.root(), "expires_at");
			config.deviceId = Json::str(doc.root(), "device_id");
			config.pairedUrl = config.baseUrl();
			config.scopes = Json::join(doc.root(), "scopes", ",");

			refreshUsername(config, cancel);
			config.saveCredentials();
			return PollState::APPROVED;
		}

		if (res.cancelled)
		{
			error = "cancelled";
			return PollState::FAILED;
		}

		if (res.status == 429)
			return PollState::SLOW_DOWN;

		std::string detail = errorDetail(res);
		if (detail == "authorization_pending") return PollState::PENDING;
		if (detail == "slow_down")             return PollState::SLOW_DOWN;
		if (detail == "access_denied")         return PollState::DENIED;
		if (detail == "expired_token")         return PollState::EXPIRED;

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
		HttpResult res = client.postJson("/api/client-tokens/exchange", "{\"code\":\"" + Json::escape(trimmed) + "\"}", cancel);
		if (!res.ok())
		{
			error = (res.status == 404 || res.status == 429) ? "invalid or expired pairing code" : errorDetail(res);
			return false;
		}

		Utils::Json::Document doc;
		doc.parse(res.body);

		std::string token = Json::str(doc.root(), "raw_token");
		if (token.empty())
		{
			error = "invalid server response";
			return false;
		}

		config.token = token;
		config.tokenExpiresAt = Json::str(doc.root(), "expires_at");
		config.deviceId = "";
		config.pairedUrl = config.baseUrl();
		config.scopes = Json::join(doc.root(), "scopes", ",");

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

		Utils::Json::Document doc;
		doc.parse(res.body);
		std::string username = Json::str(doc.root(), "username");
		if (!username.empty())
			config.username = username;
	}
}   // namespace OldRomm
