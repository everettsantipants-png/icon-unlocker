// ============================================================================
//  Motivational Milestones - main.cpp
//  Target: Geode v4.x, Geometry Dash 2.2074
//
//  HOOKS USED (all on PlayLayer):
//    resetLevel()   - a new attempt / respawn. Resets per-attempt flags.
//    postUpdate(dt) - runs every frame; detects milestones / checkpoints.
//    pauseGame(b)   - dismisses the notification when the game is paused.
//    levelComplete()- dismisses the notification when the level is beaten.
//    onQuit()       - dismisses the notification when leaving the level.
//
//  The editor is never affected: the editor's playtest uses LevelEditorLayer,
//  not PlayLayer, so these hooks simply never run there. As a second layer of
//  safety we also bail out when PlayLayer::m_isTestMode is set.
//
//  Anything tagged "VERSION RISK" may need adjusting if GD/Geode updates.
// ============================================================================

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Quotes.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

// VERSION RISK: this uses PlayLayer::m_levelLength (level width in units) to
// estimate length in seconds. If your bindings don't have that member and the
// compiler complains, change this to 0. The mod will then rely only on GD's
// length category (Medium and above counts as longer than 25 seconds).
#ifndef MM_USE_PLAYLAYER_LENGTH
#define MM_USE_PLAYLAYER_LENGTH 1
#endif

namespace {

    // ------------------------------------------------------------------------
    //  EASY-TO-CHANGE CONSTANTS
    // ------------------------------------------------------------------------

    // Milestone percentages (progress %) and the matching setting keys.
    constexpr std::size_t MILESTONE_COUNT = 3;
    constexpr std::array<float, MILESTONE_COUNT> MILESTONE_PERCENTS = { 10.f, 25.f, 50.f };
    constexpr std::array<char const*, MILESTONE_COUNT> MILESTONE_SETTING_KEYS = {
        "show-10", "show-25", "show-50"
    };

    // Eligibility.
    constexpr float MIN_LEVEL_SECONDS = 25.f;     // level must be LONGER than this
    constexpr int   PLATFORMER_LENGTH_CATEGORY = 5; // GJGameLevel::m_levelLength == 5 means Platformer
    // Platformers have no fixed length, so by default the length rule is skipped.
    // Set to true to run the (rough) width-based length estimate on platformers too.
    constexpr bool  PLATFORMER_APPLY_LENGTH_RULE = false;
    // Speed 1x moves the player ~311.58 units per second. Used for the estimate.
    constexpr float NORMAL_SPEED_UNITS_PER_SECOND = 311.58f;

    // Animation timeline (seconds).
    constexpr float ENTRANCE_SECONDS = 1.f;
    constexpr float HOLD_SECONDS     = 5.f;
    constexpr float FADE_OUT_SECONDS = 5.f;

    // Label look and placement.
    constexpr float LABEL_BASE_SCALE      = 0.45f; // starting scale before fit-to-screen
    constexpr float MAX_WIDTH_FRACTION    = 0.60f; // of screen width
    constexpr float MAX_HEIGHT_FRACTION   = 0.22f; // of screen height
    constexpr float GAP_BELOW_BAR         = 6.f;   // gap between bar and label
    constexpr float FALLBACK_TOP_OFFSET   = 28.f;  // label top edge from screen top if no bar
    constexpr int   LABEL_Z_ORDER         = 1000;

    // Sound.
    constexpr float PITCH_MIN = 0.75f;
    constexpr float PITCH_MAX = 1.25f;
    constexpr char const* CUSTOM_SOUND_FILE = "PopSFX.mp3";         // in resources/
    constexpr char const* FALLBACK_SOUND    = "achievement_01.ogg"; // built into GD

    // ------------------------------------------------------------------------
    //  HELPERS
    // ------------------------------------------------------------------------

    std::mt19937& rng() {
        static std::mt19937 engine{ std::random_device{}() };
        return engine;
    }

    // Index of the last quote used per pool: [0]=10%, [1]=25%, [2]=50%, [3]=platformer.
    // Used so the same quote never shows twice in a row.
    std::array<int, 4> g_lastQuote = { -1, -1, -1, -1 };

