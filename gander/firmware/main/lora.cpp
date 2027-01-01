#include "app.h"
#include "RadioLib.h"
#include "hal/ESP-IDF/EspHal.h"
#include <cstring>
#include "esp_attr.h"
#include "esp_crc.h"
#include "esp_system.h"

namespace {
struct RadioState {
    uint8_t nonces[RADIOLIB_LORAWAN_PERSISTENCE_BUF_SIZE];
    uint8_t session[RADIOLIB_LORAWAN_SESSION_BUF_SIZE];
    uint32_t replay;
    bool joined;
};

struct Link : RadioState {
    uint64_t retry, life;
    unsigned misses;
};
Link saved{};
char key[13] = "r";
uint64_t nextTx, fullUntil;

// Thirteen five-minute buckets cover any rolling hour, including the
// partially elapsed first and last buckets. Charge before starting TX.
Ledger ledger{};
uint64_t offset;
struct Account {
    Ledger used;
    unsigned credit;
};
unsigned credit;
bool urgent, firstZone, staged;
unsigned source;
constexpr unsigned creditMax = 2000;
struct Resume {
    Link link;
    uint64_t eui;
    uint32_t limit;
};
struct Usage {
    Account account;
    uint64_t reported[NZONE+4], retry[NZONE+4];
};
RTC_NOINIT_ATTR Resume session;
RTC_NOINIT_ATTR Usage usage;
RTC_NOINIT_ATTR uint32_t sessionCrc, usageCrc;

template<class T> uint32_t checksum(const T &state)
{
    return esp_crc32_le(0, reinterpret_cast<const uint8_t *>(&state), sizeof state);
}

void rememberAir()
{
    usage.account = {ledger, credit};
    usageCrc = checksum(usage);
}

unsigned reportedZones(uint64_t now)
{
    unsigned mask = 0;
    for (unsigned i=0; i<NZONE+4; ++i)
        if (usage.reported[i] > now) mask |= 1u << i;
    return mask;
}

bool reserveAir(unsigned ms)
{
    uint64_t now = logical_ms() + offset;
    Ledger next = ledger;
    bool fits = duty(&next, now, ms);
    Ledger check = next;
    // Keep two maximum-size debits free for another source (join + data).
    if (!fits || (!firstZone && (!duty(&check,now,3000) || !duty(&check,now,3000)))) {
        nextTx = time_ms() + 300000 - now%300000;
        if (!fits) fullUntil = nextTx;
        return false;
    }
    check = next;
    Account disk{next, duty(&check, now, creditMax) ? creditMax : 0u};
    if (write_data("air1", &disk, sizeof disk)) credit = disk.credit;
    else {
        if (!urgent || ms > credit) return false;
        credit -= ms;
    }
    ledger = next;
    if (urgent) {
        usage.reported[source] = now + 3600000;
        usage.retry[source] = now + 15000;
    }
    rememberAir();
    return true;
}

uint64_t waitJoin(unsigned failures)
{
    static constexpr unsigned seconds[] = {30,120,600,1800,3600,7200,14400,28800,57600,86400};
    return seconds[failures < 10 ? failures : 9]*1000ULL;
}

int rate(unsigned misses) { return misses >= 3 ? 0 : 3-misses; }


bool persist()
{
    return write_data(key, &saved, sizeof saved);
}

class GanderHal final : public EspHal {
    uint64_t busySince = 0;

public:
    GanderHal() : EspHal(12, 13, 11, SPI2_HOST, 4000000) {}

    uint32_t digitalRead(uint32_t pin) override
    {
        uint32_t level = EspHal::digitalRead(pin);
        if (pin != 18) return level;
        if (!level) busySince = 0;
        else if (!busySince) busySince = time_ms();
        else if (time_ms() - busySince >= 250) {
            // RadioLib 8 SX126x.cpp 1120 waits indefinitely for PA ramp completion.
            digitalWrite(14, 1);
            digitalWrite(15, 0);
            digitalWrite(16, 0);
            part_error(4);
            silent_radio(false);
            for (;;) pause_ms(60000);
        }
        return level;
    }
};

class GanderRadio final : public SX1262 {
    uint32_t channel = 0;

public:
    using SX1262::SX1262;

