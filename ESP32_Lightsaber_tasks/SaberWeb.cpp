#include <Esp.h>
#include <OneButton.h>
#include "SaberWeb.h"
#include "globalVariables.h"
#include "pinConfig.h"
#include "DFPlayer.h"
#include <LittleFS.h>

#include <DNSServer.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include "ESPAsyncWebServer.h"

const char* ssid = "SaberWeb";
const char* password = "lightsaber123";

AsyncWebServer server(80);
SaberWeb* SaberWeb::instance = nullptr;
// Set up DNS server (this will redirect any requests to the AP's IP address)
DNSServer dnsServer;

extern config_states config_state;
extern uint8_t soundFont;
extern uint8_t dfplayer_volume;
extern uint16_t swingSensitivity;
extern lightsaberColor MainColor;
extern lightsaberColor ClashColor;
extern lightsaberColor BlastColor;
extern uint32_t lightsaberColorHex[];

extern bool configChanged;
extern bool soundFontChanged;
extern bool configChangedUp;
extern bool configChangedDown;

extern DFPlayer audio;

extern SemaphoreHandle_t config_mutex;

SaberWeb::SaberWeb() {
  saberWebTaskHandle = NULL;
  SaberWeb::instance = this;
}

// Start the task by creating a FreeRTOS task
void SaberWeb::startTask() {
  // Create the task, passing `this` (the instance of the class) as the parameter
  DEBUG_PRINTLN("Saber web task started.");
  xTaskCreatePinnedToCore(
    runTask,             /* Task function. */
    "WEBTask",           /* name of task. */
    8192,                /* Stack size of task */
    this,                /* parameter of the task */
    1,                   /* priority of the task */
    &saberWebTaskHandle, /* Task handle to keep track of created task */
    0);                  /* pin task to core 0 */
}

void SaberWeb::stopTask() {
  if (saberWebTaskHandle != NULL) {
    vTaskDelete(saberWebTaskHandle);
    saberWebTaskHandle = NULL;
    DEBUG_PRINTLN("Saber web task stopped.");
  }
}

// Static task function called by FreeRTOS
void SaberWeb::runTask(void* pvParameters) {
  // Cast the parameter to a pointer to the MyTaskClass instance
  SaberWeb* instance = static_cast<SaberWeb*>(pvParameters);

  // Call the instance's non-static method (the actual task)
  instance->WEBCode();
}

void SaberWeb::WEBCode() {
  DEBUG_PRINT("LEDTask running on core ");
  DEBUG_PRINTLN(xPortGetCoreID());
  TickType_t xLastWakeTime;
  const TickType_t xFrequency = pdMS_TO_TICKS((1000 / 60));

  initSaberWeb();

  xLastWakeTime = xTaskGetTickCount();
  for (;;) {
    runSaberWeb();
    vTaskDelayUntil(&xLastWakeTime, xFrequency);
  }
}

void SaberWeb::initSaberWeb() {

  if (!LittleFS.begin()) {
    DEBUG_PRINTLN("LittleFS mount failed!");
    return;
  }

  DEBUG_PRINTLN("LittleFS mounted!");

  if (WiFi.softAP(ssid, password)) {
    DEBUG_PRINTLN("Access Point Started");
    DEBUG_PRINT("IP Address: ");
    DEBUG_PRINTLN(WiFi.softAPIP());
  }

  // Serve the configuration page from LittleFS
  server.serveStatic("/", LittleFS, "/")
    .setDefaultFile("SaberWeb.html");

  // Handle form submission
  server.on("/submit", HTTP_GET, [](AsyncWebServerRequest* request) {
    instance->saveSaberWeb(request);
    request->send(200, "text/html",
                  "<h3>Settings saved!</h3><a href='/'>Back</a>");
  });

  // Captive portal fallback:
  // Serve the webpage for unknown URLs and connectivity checks
  server.onNotFound([](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/SaberWeb.html", "text/html");
  });

  // Redirect DNS requests to the ESP32
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.setTTL(300);
  dnsServer.start(53, "*", WiFi.softAPIP());

  server.begin();

  DEBUG_PRINTLN("SaberWeb server started!");
}

void SaberWeb::runSaberWeb() {
  dnsServer.processNextRequest();
}

void SaberWeb::stopSaberWeb() {
  // Stop the web server
  server.end();
  // Stop the captive portal DNS server
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  DEBUG_PRINTLN("SaberWeb server stopped!");
}

