#pragma once

/**
 *   ESP32 SvelteKit
 *
 *   A simple, secure and extensible framework for IoT projects for ESP32 platforms
 *   with responsive Sveltekit front-end built with TailwindCSS and DaisyUI.
 *   https://github.com/theelims/ESP32-sveltekit
 *
 *   Copyright (C) 2018 - 2023 rjwats
 *   Copyright (C) 2023 - 2025 theelims
 *
 *   All Rights Reserved. This software may be modified and distributed under
 *   the terms of the LGPL v3 license. See the LICENSE file for details.
 **/

#include <Arduino.h>

#include <WiFi.h>
#include <ArduinoJson.h>
#include <EventSocket.h>
#include <PsychicHttp.h>
#include <SecurityManager.h>
#include <FirmwareUpdateEvents.h>

#include <WiFiClientSecure.h>
#include <HTTPUpdate.h>
#include <functional>

#define GITHUB_FIRMWARE_PATH "/rest/downloadUpdate"
#define OTA_TASK_STACK_SIZE 9216

class DownloadFirmwareService
{
public:
    DownloadFirmwareService(PsychicHttpServer *server, SecurityManager *securityManager, EventSocket *socket);

    void begin();

    /* Optional guard checked before an update starts; false with a reason rejects it. */
    void setPrecondition(std::function<bool(String &)> precondition) { _precondition = precondition; }

private:
    SecurityManager *_securityManager;
    PsychicHttpServer *_server;
    EventSocket *_socket;
    std::function<bool(String &)> _precondition;
    esp_err_t downloadUpdate(PsychicRequest *request, JsonVariant &json);
};