    int16_t setFrequency(uint32_t hz) override
    {
        channel = hz;
        return SX1262::setFrequency(hz);
    }

    int16_t setOutputPower(int8_t dbm) override
    {
        return SX1262::setOutputPower(dbm > 10 ? 10 : dbm);
    }

    int16_t stageMode(RadioModeType_t mode, RadioModeConfig_t *config) override
    {
        if (mode == RADIOLIB_RADIO_MODE_TX) {
            if (channel != 868100000 && channel != 868300000 && channel != 868500000)
                return RADIOLIB_ERR_INVALID_FREQUENCY;
            auto us = getTimeOnAir(config->transmit.len);
            if (!us) return RADIOLIB_ERR_UPLINK_UNAVAILABLE;
            unsigned air = us / 1000 + 10;
            if (!can_transmit()) return RADIOLIB_ERR_UPLINK_UNAVAILABLE;
            int16_t result = SX1262::stageMode(mode, config);
            if (result) return result;
            if (!reserveAir(air)) return RADIOLIB_ERR_UPLINK_UNAVAILABLE;
            staged = true;
            return RADIOLIB_ERR_NONE;
        }
        return SX1262::stageMode(mode, config);
    }
};

class ClassA final : public LoRaWANNode {
    uint32_t limit = 0;
    void remember(uint32_t next)
    {
        uint32_t current = fCntUp;
        fCntUp = next;
        saveSessionBuffer();
        session = {saved, settings.dev_eui, limit};
        sessionCrc = checksum(session);
        fCntUp = current;
    }

    bool saveAhead()
    {
        uint32_t current = fCntUp;
        fCntUp = current > UINT32_MAX-8 ? UINT32_MAX : current+8;
        saveSessionBuffer();
        bool ok = persist();
        if (ok) limit = fCntUp;
        fCntUp = current;
        return ok;
    }

public:
    using LoRaWANNode::LoRaWANNode;