// Handle the submitted form
void SaberWeb::saveSaberWeb(AsyncWebServerRequest* request) {
  String str_soundFont = request->getParam("SoundFont")->value();
  String str_volume = request->getParam("Volume")->value();
  String str_swingSensitivity = request->getParam("SwingSensitivity")->value();
  String str_mainColor = request->getParam("mainColor")->value();
  String str_blastColor = request->getParam("blastColor")->value();
  String str_clashColor = request->getParam("clashColor")->value();
  String str_customColor1 = (request->getParam("UserColor1")->value()).substring(1);
  String str_customColor1Hex = (request->getParam("UserColor1Hex")->value());
  String str_customColor2 = (request->getParam("UserColor2")->value()).substring(1);
  String str_customColor2Hex = (request->getParam("UserColor2Hex")->value());
  String str_customColor3 = (request->getParam("UserColor3")->value()).substring(1);
  String str_customColor3Hex = (request->getParam("UserColor3Hex")->value());

  uint8_t web_soundFont = str_soundFont.toInt();
  uint8_t web_volume = str_volume.toInt();
  uint16_t web_swingSensitivity = str_swingSensitivity.toInt();
  uint8_t web_mainColor = str_mainColor.toInt();
  uint8_t web_blastColor = str_blastColor.toInt();
  uint8_t web_clashColor = str_clashColor.toInt();
  uint32_t web_customColor1 = (uint32_t)strtol(str_customColor1.c_str(), NULL, 16);
  uint32_t web_customColor1Hex = (uint32_t)strtol(str_customColor1Hex.c_str(), NULL, 16);
  uint32_t web_customColor2 = (uint32_t)strtol(str_customColor2.c_str(), NULL, 16);
  uint32_t web_customColor2Hex = (uint32_t)strtol(str_customColor2Hex.c_str(), NULL, 16);
  uint32_t web_customColor3 = (uint32_t)strtol(str_customColor3.c_str(), NULL, 16);
  uint32_t web_customColor3Hex = (uint32_t)strtol(str_customColor3Hex.c_str(), NULL, 16);

  if (str_customColor1Hex.length() > 0) {
    web_customColor1 = web_customColor1Hex;
  }
  if (str_customColor2Hex.length() > 0) {
    web_customColor2 = web_customColor2Hex;
  }
  if (str_customColor3Hex.length() > 0) {
    web_customColor3 = web_customColor3Hex;
  }

  DEBUG_PRINTLN("=== Config Received ===");
  DEBUG_PRINT("soundFont: ");
  DEBUG_PRINTLN(web_soundFont);
  DEBUG_PRINT("volume: ");
  DEBUG_PRINTLN(web_volume);
  DEBUG_PRINT("swingSensitivity: ");
  DEBUG_PRINTLN(web_swingSensitivity);
  DEBUG_PRINT("mainColor: ");
  DEBUG_PRINTLN(web_mainColor);
  DEBUG_PRINT("blastColor: ");
  DEBUG_PRINTLN(web_blastColor);
  DEBUG_PRINT("clashColor: ");
  DEBUG_PRINTLN(web_clashColor);
  DEBUG_PRINT("customColor1: ");
  DEBUG_PRINTLN(web_customColor1);
  DEBUG_PRINT("customColor1Hex: ");
  DEBUG_PRINTLN(web_customColor1Hex);
  DEBUG_PRINT("customColor2: ");
  DEBUG_PRINTLN(web_customColor2);
  DEBUG_PRINT("customColor2Hex: ");
  DEBUG_PRINTLN(web_customColor2Hex);
  DEBUG_PRINT("customColor3: ");
  DEBUG_PRINTLN(web_customColor3);
  DEBUG_PRINT("customColor3Hex: ");
  DEBUG_PRINTLN(web_customColor3Hex);

  soundFont = web_soundFont;                                  // between 1 and 18
  dfplayer_volume = web_volume;                               // between 0 and 30
  swingSensitivity = web_swingSensitivity;                    // between 0 and 16000
  MainColor = static_cast<lightsaberColor>(web_mainColor);    // Should be a enum number (0-20)
  ClashColor = static_cast<lightsaberColor>(web_clashColor);  // Should be a enum number (0-20)
  BlastColor = static_cast<lightsaberColor>(web_blastColor);  // Should be a enum number (0-20)
  lightsaberColorHex[18] = web_customColor1;                  // Should be a uint32 hex color
  lightsaberColorHex[19] = web_customColor2;                  // Should be a uint32 hex color
  lightsaberColorHex[20] = web_customColor3;                  // Should be a uint32 hex color

  DEBUG_PRINTLN("Saving new Config");
  preferences.begin("Lightsaber", false);                                // Lightsaber namespace, and false to be able to read/write
  preferences.putUChar("SoundFont", soundFont);                          // between 1 and 18
  preferences.putUChar("Volume", dfplayer_volume);                       // between 0 and 30
  preferences.putUShort("SwingSensitivity", swingSensitivity);           // between 0 and 16000
  preferences.putUChar("MainColor", static_cast<uint8_t>(MainColor));    // Should be a enum number (0-20)
  preferences.putUChar("ClashColor", static_cast<uint8_t>(ClashColor));  // Should be a enum number (0-20)
  preferences.putUChar("BlastColor", static_cast<uint8_t>(BlastColor));  // Should be a enum number (0-20)
  preferences.putUInt("UserColor1", web_customColor1);                   // Should be a uint32 hex color
  preferences.putUInt("UserColor2", web_customColor2);                   // Should be a uint32 hex color
  preferences.putUInt("UserColor3", web_customColor3);                   // Should be a uint32 hex color
  preferences.end();

  audio.setVolume();  // set the new volume on dfplayer
}