    std::string pickQuote(std::vector<std::string> const& pool, int& lastIndex) {
        if (pool.empty()) return {};
        if (pool.size() == 1) {
            lastIndex = 0;
            return pool.front();
        }
        std::uniform_int_distribution<int> dist(0, static_cast<int>(pool.size()) - 1);
        int idx = dist(rng());
        while (idx == lastIndex) idx = dist(rng());
        lastIndex = idx;
        return pool[static_cast<std::size_t>(idx)];
    }

    std::vector<std::string> const& milestonePool(std::size_t i) {
        switch (i) {
            case 0:  return quotes::MILESTONE_10;
            case 1:  return quotes::MILESTONE_25;
            default: return quotes::MILESTONE_50;
        }
    }

    // VERSION RISK: GD's rated-level fields (m_stars, m_demon) have switched
    // between plain ints/bools and obfuscated "seed value" wrappers across
    // versions. This helper reads either kind.
    template <class T>
    int toInt(T& value) {
        if constexpr (requires { value.value(); }) {
            return static_cast<int>(value.value());
        } else {
            return static_cast<int>(value);
        }
    }

    // Finds the sound to play: the bundled PopSFX.mp3 if it exists, else a
    // built-in GD sound so the mod is never silent by accident.
    // NOTE (Geode 6): Mod::getResourcesDir() returns an asp::fs::Path, NOT a
    // std::filesystem::path, so we use its own exists()/string() functions.
    // VERSION RISK: if a future Geode changes this type again, this is the
    // function to adjust.
    std::string resolveSoundPath() {
        auto dir = Mod::get()->getResourcesDir();
        // Two candidate locations, since packaging layout can differ slightly.
        asp::fs::Path candidate = dir / CUSTOM_SOUND_FILE;
        if (candidate.exists()) return candidate.string();

        asp::fs::Path nested = dir / "resources" / CUSTOM_SOUND_FILE;
        if (nested.exists()) return nested.string();

        log::warn("{} not found in resources, using built-in {}", CUSTOM_SOUND_FILE, FALLBACK_SOUND);
        return FALLBACK_SOUND;
    }

    // Splits `text` into lines so that, drawn at `worldScale`, no line is wider
    // than `maxWidth` (screen units). We measure with the real bigFont instead
    // of trusting CCLabelBMFont::setWidth, whose wrapping/size reporting can be
    // unreliable. The temporary labels are autoreleased, so nothing leaks.
    // A single word wider than maxWidth stays on its own line; the shrink step
    // in showNotification() then scales the whole block down to fit.
    std::string wrapText(std::string const& text, float worldScale, float maxWidth) {
        std::vector<std::string> words;
        std::string current;
        for (char c : text) {
            if (c == ' ') {
                if (!current.empty()) { words.push_back(current); current.clear(); }
            } else {
                current.push_back(c);
            }
        }
        if (!current.empty()) words.push_back(current);

        auto fits = [&](std::string const& line) {
            auto* tmp = CCLabelBMFont::create(line.c_str(), "bigFont.fnt");
            return tmp->getContentSize().width * worldScale <= maxWidth;
        };

        std::string result;
        std::string line;
        for (auto const& word : words) {
            std::string const candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && !fits(candidate)) {
                result += (result.empty() ? std::string() : std::string("\n")) + line;
                line = word;
            } else {
                line = candidate;
            }
        }
        if (!line.empty()) result += (result.empty() ? std::string() : std::string("\n")) + line;
        return result;
    }

} // namespace

class $modify(MilestonePlayLayer, PlayLayer) {

    // Per-PlayLayer state. Created with the layer, destroyed with it, so
    // nothing leaks between levels.
    struct Fields {
        std::array<bool, MILESTONE_COUNT> triggered{}; // milestone already shown this attempt?
        bool platformerShown   = false; // first-checkpoint message already shown this attempt?
        bool eligibilityKnown  = false;
        bool eligible          = false;
        bool isPlatformer      = false;
        bool levelFinished     = false;
        // Ref<> retains the label, so we can never hold a dangling pointer
        // even if something else removes the node.
        Ref<CCLabelBMFont> label;
    };

    // ------------------------------------------------------------------------
    //  HOOKS
    // ------------------------------------------------------------------------

