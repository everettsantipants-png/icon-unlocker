// ============================================================================
//  Icon Unlocker - main.cpp
//  Target: Geode v6.x, Geometry Dash 2.2091
//
//  WHAT IT DOES
//    You type icons like  "Wave 54, Cube 266"  into the mod's settings and the
//    game then treats those icons as unlocked, so you can pick and use them in
//    the garage.
//
//  HOW IT WORKS (and why it is safe)
//    We hook GameManager::isIconUnlocked(id, type), the game's own "is this icon
//    unlocked?" check. If the game says "locked" but the icon is on your list,
//    we answer "unlocked". Nothing is written to your save file, so removing an
//    icon from the list (or uninstalling the mod) simply locks it again.
//
//  SUPPORTED INPUT (case-insensitive, entries separated by commas)
//      Wave 54            one icon
//      Cube 266           one icon
//      Spider 10-20       a range
//      Ship all           every icon of that type
//    Types: cube, ship, ball, ufo (or bird), wave (or dart), robot, spider,
//           swing, jetpack
//
//  Anything tagged "VERSION RISK" may need adjusting if GD/Geode updates.
// ============================================================================

#include <Geode/Geode.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace {

// ---- PARSER BEGIN (pure text handling, no game calls) ----------------------

    // "last == ALL_ICONS" means "every icon of this type".
    constexpr int ALL_ICONS = std::numeric_limits<int>::max();

    struct IconRule {
        IconType type;
        int first; // inclusive, icon numbers start at 1
        int last;  // inclusive, or ALL_ICONS
    };

    struct ParseResult {
        std::vector<IconRule> rules;
        std::vector<std::string> errors; // entries we could not understand
    };

    std::string toLower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    std::string trim(std::string const& s) {
        std::size_t a = 0;
        std::size_t b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    // Icon type words that are accepted. Add more aliases here if you like.
    std::optional<IconType> typeFromWord(std::string const& word) {
        static std::vector<std::pair<std::string, IconType>> const names = {
            { "cube", IconType::Cube },     { "icon", IconType::Cube },
            { "ship", IconType::Ship },
            { "ball", IconType::Ball },
            { "ufo", IconType::Ufo },       { "bird", IconType::Ufo },
            { "wave", IconType::Wave },     { "dart", IconType::Wave },
            { "robot", IconType::Robot },
            { "spider", IconType::Spider },
            { "swing", IconType::Swing },
            { "jetpack", IconType::Jetpack },
        };
        for (auto const& [name, type] : names) {
            if (name == word) return type;
        }
        return std::nullopt;
    }

    // Reads a whole-string positive number (no exceptions thrown).
    bool parseNumber(std::string const& s, int& out) {
        if (s.empty() || s.size() > 6) return false;
        int value = 0;
        auto const* begin = s.data();
        auto const* end = s.data() + s.size();
        auto const [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc() || ptr != end || value < 1) return false;
        out = value;
        return true;
    }

    ParseResult parseIconList(std::string const& text) {
        ParseResult result;

        // Entries may be separated by commas, semicolons or new lines.
        std::string normalized = text;
        for (char& c : normalized) {
            if (c == ';' || c == '\n' || c == '\r') c = ',';
        }

        std::stringstream stream(normalized);
        std::string entry;
        while (std::getline(stream, entry, ',')) {
            entry = trim(entry);
            if (entry.empty()) continue;

            std::string const lowered = toLower(entry);

            // Leading letters are the type word, the rest is number/range/all.
            std::size_t i = 0;
            while (i < lowered.size() && std::isalpha(static_cast<unsigned char>(lowered[i]))) ++i;
            std::string const word = lowered.substr(0, i);
            std::string const rest = trim(lowered.substr(i));

            auto const type = typeFromWord(word);
            if (!type) {
                result.errors.push_back(entry + " (unknown icon type)");
                continue;
            }

            if (rest == "all" || rest == "*") {
                result.rules.push_back({ *type, 1, ALL_ICONS });
                continue;
            }

            auto const dash = rest.find('-');
            if (dash != std::string::npos) {
                int a = 0;
                int b = 0;
                if (!parseNumber(trim(rest.substr(0, dash)), a) ||
                    !parseNumber(trim(rest.substr(dash + 1)), b) || a > b) {
                    result.errors.push_back(entry + " (bad range)");
                    continue;
                }
                result.rules.push_back({ *type, a, b });
                continue;
            }

            int number = 0;
            if (!parseNumber(rest, number)) {
                result.errors.push_back(entry + " (missing or bad number)");
                continue;
            }
            result.rules.push_back({ *type, number, number });
        }
        return result;
    }

// ---- PARSER END -------------------------------------------------------------

    // ------------------------------------------------------------------------
    //  STATE (only touched from the game's main thread)
    // ------------------------------------------------------------------------
    std::vector<IconRule> g_rules;
    bool g_enabled = true;

    char const* typeName(IconType type) {
        switch (type) {
            case IconType::Cube:    return "Cube";
            case IconType::Ship:    return "Ship";
            case IconType::Ball:    return "Ball";
            case IconType::Ufo:     return "UFO";
            case IconType::Wave:    return "Wave";
            case IconType::Robot:   return "Robot";
            case IconType::Spider:  return "Spider";
            case IconType::Swing:   return "Swing";
            case IconType::Jetpack: return "Jetpack";
            default:                return "Icon";
        }
    }

    std::string describe(IconRule const& rule) {
        std::string text = typeName(rule.type);
        text += ' ';
        if (rule.last == ALL_ICONS) text += "(all)";
        else if (rule.first == rule.last) text += std::to_string(rule.first);
        else text += std::to_string(rule.first) + "-" + std::to_string(rule.last);
        return text;
    }

    std::string join(std::vector<std::string> const& parts) {
        std::string out;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (i) out += ", ";
            out += parts[i];
        }
        return out;
    }

    bool isForcedUnlocked(int id, IconType type) {
        for (auto const& rule : g_rules) {
            if (rule.type == type && id >= rule.first && id <= rule.last) return true;
        }
        return false;
    }

    // Parses the setting text and stores the rules. With notify = true it also
    // checks the numbers against how many icons the game really has and shows
    // a popup notification with the result.
    void applyIconList(std::string const& text, bool notify) {
        auto parsed = parseIconList(text);
        std::vector<std::string> problems = parsed.errors;
        std::vector<IconRule> accepted;

        // Only ask the game for icon counts when the user just changed the
        // setting (the game is fully loaded by then).
        GameManager* gm = notify ? GameManager::sharedState() : nullptr;

        for (auto rule : parsed.rules) {
            if (gm) {
                // VERSION RISK: countForType(IconType) returns how many icons exist.
                int const count = gm->countForType(rule.type);
                if (count > 0) {
                    if (rule.first > count) {
                        problems.push_back(describe(rule) + " (only " + std::to_string(count) + " exist)");
                        continue;
                    }
                    if (rule.last != ALL_ICONS) rule.last = std::min(rule.last, count);
                }
            }
            accepted.push_back(rule);
        }
        g_rules = std::move(accepted);

        if (!notify) return;

        std::vector<std::string> names;
        for (auto const& rule : g_rules) names.push_back(describe(rule));

        std::string message;
        NotificationIcon icon = NotificationIcon::Success;
        if (!problems.empty()) {
            message = "Couldn't use: " + join(problems);
            if (!names.empty()) message += "\nUnlocked: " + join(names);
            icon = NotificationIcon::Warning;
        } else if (names.empty()) {
            message = "No icons set. Type something like: Wave 54";
            icon = NotificationIcon::Info;
        } else {
            message = "Unlocked: " + join(names);
        }
        // `message` stays alive for the whole call; Notification copies the text.
        Notification::create(message, icon)->show();
    }

} // namespace

// ----------------------------------------------------------------------------
//  Load the saved setting at startup and react when the user changes it.
// ----------------------------------------------------------------------------
$on_mod(Loaded) {
    g_enabled = Mod::get()->getSettingValue<bool>("enabled");
    applyIconList(Mod::get()->getSettingValue<std::string>("icons"), false);

    listenForSettingChanges<bool>("enabled", [](bool value) {
        g_enabled = value;
    });
    listenForSettingChanges<std::string>("icons", [](std::string value) {
        applyIconList(value, true);
    });
}

// ----------------------------------------------------------------------------
//  HOOK: GameManager::isIconUnlocked
//  The garage and icon-select code ask this before letting you use an icon.
//  VERSION RISK: if the garage still shows a lock after you add an icon, the
//  game may also check GameStatsManager::isItemUnlocked for that icon. In that
//  case, hook that function too (map IconType to UnlockType first).
// ----------------------------------------------------------------------------
class $modify(UnlockerGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        // Respect the real answer first; we only ever ADD unlocks.
        if (GameManager::isIconUnlocked(id, type)) return true;
        return g_enabled && isForcedUnlocked(id, type);
    }
};