    bool start()
    {
        if (beginOTAA(settings.join_eui, settings.dev_eui, nullptr, settings.app_key)) return false;
        setCallbackStorePersistence([](uint8_t *p, size_t n) { memcpy(saved.nonces, p, n); });
        setCallbackStoreSession([](uint8_t *p, size_t n) { memcpy(saved.session, p, n); });
        bool empty;
        bool warm = esp_reset_reason() != ESP_RST_POWERON;
        bool retained = warm && usageCrc == checksum(usage);
        if (!retained) {
            usage = {};
            if (!read_data("air1", &usage.account, sizeof(Account), &empty) && !empty) return false;
        }
        ledger = usage.account.used;
        credit = usage.account.credit;
        uint64_t now = logical_ms();
        offset = ledger.time > now ? ledger.time-now : 0;
        // After clock/RTC loss the flash-outage allowance may all have aired.
        if (!retained && credit) {
            if (!duty(&ledger, now+offset, credit)) return false;
            credit = 0;
        }
        rememberAir();
        // Lossless 11-character base64 key. Switching back to an old EUI
        // must also restore its counters, even after a failed new join.
        const char *alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
        for (unsigned i=0; i<11; ++i) key[1+i] = alphabet[(settings.dev_eui >> (6*i)) & 63];
        saved = {};
        bool resume = warm && sessionCrc == checksum(session) && session.eui == settings.dev_eui;
        if (resume) {
            saved = session.link;
            limit = session.limit;
        } else if (!read_data(key, &saved, sizeof saved, &empty)) {
            if (!empty) return false;
            uint64_t legacy = 0;
            if (!read_data("legacy_eui", &legacy, sizeof legacy, &empty)) {
                if (!empty || !write_data("legacy_eui", &settings.dev_eui, sizeof settings.dev_eui)) return false;
                legacy = settings.dev_eui;
            }
            if (legacy != settings.dev_eui) return true;
            if (!read_data("lorawan1", &saved, sizeof(RadioState), &empty)) return empty;
        }
        setCallbackRestorePersistence([](uint8_t *p, size_t n) { memcpy(p, saved.nonces, n); });
        if (saved.joined)
            setCallbackRestoreSession([](uint8_t *p, size_t n) { memcpy(p, saved.session, n); });
        int state = loadBuffers();
        if (state == RADIOLIB_ERR_NONCES_DISCARDED) {
            // RadioLib 8.0.0 LoRaWAN.cpp 348–368. Key changes invalidate the session.
            devNonce = ntoh<uint16_t>(&saved.nonces[RADIOLIB_LORAWAN_PERSISTENCE_DEV_NONCE]);
            saved.joined = false;
            saved.retry = saved.life = saved.misses = 0;
            return true;
        }
        if (state != RADIOLIB_ERR_NONE) return false;
        if (!saved.joined) return true;
        if (activateOTAA() != RADIOLIB_LORAWAN_SESSION_RESTORED) return false;
        // Reserve a small block before the next alarm.
        if (!resume && saveAhead()) remember(fCntUp);
        if (!retained) {
            Ledger check = ledger;
            if (duty(&check, now+offset, creditMax)) {
                Account next{ledger, creditMax};
                if (write_data("air1", &next, sizeof next)) credit = creditMax;
                rememberAir();
            }
        }
        return true;
    }

    bool join()
    {
        if (devNonce == UINT16_MAX) return false;
        if (setDatarate(rate(saved.misses))) return false;
        saved.retry = logical_ms()+offset+waitJoin(saved.misses);
        if (saved.misses < 10) ++saved.misses;
        ++devNonce;
        savePersistenceBuffer();
        saved.joined = false;
        if (!persist()) return false;
        session = {saved, settings.dev_eui, 0};
        sessionCrc = checksum(session);
        uint16_t reserved = devNonce--;
        activateOTAA();
        devNonce = reserved;
        savePersistenceBuffer();
        saved.joined = isActivated();
        if (saved.joined) {
            saved.retry = 0;
            saved.misses = 0;
            if (!saveAhead()) return false;
            remember(fCntUp);
            return true;
        }
        return persist();
    }

