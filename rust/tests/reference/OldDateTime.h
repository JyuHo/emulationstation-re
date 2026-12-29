#pragma once

// What DateTimeComponent and DateTimeEditComponent did before their logic was written in Rust, for the parity test.
// The fonts are simulated: host.metrics and host.measure give the sizes that buildTextCache and sizeText gave.
// The time and the localized texts come from host too, so that the test stays deterministic.

#include "es_rust_text.h"
#include "utils/RustText.h"

#include <array>
#include <cstdint>
#include <ctime>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace OldDateTime
{
	struct Size
	{
		float width = 0.0f;
		float height = 0.0f;
	};

	struct Host
	{
		std::function<int64_t()> now;
		std::function<std::string()> systemDateFormat;
		std::function<std::string(int64_t)> elapsed;
		std::function<std::string()> unknown;
		std::function<Size(const std::string&)> metrics;
		std::function<Size(const std::string&)> measure;
	};

	inline std::string formatTime(const time_t& time, const std::string& format)
	{
		const tm t = *localtime(&time);
		std::string out;
		es_date_format({ t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec }, Utils::RustText::view(format), &out, Utils::RustText::append);
		return out;
	}

	inline time_t parseTime(const std::string& text, const std::string& format)
	{
		const EsDate date = es_date_parse(Utils::RustText::view(text), Utils::RustText::view(format));
		tm fields{};
		fields.tm_year = date.year;
		fields.tm_mon = date.month;
		fields.tm_mday = date.day;
		fields.tm_hour = date.hour;
		fields.tm_min = date.minute;
		fields.tm_sec = date.second;
		fields.tm_isdst = -1;
		return mktime(&fields);
	}

	inline std::string upperText(std::string text)
	{
		text.resize(es_text_upper(reinterpret_cast<uint8_t*>(text.data()), text.size()));
		return text;
	}

	class DateTime
	{
	public:
		static DateTime now() { return DateTime(static_cast<time_t>(std::time(nullptr))); }

		DateTime()
		{
			mTime = 0;
			mTimeStruct = tm{};
			mTimeStruct.tm_mday = 1;
			mTimeStruct.tm_isdst = -1;
			mIsoString = "00000000T000000";
		}

		DateTime(const time_t& time) { setTime(time); }
		DateTime(const tm& timeStruct) { setTimeStruct(timeStruct); }
		DateTime(const std::string& isoString) { setIsoString(isoString); }
		~DateTime() = default;

		operator time_t() const { return mTime; }
		operator tm() const { return mTimeStruct; }
		operator std::string() const { return mIsoString; }

		void setTime(const time_t& time)
		{
			try
			{
				mTime = (time < 0) ? 0 : time;
				mTimeStruct = *localtime(&mTime);
				mIsoString = formatTime(mTime, "%Y%m%dT%H%M%S");
			}
			catch (...)
			{
				mTime = 0;
				mTimeStruct = tm{};
				mTimeStruct.tm_mday = 1;
				mTimeStruct.tm_isdst = -1;
				mIsoString = "00000000T000000";
			}
		}

		const time_t& getTime() const { return mTime; }
		void setTimeStruct(const tm& timeStruct) { setTime(mktime((tm*)&timeStruct)); }
		const tm& getTimeStruct() const { return mTimeStruct; }
		void setIsoString(const std::string& isoString) { setTime(parseTime(isoString, "%Y%m%dT%H%M%S")); }
		const std::string& getIsoString() const { return mIsoString; }

	private:
		time_t mTime;
		tm mTimeStruct;
		std::string mIsoString;
	};

	struct DateTimeComponent
	{
		Host host;
		DateTime mTime;
		std::string mFormat;
		bool mDisplayRelative = false;
		std::string mText;

		explicit DateTimeComponent(const Host& h) : host(h) { setFormat(host.systemDateFormat()); }

		void setValue(const std::string& val)
		{
			mTime = val;
			onTextChanged();
		}

		std::string getValue() const { return mTime; }

		void setFormat(const std::string& format)
		{
			mFormat = format;
			onTextChanged();
		}

		void setDisplayRelative(bool displayRelative)
		{
			mDisplayRelative = displayRelative;
			onTextChanged();
		}

		void onTextChanged() { mText = getDisplayString(); }

		std::string getDisplayString() const
		{
			if (mDisplayRelative)
				return host.elapsed(mTime.getTime());
			if (mTime.getTime() == 0)
				return host.unknown();
			return formatTime(mTime.getTime(), mFormat);
		}
	};

	enum class Action
	{
		Ok,
		Back,
		Up,
		Down,
		Left,
		Right
	};

	struct InputResult
	{
		bool handled = false;
		bool updateText = false;
	};

	struct DateTimeEditComponent
	{
		Host host;
		DateTime mTime;
		DateTime mTimeBeforeEdit;
		bool mEditing = false;
		int mEditIndex = 0;
		int mDisplayMode = 0;
		int mRelativeUpdateAccumulator = 0;
		std::string mDisplay;
		float mSize[2] = { 0.0f, 0.0f };
		std::vector<std::array<float, 4>> mCursorBoxes;
		std::string mDateFormat;
		bool mUppercase = false;
		bool mAutoSize = true;
		int mDayIndex = 0;
		int mMonthIndex = 1;
		int mYearIndex = 2;

		explicit DateTimeEditComponent(const Host& h, int dispMode = 0) : host(h)
		{
			setDisplayMode(dispMode);
			updateTextCache();
			mAutoSize = true;
		}

		void setDisplayMode(int mode)
		{
			mDisplayMode = mode;
			switch (mode)
			{
			case 0:
				mDateFormat = host.systemDateFormat();
				break;
			case 1:
				mDateFormat = host.systemDateFormat() + " %H:%M:%S";
				break;
			case 2:
				mDateFormat = "";
				break;
			}

			mDayIndex = 0;
			mMonthIndex = 1;
			mYearIndex = 2;

			if (!mDateFormat.empty())
			{
				int index = 0;
				const char* pc = mDateFormat.c_str();
				while (*pc)
				{
					if (*pc == '%')
					{
						pc++;
						if (!*pc)
							break;
						switch (*pc)
						{
						case 'y':
						case 'Y':
							mYearIndex = index;
							index++;
							break;
						case 'm':
							mMonthIndex = index;
							index++;
							break;
						case 'd':
							mDayIndex = index;
							index++;
							break;
						}
					}
					pc++;
				}
			}

			updateTextCache();
		}

		void update(int delta)
		{
			if (mDisplayMode == 2)
			{
				mRelativeUpdateAccumulator += delta;
				if (mRelativeUpdateAccumulator > 1000)
				{
					mRelativeUpdateAccumulator = 0;
					updateTextCache();
				}
			}
		}

		void setValue(const std::string& val)
		{
			mTime = val;
			updateTextCache();
		}

		std::string getValue() const { return mTime; }

		std::string getDisplayString() const
		{
			if (mDisplayMode == 2)
				return host.elapsed(mTime.getTime());
			if (mTime.getTime() == 0)
				return "";
			return formatTime(mTime.getTime(), mDateFormat);
		}

		void updateTextCache()
		{
			const std::string dispString = mUppercase ? upperText(getDisplayString()) : getDisplayString();
			mDisplay = dispString;

			const Size metrics = host.metrics(dispString);
			if (mAutoSize)
			{
				mSize[0] = metrics.width;
				mSize[1] = metrics.height;
			}

			mCursorBoxes.clear();
			if (dispString.empty() || mDisplayMode == 2)
				return;

			int lastSep = 0;
			int i = 0;
			while (true)
			{
				const char c = static_cast<size_t>(i) < dispString.size() ? dispString[static_cast<size_t>(i)] : '\0';
				if (c == '/' || c == '-' || c == '.' || c == 0)
				{
					auto before = lastSep == 0 ? std::string() : dispString.substr(0, lastSep);
					auto offset = host.measure(before);

					auto sub = dispString.substr(lastSep, i - lastSep);
					auto size = host.measure(sub);

					mCursorBoxes.push_back({ offset.width, offset.height - size.height, size.width, size.height });
					lastSep = i + 1;
				}

				if (c == 0)
					break;

				i++;
			}
		}

		void setUppercase(bool uppercase)
		{
			mUppercase = uppercase;
			updateTextCache();
		}

		void setAutoSize(bool autoSize) { mAutoSize = autoSize; }

		void onSizeChanged()
		{
			mAutoSize = false;
			updateTextCache();
		}

		InputResult input(Action action)
		{
			InputResult result;
			if (action == Action::Ok)
			{
				if (mDisplayMode != 2)
					mEditing = !mEditing;

				if (mEditing)
				{
					mTimeBeforeEdit = mTime;
					if (mTime.getTime() == 0)
					{
						mTime = DateTime(static_cast<time_t>(host.now()));
						updateTextCache();
						result.updateText = true;
					}
				}

				result.handled = true;
				return result;
			}

			if (mEditing)
			{
				if (action == Action::Back)
				{
					mEditing = false;
					mTime = mTimeBeforeEdit;
					updateTextCache();
					result.handled = true;
					result.updateText = true;
					return result;
				}

				int incDir = 0;
				if (action == Action::Up)
					incDir = 1;
				else if (action == Action::Down)
					incDir = -1;

				if (incDir != 0)
				{
					tm new_tm = mTime;
					if (mEditIndex == mMonthIndex)
					{
						new_tm.tm_mon += incDir;
						if (new_tm.tm_mon > 11)
							new_tm.tm_mon = 0;
						else if (new_tm.tm_mon < 0)
							new_tm.tm_mon = 11;
					}
					else if (mEditIndex == mDayIndex)
					{
						const int days_in_month = es_days_in_month(new_tm.tm_year + 1900, new_tm.tm_mon + 1);
						new_tm.tm_mday += incDir;
						if (new_tm.tm_mday > days_in_month)
							new_tm.tm_mday = 1;
						else if (new_tm.tm_mday < 1)
							new_tm.tm_mday = days_in_month;
					}
					else if (mEditIndex == mYearIndex)
					{
						new_tm.tm_year += incDir;
						if (new_tm.tm_year < 0)
							new_tm.tm_year = 0;
					}

					const int days_in_month = es_days_in_month(new_tm.tm_year + 1900, new_tm.tm_mon + 1);
					if (new_tm.tm_mday > days_in_month)
						new_tm.tm_mday = days_in_month;

					mTime = new_tm;
					updateTextCache();
					result.handled = true;
					result.updateText = true;
					return result;
				}

				if (action == Action::Right)
				{
					mEditIndex++;
					if (mEditIndex >= (int)mCursorBoxes.size())
						mEditIndex--;
					result.handled = true;
					return result;
				}

				if (action == Action::Left)
				{
					mEditIndex--;
					if (mEditIndex < 0)
						mEditIndex++;
					result.handled = true;
					return result;
				}
			}

			return result;
		}

		bool selectedBox(float out[4]) const
		{
			if (!mEditing)
				return false;
			if (mEditIndex < 0 || static_cast<size_t>(mEditIndex) >= mCursorBoxes.size())
				return false;
			for (int i = 0; i < 4; ++i)
				out[i] = mCursorBoxes[mEditIndex][static_cast<size_t>(i)];
			return true;
		}
	};
}   // namespace OldDateTime
