// Compares the Rust external storage state machine (es-utils/src/window_storage.rs, through
// es_rust_window_storage.h) with the old C++ logic of WindowStorage.cpp that it replaced.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_window_storage.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace
{
	std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced
	size_t checks = 0;
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	bool yes()
	{
		return (generator() & 1) != 0;
	}

	void check(bool same, const std::string& what)
	{
		++checks;
		if (!same && ++failures <= 20)
			std::printf("FAILED %s\n", what.c_str());
	}

	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	//////////////////////////////////////////////////////////////////////////
	// Translations: the old code called _("literal") and the Rust code calls the callback with
	// the matching EsStorageMessage. Both go through translate(), so different pieces stay
	// distinguishable and arbitrary bytes are kept without a real gettext.

	int translationMode = 0;

	std::string translate(const char* key)
	{
		switch (translationMode)
		{
		case 1:
			return std::string("<") + key + ">";
		case 2:
		{
			std::string out;
			out.push_back(static_cast<char>(0xFF));
			out += key;
			out.append(":\0\xC3\xA9\n", 5);   // colon, NUL, UTF-8 e-acute, newline
			return out;
		}
		default:
			return key;
		}
	}

	const char* messageKey(EsStorageMessage message)
	{
		switch (message)
		{
		case EsStorageMessage::GameDriveDetected:
			return "GAME DRIVE DETECTED";
		case EsStorageMessage::Device:
			return "DEVICE";
		case EsStorageMessage::Model:
			return "MODEL";
		case EsStorageMessage::Size:
			return "SIZE";
		case EsStorageMessage::Mount:
			return "MOUNT";
		case EsStorageMessage::MergePrompt:
			return "Merge games from this drive partition now?";
		case EsStorageMessage::MergeFutureBoots:
			return "(This will also apply on future boots)";
		case EsStorageMessage::NewDriveDetected:
			return "NEW DRIVE DETECTED";
		case EsStorageMessage::FormatPrompt:
			return "Format and prepare this drive for game storage?";
		case EsStorageMessage::FormatErases:
			return "(ALL EXISTING DATA WILL BE ERASED)";
		case EsStorageMessage::NotAvailable:
			return "N/A";
		case EsStorageMessage::NoIgnoreThisTime:
			return "NO, IGNORE THIS TIME";
		case EsStorageMessage::NoIgnoreForever:
			return "NO, IGNORE FOREVER";
		case EsStorageMessage::YesMergeDrive:
			return "YES, MERGE DRIVE";
		case EsStorageMessage::Yes:
			return "YES";
		case EsStorageMessage::No:
			return "NO";
		case EsStorageMessage::YesFormatMerge:
			return "YES, FORMAT & MERGE";
		case EsStorageMessage::NoIgnore:
			return "NO, IGNORE";
		case EsStorageMessage::AreYouSure:
			return "ARE YOU SURE?";
		case EsStorageMessage::MergeFailed:
			return "MERGE FAILED";
		case EsStorageMessage::FormatFailed:
			return "FORMAT FAILED";
		case EsStorageMessage::CheckLogs:
			return "Please check the logs.";
		case EsStorageMessage::Ok:
			return "OK";
		case EsStorageMessage::MergeRequested:
			return "Merge requested... Please wait.";
		case EsStorageMessage::StartingFormat:
			return "Starting format process...";
		case EsStorageMessage::AddingIgnore:
			return "Adding drive to ignore list...";
		case EsStorageMessage::ReloadedGames:
			return "Reloaded the games list...";
		}
		return "";
	}

	std::string tr(const char* key)
	{
		return translate(key);
	}

	//////////////////////////////////////////////////////////////////////////
	// Observable action, the same shape on both sides.

	enum class Step
	{
		None,
		Prompt,
		Start,
		Reload,
	};

	enum class Operation
	{
		Merge,
		Format,
		Ignore,
	};

	enum class Button
	{
		Dismiss,
		IgnoreForever,
		Merge,
		ConfirmFormat,
		Format,
	};

	struct Action
	{
		Step step = Step::None;
		Operation operation = Operation::Merge;
		std::string message;
		std::string notification;
		std::vector<std::string> labels;
		std::vector<Button> buttons;
		std::string mountPoint;
		std::string deviceName;
		std::string uniqueId;
	};

	std::string describe(const std::string& text)
	{
		std::string out;
		char hex[8];
		for (unsigned char byte : text)
		{
			if (byte >= 32 && byte < 127)
				out.push_back(static_cast<char>(byte));
			else
			{
				std::snprintf(hex, sizeof(hex), "\\x%02X", byte);
				out += hex;
			}
		}
		return out;
	}

	bool sameButtons(const std::vector<Button>& left, const std::vector<Button>& right)
	{
		return left == right;
	}

	void compareActions(const char* what, const Action& got, const Action& expected)
	{
		const std::string name = what;
		check(got.step == expected.step, name + " step");
		check(got.operation == expected.operation, name + " operation");
		check(got.message == expected.message,
		    name + " message got=\"" + describe(got.message) + "\" expected=\"" + describe(expected.message) + "\"");
		check(got.notification == expected.notification,
		    name + " notification got=\"" + describe(got.notification) + "\" expected=\"" + describe(expected.notification) + "\"");
		check(got.labels == expected.labels, name + " labels");
		check(sameButtons(got.buttons, expected.buttons), name + " buttons");
		check(got.mountPoint == expected.mountPoint, name + " mountPoint");
		check(got.deviceName == expected.deviceName, name + " deviceName");
		check(got.uniqueId == expected.uniqueId, name + " uniqueId");
	}

	//////////////////////////////////////////////////////////////////////////
	// The old C++ code, copied and adapted from WindowStorage.cpp before the port.

	namespace Old
	{
		std::vector<std::string> split(const std::string& s, char separator, bool removeEmptyEntries = false)
		{
			std::vector<std::string> output;
			if (s.empty())
				return output;

			const char* src = s.c_str();
			while (true)
			{
				const char* d = std::strchr(src, separator);
				size_t len = d ? static_cast<size_t>(d - src) : std::strlen(src);
				if (len || !removeEmptyEntries)
					output.push_back(std::string(src, len));
				if (d)
					src += len + 1;
				else
					break;
			}
			return output;
		}

		enum class Prompt
		{
			None,
			MergeUnique,
			MergeDirect,
			FormatUnique,
			FormatDirect,
			ConfirmFormat,
			MergeFailed,
			FormatFailed,
		};

		enum class OperationKind
		{
			None,
			Merge,
			Format,
			Ignore,
		};

		enum class Pending
		{
			Idle,
			Prompt,
			Merge,
			Format,
			Ignore,
		};

		struct Request
		{
			std::string deviceName;
			std::string deviceModel;
			std::string deviceSize;
			std::string mountPoint;
			std::string uniqueId;
		};

		class WindowStorage
		{
		  public:
			std::deque<std::string> queue;
			bool processing = false;
			bool needReload = false;
			bool hasReloadCallback = false;

			Pending pending() const
			{
				if (prompt != Prompt::None)
					return Pending::Prompt;
				switch (operation)
				{
				case OperationKind::Merge:
					return Pending::Merge;
				case OperationKind::Format:
					return Pending::Format;
				case OperationKind::Ignore:
					return Pending::Ignore;
				default:
					return Pending::Idle;
				}
			}

			size_t promptButtons() const
			{
				switch (prompt)
				{
				case Prompt::MergeUnique:
				case Prompt::FormatUnique:
					return 3;
				case Prompt::MergeDirect:
				case Prompt::FormatDirect:
				case Prompt::ConfirmFormat:
					return 2;
				case Prompt::MergeFailed:
				case Prompt::FormatFailed:
					return 1;
				default:
					return 0;
				}
			}

			size_t queueSize() const
			{
				return queue.size();
			}

			Action process(const std::string& line)
			{
				if (!line.empty())
				{
					queue.push_back(line);
					if (processing)
						return Action();
				}

				if (queue.empty())
					return Action();

				processing = true;
				std::string currentTask = queue.front();
				queue.pop_front();
				prompt = Prompt::None;
				operation = OperationKind::None;
				return startTask(currentTask);
			}

			Action choose(size_t button)
			{
				switch (prompt)
				{
				case Prompt::MergeUnique:
					if (button == 0)
					{
						prompt = Prompt::None;
						return processNext();
					}
					if (button == 1)
						return startIgnore();
					if (button == 2)
						return startMerge();
					break;
				case Prompt::MergeDirect:
					if (button == 0)
						return startMerge();
					if (button == 1)
					{
						prompt = Prompt::None;
						return processNext();
					}
					break;
				case Prompt::FormatUnique:
					if (button == 0)
					{
						prompt = Prompt::None;
						return processNext();
					}
					if (button == 1)
						return startIgnore();
					if (button == 2)
						return confirmFormat();
					break;
				case Prompt::FormatDirect:
					if (button == 0)
					{
						prompt = Prompt::None;
						return processNext();
					}
					if (button == 1)
						return confirmFormat();
					break;
				case Prompt::ConfirmFormat:
					if (button == 0)
					{
						prompt = Prompt::None;
						return processNext();
					}
					if (button == 1)
					{
						prompt = Prompt::None;
						return startFormat();
					}
					break;
				case Prompt::MergeFailed:
				case Prompt::FormatFailed:
					if (button == 0)
					{
						prompt = Prompt::None;
						return processNext();
					}
					break;
				default:
					break;
				}
				return Action();
			}

			Action mergeDone(bool success)
			{
				if (operation != OperationKind::Merge)
					return Action();
				operation = OperationKind::None;
				if (!success)
				{
					prompt = Prompt::MergeFailed;
					Action action;
					action.step = Step::Prompt;
					action.message = tr("MERGE FAILED") + "\n" + tr("Please check the logs.");
					action.labels = { tr("OK") };
					action.buttons = { Button::Dismiss };
					return action;
				}
				return processNext();
			}

			Action formatDone(bool success)
			{
				if (operation != OperationKind::Format)
					return Action();
				operation = OperationKind::None;
				if (!success)
				{
					prompt = Prompt::FormatFailed;
					Action action;
					action.step = Step::Prompt;
					action.message = tr("FORMAT FAILED") + "\n" + tr("Please check the logs.");
					action.labels = { tr("OK") };
					action.buttons = { Button::Dismiss };
					return action;
				}
				return processNext();
			}

			Action ignoreDone()
			{
				if (operation != OperationKind::Ignore)
					return Action();
				operation = OperationKind::None;
				return processNext();
			}

		  private:
			Prompt prompt = Prompt::None;
			OperationKind operation = OperationKind::None;
			Request current;

			Action startMerge()
			{
				prompt = Prompt::None;
				Action action;
				action.step = Step::Start;
				action.operation = Operation::Merge;
				action.notification = tr("Merge requested... Please wait.");
				action.mountPoint = current.mountPoint;
				needReload = true;
				operation = OperationKind::Merge;
				return action;
			}

			Action startIgnore()
			{
				prompt = Prompt::None;
				Action action;
				action.step = Step::Start;
				action.operation = Operation::Ignore;
				action.notification = tr("Adding drive to ignore list...");
				action.uniqueId = current.uniqueId;
				operation = OperationKind::Ignore;
				return action;
			}

			Action confirmFormat()
			{
				prompt = Prompt::ConfirmFormat;
				Action action;
				action.step = Step::Prompt;
				action.message = tr("ARE YOU SURE?");
				action.labels = { tr("NO"), tr("YES") };
				action.buttons = { Button::Dismiss, Button::Format };
				return action;
			}

			Action startFormat()
			{
				Action action;
				action.step = Step::Start;
				action.operation = Operation::Format;
				action.notification = tr("Starting format process...");
				action.deviceName = current.deviceName;
				needReload = true;
				operation = OperationKind::Format;
				return action;
			}

			Action processNext()
			{
				if (queue.empty())
				{
					processing = false;
					if (needReload && hasReloadCallback)
					{
						Action action;
						action.step = Step::Reload;
						action.notification = tr("Reloaded the games list...");
						needReload = false;
						return action;
					}
					return Action();
				}
				return process("");
			}

			Action startTask(const std::string& currentTask)
			{
				std::vector<std::string> parts = split(currentTask, ':');
				if (parts.empty())
					return processNext();

				const std::string& type = parts[0];
				if (type == "REQUEST_MERGE" && parts.size() >= 5)
				{
					current = Request();
					current.deviceName = parts[1];
					current.deviceModel = parts[2];
					current.deviceSize = parts[3];
					current.mountPoint = parts[4];
					current.uniqueId = (parts.size() > 5 && !parts[5].empty()) ? parts[5] : "";

					std::string message = tr("GAME DRIVE DETECTED") + "\n\n" +
					    tr("DEVICE") + ": " + current.deviceName + "\n" +
					    tr("MODEL") + ": " + current.deviceModel + "\n" +
					    tr("SIZE") + ": " + current.deviceSize + "\n" +
					    tr("MOUNT") + ": " + current.mountPoint + "\n\n" +
					    tr("Merge games from this drive partition now?") + "\n" +
					    tr("(This will also apply on future boots)");

					Action action;
					action.step = Step::Prompt;
					action.message = message;
					if (!current.uniqueId.empty())
					{
						prompt = Prompt::MergeUnique;
						action.labels = { tr("NO, IGNORE THIS TIME"), tr("NO, IGNORE FOREVER"), tr("YES, MERGE DRIVE") };
						action.buttons = { Button::Dismiss, Button::IgnoreForever, Button::Merge };
					}
					else
					{
						prompt = Prompt::MergeDirect;
						action.labels = { tr("YES"), tr("NO") };
						action.buttons = { Button::Merge, Button::Dismiss };
					}
					return action;
				}
				else if (type == "REQUEST_FORMAT" && parts.size() >= 2)
				{
					current = Request();
					current.deviceName = parts[1];
					current.deviceModel = (parts.size() > 2 && !parts[2].empty()) ? parts[2] : tr("N/A");
					current.deviceSize = (parts.size() > 3 && !parts[3].empty()) ? parts[3] : tr("N/A");
					current.uniqueId = (parts.size() > 4 && !parts[4].empty()) ? parts[4] : "";

					std::string message = tr("NEW DRIVE DETECTED") + "\n\n" +
					    tr("DEVICE") + ": " + current.deviceName + "\n" +
					    tr("MODEL") + ": " + current.deviceModel + "\n" +
					    tr("SIZE") + ": " + current.deviceSize + "\n\n" +
					    tr("Format and prepare this drive for game storage?") + "\n" +
					    tr("(ALL EXISTING DATA WILL BE ERASED)");

					Action action;
					action.step = Step::Prompt;
					action.message = message;
					if (!current.uniqueId.empty())
					{
						prompt = Prompt::FormatUnique;
						action.labels = { tr("NO, IGNORE THIS TIME"), tr("NO, IGNORE FOREVER"), tr("YES, FORMAT & MERGE") };
						action.buttons = { Button::Dismiss, Button::IgnoreForever, Button::ConfirmFormat };
					}
					else
					{
						prompt = Prompt::FormatDirect;
						action.labels = { tr("NO, IGNORE"), tr("YES, FORMAT & MERGE") };
						action.buttons = { Button::Dismiss, Button::ConfirmFormat };
					}
					return action;
				}

				return processNext();
			}
		};
	}   // namespace Old

	void sayCallback(void*, EsStorageMessage message, void* out, EsAppend append) noexcept
	{
		std::string words = translate(messageKey(message));
		append(out, reinterpret_cast<const uint8_t*>(words.data()), words.size());
	}

	void giveCallback(void* context, EsStorageField field, size_t index, EsText text) noexcept
	{
		auto& action = *static_cast<Action*>(context);
		std::string value;
		if (text.length != 0)
			value.assign(reinterpret_cast<const char*>(text.data), text.length);

		switch (field)
		{
		case EsStorageField::Message:
			action.message = value;
			break;
		case EsStorageField::Notification:
			action.notification = value;
			break;
		case EsStorageField::Button:
			if (index < 3)
			{
				if (action.labels.size() <= index)
					action.labels.resize(index + 1);
				action.labels[index] = value;
			}
			break;
		case EsStorageField::MountPoint:
			action.mountPoint = value;
			break;
		case EsStorageField::DeviceName:
			action.deviceName = value;
			break;
		case EsStorageField::UniqueId:
			action.uniqueId = value;
			break;
		}
	}

	Button buttonOf(EsStorageButton button)
	{
		switch (button)
		{
		case EsStorageButton::Dismiss:
			return Button::Dismiss;
		case EsStorageButton::IgnoreForever:
			return Button::IgnoreForever;
		case EsStorageButton::Merge:
			return Button::Merge;
		case EsStorageButton::ConfirmFormat:
			return Button::ConfirmFormat;
		case EsStorageButton::Format:
			return Button::Format;
		}
		return Button::Dismiss;
	}

	void finishAction(Action& action, const EsStorageReply& reply)
	{
		switch (reply.step)
		{
		case EsStorageStep::None:
			action.step = Step::None;
			break;
		case EsStorageStep::Prompt:
			action.step = Step::Prompt;
			action.buttons.resize(std::min<size_t>(reply.buttonCount, 3));
			for (size_t i = 0; i < action.buttons.size(); ++i)
				action.buttons[i] = buttonOf(reply.buttons[i]);
			break;
		case EsStorageStep::Start:
			action.step = Step::Start;
			switch (reply.operation)
			{
			case EsStorageOperation::Merge:
				action.operation = Operation::Merge;
				break;
			case EsStorageOperation::Format:
				action.operation = Operation::Format;
				break;
			case EsStorageOperation::Ignore:
				action.operation = Operation::Ignore;
				break;
			}
			break;
		case EsStorageStep::Reload:
			action.step = Step::Reload;
			break;
		}
	}

	EsStorageReply callProcess(EsWindowStorage* state, const std::string& line, Action& action)
	{
		const EsStorageTexts texts = { nullptr, sayCallback };
		EsStorageReply reply = es_window_storage_process(state, view(line), &texts, &action, giveCallback);
		finishAction(action, reply);
		return reply;
	}

	EsStorageReply callChoose(EsWindowStorage* state, size_t button, Action& action)
	{
		const EsStorageTexts texts = { nullptr, sayCallback };
		EsStorageReply reply = es_window_storage_choose(state, button, &texts, &action, giveCallback);
		finishAction(action, reply);
		return reply;
	}

	EsStorageReply callMergeDone(EsWindowStorage* state, bool success, Action& action)
	{
		const EsStorageTexts texts = { nullptr, sayCallback };
		EsStorageReply reply = es_window_storage_merge_done(state, success, &texts, &action, giveCallback);
		finishAction(action, reply);
		return reply;
	}

	EsStorageReply callFormatDone(EsWindowStorage* state, bool success, Action& action)
	{
		const EsStorageTexts texts = { nullptr, sayCallback };
		EsStorageReply reply = es_window_storage_format_done(state, success, &texts, &action, giveCallback);
		finishAction(action, reply);
		return reply;
	}

	EsStorageReply callIgnoreDone(EsWindowStorage* state, Action& action)
	{
		const EsStorageTexts texts = { nullptr, sayCallback };
		EsStorageReply reply = es_window_storage_ignore_done(state, &texts, &action, giveCallback);
		finishAction(action, reply);
		return reply;
	}

	class Harness
	{
	  public:
		Old::WindowStorage old;
		EsWindowStorage* rust = es_window_storage_new();

		~Harness()
		{
			es_window_storage_free(rust);
		}

		void setReloadCallback(bool hasCallback)
		{
			old.hasReloadCallback = hasCallback;
			es_window_storage_set_reload_callback(rust, hasCallback);
			compareState("set reload callback");
		}

		Action submit(const std::string& line)
		{
			Action expected = old.process(line);
			Action got;
			callProcess(rust, line, got);
			compareActions("process", got, expected);
			compareState("after process");
			return got;
		}

		Action choose(size_t button)
		{
			Action expected = old.choose(button);
			Action got;
			callChoose(rust, button, got);
			compareActions("choose", got, expected);
			compareState("after choose");
			return got;
		}

		Action mergeDone(bool success)
		{
			Action expected = old.mergeDone(success);
			Action got;
			callMergeDone(rust, success, got);
			compareActions("mergeDone", got, expected);
			compareState("after mergeDone");
			return got;
		}

		Action formatDone(bool success)
		{
			Action expected = old.formatDone(success);
			Action got;
			callFormatDone(rust, success, got);
			compareActions("formatDone", got, expected);
			compareState("after formatDone");
			return got;
		}

		Action ignoreDone()
		{
			Action expected = old.ignoreDone();
			Action got;
			callIgnoreDone(rust, got);
			compareActions("ignoreDone", got, expected);
			compareState("after ignoreDone");
			return got;
		}

		void compareState(const char* what)
		{
			const std::string name = what;
			check(es_window_storage_is_processing(rust) == old.processing, name + " processing");
			check(es_window_storage_queue_size(rust) == old.queueSize(), name + " queue size");
			check(es_window_storage_needs_reload(rust) == old.needReload, name + " need reload");
		}
	};

	//////////////////////////////////////////////////////////////////////////
	// Edge lines and deterministic random requests.

	std::string withNul(std::string before, std::string after)
	{
		before.push_back('\0');
		before += after;
		return before;
	}

	std::vector<std::string> edgeLines()
	{
		return {
			"",
			"REQUEST_MERGE",
			"REQUEST_MERGE:",
			"REQUEST_MERGE:a",
			"REQUEST_MERGE:a:b",
			"REQUEST_MERGE:a:b:c",
			"REQUEST_MERGE:a:b:c:d",
			"REQUEST_MERGE:a:b:c:d:e",
			"REQUEST_MERGE:a:b:c:d:e:extra",
			"REQUEST_MERGE:a:b:c:d:e:extra:more",
			"REQUEST_MERGE:a:b:c:d:uid:extra",
			"REQUEST_MERGE::::",
			"REQUEST_MERGE:::::",
			"REQUEST_MERGE:a:b:c:d:",
			"REQUEST_MERGE:a:b:c:d::ignored",
			"REQUEST_MERGE:a::c:d:uid",
			"REQUEST_MERGE::b::d::ignored",
			"REQUEST_FORMAT",
			"REQUEST_FORMAT:",
			"REQUEST_FORMAT:USB",
			"REQUEST_FORMAT:USB:",
			"REQUEST_FORMAT:USB:Model",
			"REQUEST_FORMAT:USB:Model:",
			"REQUEST_FORMAT:USB:Model:16G",
			"REQUEST_FORMAT:USB:Model:16G:",
			"REQUEST_FORMAT:USB:Model:16G:uid",
			"REQUEST_FORMAT:USB:Model:16G:uid:extra",
			"REQUEST_FORMAT:USB:::",
			"REQUEST_FORMAT:USB::16G:uid",
			"REQUEST_FORMAT:USB:Model::uid",
			"REQUEST_FORMAT::Model:16G:uid",
			"REQUEST_FORMAT:USB:Model:16G::ignored",
			"request_merge:a:b:c:d:e",
			"request_format:a:b:c:d",
			"REQUEST_MERGE :a:b:c:d:e",
			"REQUEST_FORMAT :a:b:c:d",
			"REQUEST_MERGE:a:b:c:d:uid\xFF",
			"REQUEST_FORMAT:\xC3\xA9:\xFF::uid\x80",
			withNul("REQUEST_FORMAT:a:b:c:d:e", "f"),
			withNul("REQUEST_MERGE:a:b:c:d:uid", ":ignored"),
			withNul("REQUEST_FORMAT", ":ignored"),
			withNul("REQUEST_FORMAT:a", "b:c:uid"),
			"garbage",
			"::",
			"REQUEST_MERGE:::::::",
			"REQUEST_FORMAT:::::::",
		};
	}

	std::string randomSegment()
	{
		static const std::vector<std::string> segments = {
			"", "", "a", "USB", "Model", "16G", "/media/usb", "uid", "N/A", ":",
			" ", "\xFF", "\xC3\xA9", std::string(1, '\0'), "x:y", "two words"
		};
		return segments[below(segments.size())];
	}

	std::string randomRequestLine(bool allowEmpty)
	{
		if (allowEmpty && below(20) == 0)
			return "";

		std::string line;
		const size_t kind = below(10);
		if (kind < 4)
			line = "REQUEST_MERGE";
		else if (kind < 8)
			line = "REQUEST_FORMAT";
		else if (kind == 8)
			line = "request_merge";
		else
			line = "REQUEST_OTHER";

		const size_t count = below(9);
		for (size_t i = 0; i < count; ++i)
		{
			line += ':';
			line += randomSegment();
		}
		if (line.empty())
			line = "REQUEST_FORMAT";
		return line;
	}

	std::string randomGarbageLine()
	{
		static const char bytes[] = { ':', ':', 'a', 'b', 'R', 'E', 'Q', ' ', '\0', static_cast<char>(0xFF), static_cast<char>(0xC3) };
		const size_t length = 1 + below(30);
		std::string line;
		for (size_t i = 0; i < length; ++i)
			line.push_back(bytes[below(sizeof(bytes))]);
		return line;
	}

	//////////////////////////////////////////////////////////////////////////
	// Tests.

	void testExactMessages()
	{
		translationMode = 0;
		{
			Harness h;
			h.setReloadCallback(true);
			Action got = h.submit("REQUEST_MERGE:USB:Model:16G:/media/usb:uid:extra");
			check(got.step == Step::Prompt, "merge prompt");
			check(got.message ==
			        "GAME DRIVE DETECTED\n\nDEVICE: USB\nMODEL: Model\nSIZE: 16G\nMOUNT: /media/usb\n\n"
			        "Merge games from this drive partition now?\n(This will also apply on future boots)",
			    "exact merge message");
			check(got.labels == std::vector<std::string>{ "NO, IGNORE THIS TIME", "NO, IGNORE FOREVER", "YES, MERGE DRIVE" },
			    "exact merge labels");
			check(got.buttons == std::vector<Button>{ Button::Dismiss, Button::IgnoreForever, Button::Merge },
			    "exact merge buttons");

			Action start = h.choose(2);
			check(start.notification == "Merge requested... Please wait.", "exact merge notification");
			Action failed = h.mergeDone(false);
			check(failed.message == "MERGE FAILED\nPlease check the logs.", "exact merge failure");
			check(failed.labels == std::vector<std::string>{ "OK" }, "exact merge failure label");
			Action reload = h.choose(0);
			check(reload.step == Step::Reload && reload.notification == "Reloaded the games list...",
			    "exact reload notification");
			check(!h.old.processing && !h.old.needReload, "merge failure completed");
		}
		{
			Harness h;
			h.setReloadCallback(true);
			Action got = h.submit("REQUEST_MERGE:USB:Model:16G:/media/usb");
			check(got.labels == std::vector<std::string>{ "YES", "NO" }, "exact merge direct labels");
			check(got.buttons == std::vector<Button>{ Button::Merge, Button::Dismiss }, "exact merge direct buttons");
			h.choose(0);
			h.mergeDone(true);
		}
		{
			Harness h;
			h.setReloadCallback(true);
			Action got = h.submit("REQUEST_FORMAT:USB::16G");
			check(got.message ==
			        "NEW DRIVE DETECTED\n\nDEVICE: USB\nMODEL: N/A\nSIZE: 16G\n\n"
			        "Format and prepare this drive for game storage?\n(ALL EXISTING DATA WILL BE ERASED)",
			    "exact format message");
			check(got.labels == std::vector<std::string>{ "NO, IGNORE", "YES, FORMAT & MERGE" },
			    "exact format direct labels");
			h.choose(0);
			got = h.submit("REQUEST_FORMAT:USB:");
			check(got.message.find("MODEL: N/A\nSIZE: N/A\n\n") != std::string::npos, "exact format fallbacks");
			Action confirm = h.choose(1);
			check(confirm.message == "ARE YOU SURE?" && confirm.labels == std::vector<std::string>{ "NO", "YES" },
			    "exact format confirm");
			Action start = h.choose(1);
			check(start.notification == "Starting format process...", "exact format notification");
			Action failed = h.formatDone(false);
			check(failed.message == "FORMAT FAILED\nPlease check the logs.", "exact format failure");
			h.choose(0);
			got = h.submit("REQUEST_FORMAT:USB:Model:16G:uid");
			Action ignore = h.choose(1);
			check(ignore.notification == "Adding drive to ignore list...", "exact ignore notification");
			h.ignoreDone();
		}
	}

	void testTranslationModes()
	{
		for (int mode = 1; mode <= 2; ++mode)
		{
			translationMode = mode;
			Harness h;
			h.setReloadCallback(true);
			h.submit("REQUEST_MERGE:USB:Model:16G:/media/usb:uid");
			h.choose(2);
			h.mergeDone(false);
			h.choose(0);
			h.submit("REQUEST_FORMAT:USB::16G:uid");
			h.choose(2);
			h.choose(1);
			h.formatDone(false);
			h.choose(0);
		}
		translationMode = 0;
	}

	void testEdgeLines()
	{
		const std::vector<std::string> lines = edgeLines();
		for (const std::string& line : lines)
		{
			for (int mode = 0; mode <= 2; ++mode)
			{
				translationMode = mode;
				Harness h;
				h.setReloadCallback(true);
				h.submit(line);
				if (h.old.pending() == Old::Pending::Prompt)
				{
					const size_t count = h.old.promptButtons();
					for (size_t button = 0; button < count; ++button)
					{
						Harness branch;
						branch.setReloadCallback(yes());
						branch.submit(line);
						branch.choose(button);
						if (branch.old.pending() == Old::Pending::Prompt)
							branch.choose(0);
						else if (branch.old.pending() == Old::Pending::Merge)
						{
							branch.mergeDone(yes());
							if (branch.old.pending() == Old::Pending::Prompt)
								branch.choose(0);
						}
						else if (branch.old.pending() == Old::Pending::Format)
						{
							branch.formatDone(yes());
							if (branch.old.pending() == Old::Pending::Prompt)
								branch.choose(0);
						}
						else if (branch.old.pending() == Old::Pending::Ignore)
							branch.ignoreDone();
					}
				}
			}
		}
		translationMode = 0;
	}

	void testQueueAndReload()
	{
		translationMode = 0;
		Harness h;
		h.setReloadCallback(true);
		h.submit("REQUEST_MERGE:A:M:S:/a");
		check(h.old.pending() == Old::Pending::Prompt && h.old.processing, "prompt started");
		h.submit("REQUEST_FORMAT:B:M:S:uid");
		h.submit("ignored line");
		h.submit("REQUEST_MERGE:C:M:S:/c");
		check(h.old.queueSize() == 3, "queued while prompt");
		h.choose(1);   // NO on A -> B
		check(h.old.queueSize() == 2, "B started");
		h.choose(1);   // format confirm on B (unique: index 2? format unique effects are 0,1,2)
		// The previous choose on B with index 1 starts ignoring forever; drive it.
		if (h.old.pending() == Old::Pending::Ignore)
			h.ignoreDone();
		// Submit another format and drive it through confirm to format success with reload.
		h.submit("REQUEST_FORMAT:D:M:S");
		if (h.old.pending() == Old::Pending::Prompt)
		{
			// The queued C was already the prompt; dismiss it first.
			h.choose(1);
		}
		if (h.old.pending() == Old::Pending::Prompt)
			h.choose(1);
		if (h.old.pending() == Old::Pending::Prompt)
			h.choose(1);
		if (h.old.pending() == Old::Pending::Format)
			h.formatDone(true);

		Harness noCallback;
		noCallback.setReloadCallback(false);
		noCallback.submit("REQUEST_MERGE:A:M:S:/a");
		noCallback.choose(0);
		noCallback.mergeDone(true);
		check(!noCallback.old.processing && noCallback.old.needReload, "reload kept without callback");
		noCallback.setReloadCallback(true);
		noCallback.submit("ignored");
		check(!noCallback.old.needReload, "reload done on next completion");
	}

	void runRandomScenario()
	{
		translationMode = static_cast<int>(below(3));
		Harness h;
		h.setReloadCallback(yes());

		const int steps = 20 + static_cast<int>(below(45));
		for (int step = 0; step < steps; ++step)
		{
			if (below(30) == 0)
				h.setReloadCallback(yes());

			const Old::Pending pending = h.old.pending();
			if (pending == Old::Pending::Idle)
			{
				if (below(10) == 0)
					h.submit(randomGarbageLine());
				else
					h.submit(randomRequestLine(true));
			}
			else if (pending == Old::Pending::Prompt)
			{
				if (below(100) < 18 && h.old.queueSize() < 6)
					h.submit(randomRequestLine(false));
				else
					h.choose(below(h.old.promptButtons()));
			}
			else
			{
				if (below(100) < 18 && h.old.queueSize() < 6)
					h.submit(randomRequestLine(false));
				else if (pending == Old::Pending::Merge)
					h.mergeDone(yes());
				else if (pending == Old::Pending::Format)
					h.formatDone(yes());
				else
					h.ignoreDone();
			}
		}
	}
}   // namespace

int main()
{
	testExactMessages();
	testTranslationModes();
	testEdgeLines();
	testQueueAndReload();

	for (int scenario = 0; scenario < 600; ++scenario)
		runRandomScenario();

	translationMode = 0;
	if (failures == 0)
		std::printf("OK: the same as the C++ code (%zu checks)\n", checks);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