    bool send(const Event &event)
    {
        if (fCntUp == UINT32_MAX) return false;
        setADR(false);
        nbTrans = 1;
        // Many servers add channels from 867.1 to 867.9 MHz. Gander keeps to the first three, which
        // every gateway hears and the airtime ledger counts. setDatarate() then takes them over.
        channelMasks[0] = 7;
        channelMasks[1] = 0;
        if (setDatarate(rate(saved.misses)) || setTxPower(10)) return false;
        urgent = event.reason == TRIGGER || event.reason == SABOTAGE;
        source = event.zone <= NZONE+3 ? event.zone : 0;
        firstZone = urgent && !(reportedZones(logical_ms()+offset) & (1u << source));
        if (fCntUp >= limit && !saveAhead()) return false;
        uint32_t reserved = fCntUp+1;
        // A reset during the RX windows must never reuse the on-air counter.
        remember(reserved);
        uint8_t up[FRAME_SIZE], down[256];
        encode(&event, up);
        size_t len = sizeof down;
        LoRaWANEvent_t rx{};
        staged = false;
        int result = sendReceive(up, sizeof up, 10, down, &len, true, nullptr, &rx);
        if (!staged) {
            fCntUp = reserved-1;
            remember(fCntUp);
            return false;
        }
        fCntUp = reserved;
        Action cmd = DENIED;
        if (result > 0 && rx.fPort == 11 && len >= 5) {
            bool disarm = down[0] == 0x13;
            if ((!disarm && len == 5) || (disarm && len >= 11 && len <= 13 &&
                !memchr(down+5, 0, len-5))) cmd = downlink(down, 5, &saved.replay);
        }
        if (result > 0 && rx.confirming) saved.misses = 0;
        else if (saved.misses < 10) ++saved.misses;
        if (!saveAhead()) {
            service_error();
            cmd = DENIED;
        }
        remember(fCntUp);
        urgent = firstZone = false;
        if (cmd == DISARM) {
            char body[16] = "DISARM ";
            memcpy(body+7, down+5, len-5);
            authenticate(body, UINT32_MAX);
            memset(body, 0, sizeof body);
        } else if (cmd != DENIED) request(cmd);
        if (event.seq && result > 0 && rx.confirming) delivery(event.seq);
        return true;
    }
};

bool run()
{
    // E22-M v1.5 pp6,10,13. DIO2 drives TXEN on the board.
    static GanderHal hal;
    static Module module(&hal, 14, 17, 16, 18);
    static GanderRadio radio(&module);
    static ClassA node(&radio, &EU868);
    ConfigLoRa_t config;
    config.frequency = 868100000;
    radio.tcxoVoltage = Voltage2V2;
    if (radio.begin(config) || radio.setDio2AsRfSwitch()) return false;
    radio.setRfSwitchPins(15, RADIOLIB_NC);
    if (!node.start()) return false;
    uint32_t last = 0;
    uint64_t retry = 0, sent = time_ms();
    unsigned refused = 0;
    for (;;) {
        pause_ms(200);
        if (!can_transmit()) continue;
        uint64_t now = logical_ms()+offset;
        Event e{};
        unsigned reported = reportedZones(now);
        bool needed = fallback() && radio_pending(&e, reported);
        urgent = needed && (e.reason == TRIGGER || e.reason == SABOTAGE);
        source = e.zone <= NZONE+3 ? e.zone : 0;
        firstZone = urgent && !(reported & (1u << source));
        if (time_ms() < fullUntil || (!firstZone && time_ms() < nextTx)) continue;
        if (urgent && now < usage.retry[source]) continue;
        // A command can only reach us right after we have sent something. Without the broker that
        // is the only way in, so ask: every two minutes while the siren sounds, else twice an hour.
        bool daily = now >= saved.life || (fallback() && node.isActivated() &&
                     time_ms() - sent >= (snapshot().sounding ? 120000u : 1800000u));
        if (!needed && !daily) continue;
        if (!node.isActivated()) {
            if (!urgent && now < saved.retry) continue;
            saved.life = now + 86400000;
            if (!node.join()) {
                service_error();
                pause_ms(15000);
            } else if (node.isActivated() && urgent) {
                usage.retry[source] = 0;
                usage.reported[source] = 0; // still owes the first data frame
                rememberAir();
            }
        } else {
            if (!needed) {
                View v = snapshot();
                e.reason = ALIVE;
                e.mode = v.mode;
                e.battery = v.bat;
                e.flags = v.mains;
            } else if (!urgent && last == e.seq && now < retry && !daily) continue;
            uint64_t began = time_ms(), due = saved.life;
            saved.life = now + 86400000;
            if (!node.send(e)) {
                saved.life = due; // it could not go out, so it is still due
                if (time_ms() < nextTx) continue;
                // Airtime is not the reason. Five times in a row is no chance either.
                if (++refused < 5) service_error();
                else if (refused == 5) part_error(4);
                pause_ms(1000);
                continue;
            }
            refused = 0;
            sent = began;
            last = e.seq;
            retry = now + waitJoin(saved.misses);
        }
    }
}
}

extern "C" void radio_task(void *)
{
    while (!can_transmit()) pause_ms(500);
    if (!run()) part_error(4);
    for (;;) pause_ms(60000);
}
