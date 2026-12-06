#include <Geode/Geode.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr char kAttempts[] = "total-attempts";
    constexpr char kDeaths[] = "total-deaths";
    constexpr char kCompletions[] = "total-completions";
    constexpr char kPlaytime[] = "total-playtime-seconds";
    constexpr char kBestProgress[] = "best-progress";
    constexpr char kBestLevel[] = "best-progress-level";
    constexpr char kMostPlayedLevel[] = "most-played-level";
    constexpr char kMostPlayedCount[] = "most-played-count";
    constexpr char kLongestRun[] = "longest-run-seconds";

    float g_runSeconds = 0.f;
    float g_saveAccumulator = 0.f;
    bool g_deathCounted = false;
    bool g_completedThisRun = false;

    Mod* mod() {
        return Mod::get();
    }

    std::string currentLevelName(PlayLayer* layer) {
        if (!layer || !layer->m_level) return "Unknown level";
        auto const& name = layer->m_level->m_levelName;
        return name.empty() ? "Unnamed level" : std::string(name);
    }

    std::string levelAttemptsKey(PlayLayer* layer) {
        auto name = currentLevelName(layer);
        std::uint64_t hash = 14695981039346656037ull;
        for (unsigned char c : name) {
            hash ^= c;
            hash *= 1099511628211ull;
        }
        return "level-attempts-" + std::to_string(static_cast<int>(layer->m_level->m_levelID)) + "-" + std::to_string(hash);
    }

    void registerAttempt(PlayLayer* layer) {
        if (!layer || !layer->m_level) return;

        mod()->setSavedValue<int>(kAttempts, mod()->getSavedValue<int>(kAttempts, 0) + 1);

        auto key = levelAttemptsKey(layer);
        auto count = mod()->getSavedValue<int>(key, 0) + 1;
        mod()->setSavedValue<int>(key, count);

        auto topCount = mod()->getSavedValue<int>(kMostPlayedCount, 0);
        if (count > topCount) {
            mod()->setSavedValue<int>(kMostPlayedCount, count);
            mod()->setSavedValue<std::string>(kMostPlayedLevel, currentLevelName(layer));
        }
    }

    void finishRun() {
        auto longest = mod()->getSavedValue<int>(kLongestRun, 0);
        auto completedSeconds = static_cast<int>(g_runSeconds);
        if (completedSeconds > longest) {
            mod()->setSavedValue<int>(kLongestRun, completedSeconds);
        }
    }

    std::string formatDuration(int totalSeconds) {
        auto hours = totalSeconds / 3600;
        auto minutes = (totalSeconds % 3600) / 60;
        auto seconds = totalSeconds % 60;

        std::ostringstream out;
        if (hours > 0) out << hours << "h " << minutes << "m";
        else if (minutes > 0) out << minutes << "m " << seconds << "s";
        else out << seconds << "s";
        return out.str();
    }

    std::string buildRecap() {
        auto attempts = mod()->getSavedValue<int>(kAttempts, 0);
        auto deaths = mod()->getSavedValue<int>(kDeaths, 0);
        auto completions = mod()->getSavedValue<int>(kCompletions, 0);
        auto playtime = mod()->getSavedValue<int>(kPlaytime, 0);
        auto bestProgress = mod()->getSavedValue<int>(kBestProgress, 0);
        auto bestLevel = mod()->getSavedValue<std::string>(kBestLevel, "No level recorded");
        auto mostPlayed = mod()->getSavedValue<std::string>(kMostPlayedLevel, "No level recorded");
        auto mostPlayedCount = mod()->getSavedValue<int>(kMostPlayedCount, 0);
        auto longestRun = mod()->getSavedValue<int>(kLongestRun, 0);

        std::ostringstream out;
        out << "DASHWRAPPED  /  YOUR GD RECAP\n";
        out << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n\n";
        out << "TIME PLAYED\n" << formatDuration(playtime) << "\n\n";
        out << "ATTEMPTS\n" << attempts << "\n\n";
        out << "DEATHS\n" << deaths << "\n\n";
        out << "LEVEL COMPLETIONS\n" << completions << "\n\n";
        out << "MOST PLAYED LEVEL\n" << mostPlayed << "  (" << mostPlayedCount << " attempts)\n\n";
        out << "BEST RUN\n" << bestProgress << "%  —  " << bestLevel << "\n\n";
        out << "LONGEST RUN\n" << formatDuration(longestRun) << "\n\n";
        out << "Tracked locally by DashWrapped. No gameplay data is uploaded.";
        return out.str();
    }

    void showRecap() {
        FLAlertLayer::create("DashWrapped", buildRecap(), "Close")->show();
    }

    void copyRecap() {
        if (utils::clipboard::write(buildRecap())) {
            FLAlertLayer::create("DashWrapped", "Your recap was copied to the clipboard.", "Nice")->show();
        } else {
            FLAlertLayer::create("DashWrapped", "Could not access the clipboard on this platform.", "Close")->show();
        }
    }
}

class $modify(DashWrappedMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = this->getChildByID("bottom-menu");
        if (!menu) {
            log::warn("DashWrapped: could not find the bottom menu");
            return true;
        }

        auto wrappedButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("WRAPPED"),
            this,
            menu_selector(DashWrappedMenuLayer::onOpenWrapped)
        );
        wrappedButton->setID("open-wrapped"_spr);
        wrappedButton->setScale(0.75f);
        menu->addChild(wrappedButton);

        auto copyButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("COPY RECAP"),
            this,
            menu_selector(DashWrappedMenuLayer::onCopyRecap)
        );
        copyButton->setID("copy-recap"_spr);
        copyButton->setScale(0.65f);
        menu->addChild(copyButton);

        menu->updateLayout();
        return true;
    }

    void onOpenWrapped(CCObject*) {
        showRecap();
    }

    void onCopyRecap(CCObject*) {
        copyRecap();
    }
};

class $modify(DashWrappedPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        g_runSeconds = 0.f;
        g_saveAccumulator = 0.f;
        g_deathCounted = false;
        g_completedThisRun = false;

        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        registerAttempt(this);
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (dt <= 0.f) return;

        g_runSeconds += dt;
        g_saveAccumulator += dt;

        auto percent = this->getCurrentPercentInt();
        auto best = mod()->getSavedValue<int>(kBestProgress, 0);
        if (percent > best) {
            mod()->setSavedValue<int>(kBestProgress, percent);
            mod()->setSavedValue<std::string>(kBestLevel, currentLevelName(this));
        }

        while (g_saveAccumulator >= 1.f) {
            g_saveAccumulator -= 1.f;
            mod()->setSavedValue<int>(
                kPlaytime,
                mod()->getSavedValue<int>(kPlaytime, 0) + 1
            );
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (!g_deathCounted) {
            g_deathCounted = true;
            mod()->setSavedValue<int>(kDeaths, mod()->getSavedValue<int>(kDeaths, 0) + 1);
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void levelComplete() {
        if (!g_completedThisRun) {
            g_completedThisRun = true;
            mod()->setSavedValue<int>(
                kCompletions,
                mod()->getSavedValue<int>(kCompletions, 0) + 1
            );
            finishRun();
        }
        PlayLayer::levelComplete();
    }

    void resetLevel() {
        finishRun();
        PlayLayer::resetLevel();

        registerAttempt(this);
        g_runSeconds = 0.f;
        g_saveAccumulator = 0.f;
        g_deathCounted = false;
        g_completedThisRun = false;
    }

    void onQuit() {
        finishRun();
        PlayLayer::onQuit();
    }
};
