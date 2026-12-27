#pragma once
#ifndef ES_APP_GUIS_INSTALLER_CHOICES_H
#define ES_APP_GUIS_INSTALLER_CHOICES_H

#include "ContentInstaller.h"
#include "es_rust_installer.h"

#include <functional>
#include <string>

// The small window that installs, updates or removes one thing. "isUsed" for what cannot be removed
void showInstallerChoices(Window* window, const std::string& title, const std::string& subtitle, EsInstallState state, bool isUsed, const std::function<void(EsInstallChoice)>& onChoice);

// Puts something in the queue of the downloads, and says so
void enqueueInstall(Window* window, ContentInstaller::ContentType type, const std::string& id, const std::string& name);

#endif   // ES_APP_GUIS_INSTALLER_CHOICES_H
