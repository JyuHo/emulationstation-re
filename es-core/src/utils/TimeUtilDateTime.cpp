#include "utils/TimeUtil.h"
#include "utils/RustText.h"

#include <ctime>

namespace Utils
{
	namespace Time
	{

		DateTime DateTime::now()
		{
			return Utils::Time::DateTime(Utils::Time::now());
		}

		DateTime::DateTime()
		{
			mTime = 0;
			mTimeStruct = tm{};
			mTimeStruct.tm_mday = 1;
			mTimeStruct.tm_isdst = -1;
			mIsoString = "00000000T000000";

		}   // DateTime::DateTime

		DateTime::DateTime(const time_t& _time)
		{
			setTime(_time);

		}   // DateTime::DateTime

		DateTime::DateTime(const tm& _timeStruct)
		{
			setTimeStruct(_timeStruct);

		}   // DateTime::DateTime

		DateTime::DateTime(const std::string& _isoString)
		{
			setIsoString(_isoString);

		}   // DateTime::DateTime

		DateTime::~DateTime()
		{

		}   // DateTime::~DateTime

		void DateTime::setTime(const time_t& _time)
		{
			try
			{
				mTime = (_time < 0) ? 0 : _time;
				mTimeStruct = *localtime(&mTime);
				mIsoString = timeToString(mTime);
			}
			catch (...)
			{
				mTime = 0;
				mTimeStruct = tm{};
				mTimeStruct.tm_mday = 1;
				mTimeStruct.tm_isdst = -1;
				mIsoString = "00000000T000000";
			}
		}   // DateTime::setTime

		void DateTime::setTimeStruct(const tm& _timeStruct)
		{
			setTime(mktime((tm*)&_timeStruct));

		}   // DateTime::setTimeStruct

		void DateTime::setIsoString(const std::string& _isoString)
		{
			setTime(stringToTime(_isoString));

		}   // DateTime::setIsoString

		double DateTime::elapsedSecondsSince(const DateTime& _since)
		{
			return difftime(mTime, _since.mTime);
		}

		std::string DateTime::toLocalTimeString()
		{
			time_t clockNow = getTime();
			struct tm clockTstruct = *localtime(&clockNow);

			char clockBuf[256];
			strftime(clockBuf, sizeof(clockBuf), "%x %R", &clockTstruct);
			return clockBuf;
		}

		Duration::Duration(const time_t& _time)
		{
			mTotalSeconds = (unsigned int)_time;
			const EsDuration duration = es_duration(mTotalSeconds);
			mDays = duration.days;
			mHours = duration.hours;
			mMinutes = duration.minutes;
			mSeconds = duration.seconds;

		}   // Duration::Duration

		Duration::~Duration()
		{

		}   // Duration::~Duration

		time_t now()
		{
			time_t time;
			::time(&time);
			return time;

		}   // now

		time_t stringToTime(const std::string& _string, const std::string& _format)
		{
			const EsDate date = es_date_parse(RustText::view(_string), RustText::view(_format));
			tm timeStruct{};
			timeStruct.tm_year = date.year;
			timeStruct.tm_mon = date.month;
			timeStruct.tm_mday = date.day;
			timeStruct.tm_hour = date.hour;
			timeStruct.tm_min = date.minute;
			timeStruct.tm_sec = date.second;
			timeStruct.tm_isdst = -1;
			return mktime(&timeStruct);

		}   // stringToTime

	}   // namespace Time
}   // namespace Utils
