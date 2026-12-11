/* Party mode: discover other trainers and exchange events, with no manual pairing.
 *
 * Design: docs/party-mode.md. Two WiFi modes, both real:
 *   infra - every device joins the house network. There is no host: every device beacons,
 *           every device hears, and each keeps its own roster. Unicast to known peers makes
 *           the roster survive access points that drop broadcast between clients.
 *   adhoc - the ESP32 has no true ad-hoc (IBSS) mode, so one device opens a SoftAP named
 *           DTT-Party-<hex> and the others join it. That device is the host.
 *
 * The UDP beacon is the discovery mechanism, not a fallback: it works on both modes and needs
 * no multicast. mDNS advertises the device so a phone can find it by name; the browse call is
 * used as a health check only, never as the roster's source.
 *
 * Nothing here runs unless a party is enabled, so a lone trainer on the bench behaves exactly
 * as before. A party also has no clock in common: timestamps are uptime, per sender. */

#ifndef TrainerParty_h
#define TrainerParty_h

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "PartyReplayGuard.h"

namespace party
{

enum class Mode : uint8_t
{
    Off = 0,
    Infra = 1,
    Adhoc = 2
};

constexpr uint16_t kBeaconPort = 4210;
constexpr uint32_t kBeaconEveryMs = 2000;
constexpr uint32_t kPeerExpireMs = 8000;
constexpr size_t kMaxPeers = 8;

/* Two kinds only: a push asks the player to do something, a reward says it was done.
 * Both are plain events on one envelope, so a panel, a phone and a later output box
 * consume the same message. */
constexpr uint8_t kKindPush = 1;
constexpr uint8_t kKindReward = 2;
constexpr size_t kMaxEvents = 16;
constexpr size_t kEventPayload = 96;

struct Config
{
    bool enabled = false;
    Mode mode = Mode::Off;
    char name[24] = "party"; /* the party's name, shared by all its members */
    char device[24] = "";    /* this device's name; empty means use the id */
    char secret[64] = "";    /* shared by party members, never returned by the API */
};

struct Peer
{
    bool used = false;
    char id[16] = "";
    char name[24] = "";
    char ip[16] = "";
    char fw[16] = "";
    bool host = false;
    uint32_t lastSeenMs = 0;
    ReplayGuard replay;
};

struct Event
{
    uint32_t seq = 0; /* 0 means the slot is empty; seq starts at 1 */
    uint32_t ms = 0;
    uint8_t kind = 0;
    char name[24] = "";
    char payload[kEventPayload] = "{}";
    bool sent = false; /* still in the outbox */
};

class TrainerParty
{
public:
    /* Reads the stored config and starts the network task when a party is on. */
    void begin(const char *firmware);

    Config config();
    /* Stores the config. The device must restart for it to take effect: switching WiFi mode
     * under a running HTTP server and an open socket is the kind of live change that fails
     * for reasons nobody reads in a log. Returns false when the values were rejected. */
    bool apply(const Config &next);

    /* not const: they take the roster lock */
    String statusJson();
    String peersJson();

    /* The game modes report through these two. They do nothing when no party is on, so a
     * lone trainer behaves exactly as before. Safe to call from the game loop: the packet
     * goes out from the party task, not from here. */
    void emitPush(const char *name, const char *payloadJson = nullptr);
    void emitReward(const char *name, const char *payloadJson = nullptr);
    void setGameMode(const char *mode);

    /* A peer or a consumer hands in an event. Same pipeline as a local trigger. */
    bool inject(const char *json);
    /* Events newer than sinceSeq, with the highest seq present so a poller can page. */
    String eventsJson(uint32_t sinceSeq);

    const char *role() const { return _role; }
    const char *ssid() const { return _ssid; }
    const char *deviceId() const { return _id; }
    bool enabled() const { return _cfg.enabled; }

private:
    static void taskThunk(void *arg);
    void run();
    static void restartThunk(void *arg);

    void loadConfig();
    void startAdhoc();
    void startInfra();
    void startServices();
    void sendBeacon();
    void pollBeacon();
    bool acceptPacket(JsonDocument &doc, const String &fromIp);
    void pollBrowse();
    void prunePeers();
    void addPeer(JsonDocument &doc, const String &fromIp);
    void takeEvent(JsonDocument &doc, const String &fromIp);
    void append(uint8_t kind, const char *name, const char *payload, bool outgoing);
    void emit(uint8_t kind, const char *name, const char *payload);
    void pumpEvents();
    void sendPacket(const char *buf, size_t size);
    void sendSigned(JsonDocument &doc, IPAddress target);
    void setRole(const char *value);

    Config _cfg;
    char _id[16] = "";
    char _fw[16] = "";
    char _role[10] = "off";
    char _ssid[24] = "";
    Peer _peers[kMaxPeers];
    SemaphoreHandle_t _lock = nullptr;
    WiFiUDP _udp;
    Event _events[kMaxEvents];
    uint32_t _seq = 0;
    uint32_t _packetSeq = 0;
    char _session[33] = "";
    char _mode[12] = "idle";
    uint32_t _lastBeaconMs = 0;
    uint32_t _lastBrowseMs = 0;
    bool _servicesUp = false;
    bool _yieldToHost = false; /* set when a lower id owns the AP; the task restarts */
};

} // namespace party

#endif // end TrainerParty_h
