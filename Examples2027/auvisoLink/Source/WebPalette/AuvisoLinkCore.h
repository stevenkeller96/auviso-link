// auviso Link – SDK-unabhängiger Kern (Header-only, reines C++17).
// Entscheidet, WANN die Python-Engine (link_tick) laufen muss, und schreibt den Heartbeat.
// Läuft komplett im Hauptthread (aufgerufen aus dem Takt der Link-Palette) – kein eigener Thread.
#pragma once
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

namespace auviso {

class LinkCore {
public:
    using clock = std::chrono::steady_clock;

    static std::string linkDir()
    {
#ifdef _WIN32
        const char* home = std::getenv("USERPROFILE");
#else
        const char* home = std::getenv("HOME");
#endif
        return std::string(home ? home : ".") + "/auviso-link";
    }

    void start()
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(linkDir()) / "inbox", ec);
        std::filesystem::create_directories(std::filesystem::path(linkDir()) / "outbox", ec);
        fRunning = true;
        fDirtySince = clock::now();
        fDirty = true;                                   // beim Start einmal den Stand senden
    }
    void stop() { fRunning = false; writeHeartbeat("stopped"); }
    bool running() const { return fRunning; }
    void setPaused(bool p) { fPaused = p; }
    bool paused() const { return fPaused; }

    // Vectorworks meldet: Zeichnung/Auswahl/Dokument hat sich geändert
    void markDirty()
    {
        if (!fDirty) fDirtySince = clock::now();
        fDirty = true;
    }

    bool inboxHasWork() const
    {
        std::error_code ec;
        const auto inbox = std::filesystem::path(linkDir()) / "inbox";
        for (auto it = std::filesystem::directory_iterator(inbox, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
            if (it->path().extension() == ".json") return true;
        return false;
    }

    // Aus dem Takt (~300 ms) aufrufen. true = jetzt link_tick() ausführen.
    // Befehle der App sofort; Änderungen in Vectorworks entprellt (debounceMs), damit Ziehen nicht ruckelt.
    bool shouldTick(int debounceMs = 600)
    {
        if (!fRunning || fPaused) return false;
        const auto now = clock::now();
        heartbeatIfDue(now);
        if (inboxHasWork()) { fDirty = false; return true; }
        if (fDirty && std::chrono::duration_cast<std::chrono::milliseconds>(now - fDirtySince).count() >= debounceMs) {
            fDirty = false;
            return true;
        }
        return false;
    }

    void writeHeartbeat(const char* mode = "plugin")
    {
        std::time_t t = std::time(nullptr);
        std::tm tmv{};
#ifdef _WIN32
        localtime_s(&tmv, &t);
#else
        localtime_r(&t, &tmv);
#endif
        char ts[32];
        std::strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%S", &tmv);
        const std::string p = linkDir() + "/heartbeat.json";
        {
            std::ofstream f(p + ".tmp", std::ios::binary | std::ios::trunc);
            f << "{\"protocol\":\"auviso-link/1\",\"time\":\"" << ts << "\",\"mode\":\"" << mode
              << "\",\"doc\":\"" << fDoc << "\",\"source\":\"plugin\",\"ticks\":" << fTicks << "}";
        }
        std::error_code ec;
        std::filesystem::rename(p + ".tmp", p, ec);
    }

    void noteTick(const std::string& doc) { ++fTicks; fDoc = doc; }
    long ticks() const { return fTicks; }

private:
    void heartbeatIfDue(clock::time_point now)
    {
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - fLastBeat).count() >= 2000) {
            fLastBeat = now;
            writeHeartbeat(fPaused ? "paused" : "plugin");
        }
    }

    bool fRunning = false, fPaused = false, fDirty = false;
    clock::time_point fDirtySince{}, fLastBeat{};
    long fTicks = 0;
    std::string fDoc;
};

}  // namespace auviso