    // New attempt / respawn.
    void resetLevel() {
        PlayLayer::resetLevel();

        this->dismissNotification();
        m_fields->levelFinished = false;
        this->refreshEligibility();

        // A "checkpoint respawn" is a Practice Mode respawn or a Platformer
        // respawn while a checkpoint exists. Those are NOT new attempts, so the
        // "already shown" flags are kept. Otherwise it's a fresh start: clear them.
        bool const checkpointRespawn =
            this->hasActiveCheckpoint() && (m_isPracticeMode || m_fields->isPlatformer);
        if (!checkpointRespawn) {
            m_fields->triggered.fill(false);
            m_fields->platformerShown = false;
        }

        // If the player (re)starts beyond a milestone (checkpoint, start pos),
        // count that milestone as passed so it doesn't fire instantly.
        if (!m_fields->isPlatformer) {
            float const startPercent = this->getCurrentPercent();
            for (std::size_t i = 0; i < MILESTONE_COUNT; ++i) {
                if (startPercent >= MILESTONE_PERCENTS[i]) m_fields->triggered[i] = true;
            }
        }
    }

    // Runs every frame.
    // VERSION RISK: if this hook ever fails to bind, PlayLayer::update is the
    // usual alternative.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!this->notificationsAllowed()) return;

        if (m_fields->isPlatformer) {
            this->checkPlatformerCheckpoint();
        } else {
            this->checkPercentMilestones();
        }
    }

    // Pausing dismisses the label (simplest, avoids animations running behind
    // the pause menu).
    void pauseGame(bool p0) {
        this->dismissNotification();
        PlayLayer::pauseGame(p0);
    }

    void levelComplete() {
        m_fields->levelFinished = true;
        this->dismissNotification();
        PlayLayer::levelComplete();
    }

    // Leaving the level. The label is also destroyed with the layer, but doing
    // it here releases the action's reference to the layer immediately.
    void onQuit() {
        m_fields->levelFinished = true;
        this->dismissNotification();
        PlayLayer::onQuit();
    }

    // ------------------------------------------------------------------------
    //  ELIGIBILITY
    // ------------------------------------------------------------------------

    bool notificationsAllowed() {
        auto* mod = Mod::get();
        if (!mod->getSettingValue<bool>("enabled")) return false;
        if (m_fields->levelFinished) return false;

        // VERSION RISK: m_isTestMode is PlayLayer's "test mode" flag.
        if (m_isTestMode) return false;

        if (m_isPracticeMode && !mod->getSettingValue<bool>("show-in-practice")) return false;

        if (!m_fields->eligibilityKnown) this->refreshEligibility();
        return m_fields->eligible;
    }

    // Level must be: a Demon (any Easy Demon .. Extreme Demon) AND longer than
    // 25 seconds (platformers excepted, see constants above).
    void refreshEligibility() {
        m_fields->eligibilityKnown = true;
        m_fields->eligible = false;
        if (!m_level) return;

        m_fields->isPlatformer = (m_level->m_levelLength == PLATFORMER_LENGTH_CATEGORY);

        // Demon check: the level's demon flag, or the 10-star rating that all
        // Demons have. Any demon sub-difficulty counts.
        bool const demon = toInt(m_level->m_demon) != 0 || toInt(m_level->m_stars) >= 10;
        if (!demon) {
            log::debug("Not eligible: level is not a Demon");
            return;
        }

        if (m_fields->isPlatformer && !PLATFORMER_APPLY_LENGTH_RULE) {
            m_fields->eligible = true;
            log::debug("Eligible: Platformer Demon (length rule skipped)");
            return;
        }

        float const seconds = this->estimateLevelSeconds();
        m_fields->eligible = seconds > MIN_LEVEL_SECONDS;
        log::debug("Level length estimate: {:.1f}s, eligible={}", seconds, m_fields->eligible);
    }

    // LENGTH ESTIMATE
    // GD does not store exact seconds. Two inputs are combined:
    //  1. The level's length category (m_level->m_levelLength):
    //       0 Tiny (<10s)   1 Short (10-29s)   2 Medium (30-59s)
    //       3 Long (60-119s)  4 XL (120s+)     5 Platformer
    //  2. The level width in units divided by the 1x player speed.
    // The width estimate is only accurate at constant 1x speed, so it is
    // clamped into the range the category allows. With no width data we use
    // the category's lower bound (Medium+ passes, Short does not).
    float estimateLevelSeconds() {
        float lo = 0.f;
        float hi = std::numeric_limits<float>::max();
        switch (m_level->m_levelLength) {
            case 0: hi = 10.f; break;
            case 1: lo = 10.f;  hi = 30.f;  break;
            case 2: lo = 30.f;  hi = 60.f;  break;
            case 3: lo = 60.f;  hi = 120.f; break;
            case 4: lo = 120.f; break;
            default: break;
        }

        float seconds = lo;
#if MM_USE_PLAYLAYER_LENGTH
        if (this->m_levelLength > 0.f) {
            seconds = this->m_levelLength / NORMAL_SPEED_UNITS_PER_SECOND;
        }
#endif
        return std::clamp(seconds, lo, hi);
    }

    // True while at least one checkpoint is stored (practice checkpoints in
    // classic levels, or reached checkpoints in platformers).
    bool hasActiveCheckpoint() {
        return m_checkpointArray != nullptr && m_checkpointArray->count() > 0;
    }

    // ------------------------------------------------------------------------
    //  TRIGGER LOGIC
    // ------------------------------------------------------------------------

    void checkPercentMilestones() {
        float const percent = this->getCurrentPercent();
        int toShow = -1;

        // Every crossed milestone is marked as triggered (so it never fires
        // twice in an attempt). If several are crossed in one frame, only the
        // highest one is shown.
        for (std::size_t i = 0; i < MILESTONE_COUNT; ++i) {
            if (m_fields->triggered[i] || percent < MILESTONE_PERCENTS[i]) continue;
            m_fields->triggered[i] = true;
            if (Mod::get()->getSettingValue<bool>(MILESTONE_SETTING_KEYS[i])) {
                toShow = static_cast<int>(i);
            }
        }

        if (toShow >= 0) {
            auto const idx = static_cast<std::size_t>(toShow);
            this->showNotification(pickQuote(milestonePool(idx), g_lastQuote[idx]));
        }
    }

    // Platformers: fire when the first checkpoint of the attempt appears in
    // PlayLayer's checkpoint array.
    // VERSION RISK: this assumes platformer checkpoints are stored in
    // m_checkpointArray. If they are not in your version, hook
    // CheckpointGameObject::triggerObject instead.
    void checkPlatformerCheckpoint() {
        if (m_fields->platformerShown || !this->hasActiveCheckpoint()) return;
        m_fields->platformerShown = true;
        if (!Mod::get()->getSettingValue<bool>("show-platformer")) return;
        this->showNotification(pickQuote(quotes::PLATFORMER_CHECKPOINT, g_lastQuote[3]));
    }

    // ------------------------------------------------------------------------
    //  NOTIFICATION UI
    // ------------------------------------------------------------------------

    void showNotification(std::string const& text) {
        if (text.empty()) return;

        // Replace any notification that is still on screen (no stacking).
        this->dismissNotification();

        // Add to the UI layer so the label stays fixed on screen (unaffected by
        // the camera). Fall back to the PlayLayer itself if there is no UILayer.
        CCNode* parent = m_uiLayer ? static_cast<CCNode*>(m_uiLayer) : static_cast<CCNode*>(this);
        auto const win = CCDirector::sharedDirector()->getWinSize();
        float const maxWidth  = win.width  * MAX_WIDTH_FRACTION;
        float const maxHeight = win.height * MAX_HEIGHT_FRACTION;

        // The parent (UILayer) may itself be scaled. All sizes below are computed
        // in SCREEN units (worldScale), then converted to this node's local scale.
        auto const origin = parent->convertToWorldSpace(ccp(0.f, 0.f));
        auto const unitX  = parent->convertToWorldSpace(ccp(1.f, 0.f));
        float parentScale = std::abs(unitX.x - origin.x);
        if (parentScale < 0.0001f) parentScale = 1.f;

        // Wrap the quote ourselves into lines that fit the width budget.
        float worldScale = LABEL_BASE_SCALE;
        std::string const wrapped = wrapText(text, worldScale, maxWidth);

        // Game font, golden color. Labels are not touch targets, so this never
        // blocks gameplay input.
        auto* label = CCLabelBMFont::create(wrapped.c_str(), "bigFont.fnt");
        label->setID("milestone-label"_spr);
        label->setColor(ccc3(255, 215, 0));
        label->setAlignment(kCCTextAlignmentCenter);
        label->setAnchorPoint({ 0.5f, 1.f }); // top-center anchored under the bar

        // Shrink if the wrapped block is still too wide or too tall.
        auto const size = label->getContentSize();
        if (size.width  * worldScale > maxWidth)  worldScale = maxWidth / size.width;
        if (size.height * worldScale > maxHeight) worldScale = std::min(worldScale, maxHeight / size.height);
        float const scale = worldScale / parentScale; // local scale to apply

        label->setPosition(this->computeNotificationPosition(parent, win));
        parent->addChild(label, LABEL_Z_ORDER);
        m_fields->label = label;

        // --- Entrance (setting: "Fade In" or "Jump In") ---
        bool const jumpIn = Mod::get()->getSettingValue<std::string>("animation-style") == "Jump In";
        CCFiniteTimeAction* entrance = nullptr;
        label->setOpacity(0);
        if (jumpIn) {
            label->setScale(0.f);
            entrance = CCSpawn::create(
                CCEaseBackOut::create(CCScaleTo::create(ENTRANCE_SECONDS, scale)), // bouncy overshoot
                CCFadeIn::create(ENTRANCE_SECONDS * 0.25f),
                nullptr
            );
        } else {
            label->setScale(scale);
            entrance = CCFadeIn::create(ENTRANCE_SECONDS);
        }

        // Entrance -> hold -> fade out -> clean up.
        // The CCCallFunc retains this layer until it finishes or the label is
        // stopped. dismissNotification() and scene cleanup both stop it.
        label->runAction(CCSequence::create(
            entrance,
            CCDelayTime::create(HOLD_SECONDS),
            CCFadeOut::create(FADE_OUT_SECONDS),
            CCCallFunc::create(this, callfunc_selector(MilestonePlayLayer::onNotificationFinished)),
            nullptr
        ));

        this->playNotificationSound();
    }

    void onNotificationFinished() {
        this->dismissNotification();
    }

    // Safe to call at any time, even with no notification showing.
    void dismissNotification() {
        if (auto* label = m_fields->label.data()) {
            label->stopAllActions();
            label->removeFromParentAndCleanup(true);
        }
        m_fields->label = nullptr;
    }

    // Returns the label position (in `parent` space): top edge just below the
    // progress bar, horizontally centered on screen.
    CCPoint computeNotificationPosition(CCNode* parent, CCSize const& win) {
        // Fallback (no bar, or the bar is hidden): a fixed spot near the top.
        CCPoint world = ccp(win.width / 2.f, win.height - FALLBACK_TOP_OFFSET);

        if (auto* bar = this->findProgressBar()) {
            if (bar->isVisible() && bar->getParent()) {
                auto const box = bar->boundingBox(); // in the bar's parent space
                auto const bottomCenter = bar->getParent()->convertToWorldSpace(
                    ccp(box.origin.x + box.size.width / 2.f, box.origin.y)
                );
                world = ccp(win.width / 2.f, bottomCenter.y - GAP_BELOW_BAR);
            }
        }
        return parent->convertToNodeSpace(world);
    }

    // VERSION RISK: relies on Geode's node IDs ("progress-bar"). We only check
    // direct children of PlayLayer and the UILayer. A full recursive search
    // would walk every game object and be slow in big levels.
    CCNode* findProgressBar() {
        if (auto* bar = this->getChildByID("progress-bar")) return bar;
        if (m_uiLayer) {
            if (auto* bar = m_uiLayer->getChildByID("progress-bar")) return bar;
        }
        return nullptr;
    }

    // ------------------------------------------------------------------------
    //  SOUND
    // ------------------------------------------------------------------------

    void playNotificationSound() {
        auto* mod = Mod::get();
        if (!mod->getSettingValue<bool>("sound-enabled")) return;

        float const volume = static_cast<float>(mod->getSettingValue<double>("sound-volume"));
        if (volume <= 0.f) return;

        auto* engine = FMODAudioEngine::sharedEngine();
        if (!engine) return;

        // In GD's FMOD wrapper the "speed" argument changes playback speed,
        // which also shifts pitch. That's how we randomize pitch (0.75x-1.25x).
        std::uniform_real_distribution<float> pitchDist(PITCH_MIN, PITCH_MAX);
        float const speed = pitchDist(rng());

        auto const path = resolveSoundPath();
        log::debug("Playing '{}' speed={:.2f} volume={:.2f}", path, speed, volume);

        // VERSION RISK: signature is playEffect(path, speed, p2, volume).
        // p2 is left at 0, which is what GD's own calls use.
        engine->playEffect(path, speed, 0.f, volume);
    }
};
