#pragma once
#ifndef ES_REFERENCE_OLD_SERVICES_H
#define ES_REFERENCE_OLD_SERVICES_H

#include "system/SystemServices.h"

#include <string>
#include <vector>

// The C++ code that es-utils/src/services.rs replaced. It runs the commands with SystemServices::run.
namespace OldServices
{
	namespace Wifi
	{
		std::vector<std::string> networks(bool rescan);
		std::string connectedSsid();
	}   // namespace Wifi

	namespace Bluetooth
	{
		using SystemServices::Bluetooth::Device;
		std::vector<Device> devices();
		std::string toXml(const Device& device, const std::string& status = "");
	}   // namespace Bluetooth

	namespace TimeZone
	{
		std::vector<std::string> list();
		std::string current();
	}   // namespace TimeZone

	namespace Audio
	{
		std::vector<std::string> outputs();
		std::string currentOutput();
		std::vector<std::string> profiles();
		std::string currentProfile();
	}   // namespace Audio

	namespace Keyboard
	{
		std::vector<std::string> layouts();
		std::vector<std::string> variants(const std::string& layout);
		std::string currentLayout();
		std::string currentVariant();
	}   // namespace Keyboard
}   // namespace OldServices

#endif   // ES_REFERENCE_OLD_SERVICES_H
