// Offline chat commands, used when no API key is set. No game code here.
#pragma once
#include "planner.hpp"
#include <cctype>
#include <sstream>

namespace deco {

// The game's fonts only draw plain characters, so curly quotes, long dashes and the like are swapped.
inline std::string plainText(std::string const& text) {
    static const std::pair<const char*, const char*> swaps[] = {
        {"\u2018", "'"}, {"\u2019", "'"}, {"\u201C", "\""}, {"\u201D", "\""}, {"\u2013", "-"}, {"\u2014", " - "},
        {"\u2026", "..."}, {"\u00A0", " "}, {"\u2022", "-"}, {"\u2192", "->"}, {"\u00D7", "x"}};
    std::string out;
    for (size_t i = 0; i < text.size();) {
        unsigned char c = text[i];
        if (c < 128) {
            if (c == '\n' || c >= 32) out += (char)c;
            else if (c == '\t') out += ' ';
            i++;
            continue;
        }
        size_t length = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        for (auto& [from, to] : swaps)
            if (text.compare(i, length, from) == 0) out += to;
        i += length;
    }
    return out;
}

// Breaks text into lines no wider than `width`, as measured by `measure(line)`.
template <class Measure>
std::string wrapText(std::string const& text, float width, Measure measure) {
    std::string out, line, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        std::string joined = line.empty() ? word : line + " " + word;
        if (measure(joined) <= width) line = joined;
        else {
            if (!line.empty()) out += line + "\n";
            line.clear();
            for (char c : word) {  // a single word longer than the line is cut
                if (!line.empty() && measure(line + c) > width) {
                    out += line + "\n";
                    line.clear();
                }
                line += c;
            }
        }
        word.clear();
    };
    for (char c : text) {
        if (c == ' ' || c == '\n') flushWord();
        else word += c;
        if (c == '\n') {
            out += line + "\n";
            line.clear();
        }
    }
    flushWord();
    out += line;
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

inline std::string lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

using ChannelColors = std::vector<std::pair<int, Rgb>>;

inline std::string runCommand(Style& style, std::string const& text, Extras* extras = nullptr,
                              ChannelColors* channels = nullptr, bool* apply = nullptr) {
    std::string t = " ";
    for (unsigned char c : text) t += std::isalnum(c) ? (char)std::tolower(c) : ' ';
    t += " ";
    auto has = [&](std::string const& w) { return t.find(" " + w + " ") != std::string::npos; };
    std::string done;

    for (auto& p : presets()) {
        auto n = lower(p.name);
        if (has(n) || (n == "glow neon" && has("neon"))) { style = p; done += "Style: " + p.name + ". "; }
    }

    for (auto& option : chatThemes())
        for (auto& word : option.words)
            if (has(word)) {
                style = buildStyles({option.theme})[0];
                done += "Designed a " + option.theme.name + " theme. ";
                break;
            }
    if (has("surprise") || has("random")) {
        static unsigned turn = 0;
        auto& options = chatThemes();
        turn++;
        unsigned pick = noise((int)style.name.size(), (int)turn) % options.size();
        if (options[pick].theme.name == style.name) pick = (pick + 1) % options.size();
        style = buildStyles({options[pick].theme})[0];
        done += "Designed a " + style.name + " theme. ";
    }

    std::istringstream in(t);
    std::vector<std::string> words;
    for (std::string w; in >> w;) words.push_back(w);

    const std::pair<const char*, Rgb> colors[] = {
        {"red",{220,40,40}}, {"orange",{255,140,30}}, {"yellow",{255,225,60}}, {"green",{60,200,80}},
        {"cyan",{0,230,230}}, {"blue",{50,100,240}}, {"purple",{140,60,220}}, {"pink",{255,100,190}},
        {"white",{255,255,255}}, {"black",{0,0,0}}, {"gray",{128,128,128}}};
    const std::pair<const char*, int> targets[] = {
        {"background",BgCol}, {"bg",BgCol}, {"ground",GroundCol}, {"line",LineCol}, {"outline",EdgeCol},
        {"edge",EdgeCol}, {"edges",EdgeCol}, {"blocks",FillCol}, {"block",FillCol}, {"fill",FillCol},
        {"design",DesignCol}, {"glow",GlowCol}, {"accent",AccentCol}, {"air",AirCol},
        {"particles",AirCol}, {"scene",SceneCol}, {"scenery",SceneCol}};
    for (size_t i = 0; i < words.size(); i++)
        for (auto& [cname, rgb] : colors) {
            if (words[i] != cname) continue;
            // "<color> <part>" or "<part> <color>"
            std::string next = i + 1 < words.size() ? words[i + 1] : "";
            std::string prev = i > 0 ? words[i - 1] : "";
            int found = -1;
            for (auto& [tname, paint] : targets) if (next == tname) found = paint;
            if (found < 0)
                for (auto& [tname, paint] : targets) if (prev == tname) found = paint;
            bool gray = rgb.r == rgb.g && rgb.g == rgb.b;
            if (found < 0 && !gray && (next == "theme" || next == "style" || next == "level" || next == "deco" || next == "palette")) {
                style = tint(style, rgb);
                done += std::string("Palette turned ") + cname + ". ";
            }
            if (found >= 0) {
                style.colors[found] = rgb;
                done += std::string(PAINT_NAMES[found]) + " color: " + cname + ". ";
            }
        }

    // "channel 5 red" edits any color channel of the level.
    if (channels)
        for (size_t i = 0; i + 2 < words.size(); i++) {
            auto& n = words[i + 1];
            if (words[i] != "channel" || n.size() > 4 || n.find_first_not_of("0123456789") != std::string::npos) continue;
            for (auto& [cname, rgb] : colors)
                if (words[i + 2] == cname) {
                    channels->push_back({std::stoi(n), rgb});
                    done += "Channel " + n + ": " + cname + ". ";
                }
        }

    const std::pair<const char*, int> parts[] = {
        {"grass",Top}, {"top",Top}, {"chains",Hanging}, {"hanging",Hanging}, {"gears",Center},
        {"center",Center}, {"pillars",Backdrop}, {"backdrop",Backdrop}, {"glow",Glow},
        {"outline",Edge}, {"outlines",Edge}, {"design",Design}, {"designs",Design}, {"fill",Fill}, {"air",Air}, {"particles",Air}};
    for (auto& [word, slot] : parts) {
        bool off = has(std::string("no ") + word) || has(std::string("remove ") + word);
        bool on = has(std::string("add ") + word);
        if (!off && !on) continue;
        if (on && style.ids[slot].empty()) {
            done += std::string("This style has no objects for ") + word + "; set some in Objects. ";
            continue;
        }
        style.on[slot] = on;
        done += std::string(word) + (on ? " on. " : " off. ");
    }

    for (int i = 1; i < SceneCount; i++) {
        std::string n = SCENE_NAMES[i];
        if (has(n + " background") || has("background " + n)) { style.scene = n; done += "Background: " + n + ". "; }
    }
    for (std::string look : LOOK_NAMES)
        if (has(look + " blocks") || has(look + " look")) { style.look = look; done += "Block design: " + look + ". "; }
    if (has("no background")) { style.scene = "none"; done += "Background removed. "; }
    else if (has("make a background") || has("make background") || has("add background")) {
        for (auto& p : presets())
            if (p.name == style.name) style.scene = p.scene;
        done += "Background: " + style.scene + ". ";
    }

    if (has("more air")) { style.air = std::min(10, style.air + 2); style.on[Air] = true; done += "More air filler. "; }
    if (has("less air")) { style.air = std::max(1, style.air - 2); done += "Less air filler. "; }
    if (has("more deco")) { style.spacing = std::max(1, style.spacing - 1); done += "More decoration. "; }
    if (has("less deco")) { style.spacing = std::min(12, style.spacing + 1); done += "Less decoration. "; }
    if (has("thicker")) { style.edgeWidth = std::min(8.f, style.edgeWidth + 1); done += "Thicker outlines. "; }
    if (has("thinner")) { style.edgeWidth = std::max(1.f, style.edgeWidth - 1); done += "Thinner outlines. "; }

    if (extras) {
        const std::pair<const char*, bool Extras::*> switches[] = {
            {"parallax", &Extras::parallax}, {"pulse", &Extras::pulse}, {"fillers", &Extras::fillers},
            {"sections", &Extras::sections}};
        for (auto& [word, field] : switches) {
            bool off = has(std::string("no ") + word);
            if (!off && !has(std::string("add ") + word)) continue;
            extras->*field = !off;
            done += std::string(word) + (off ? " off. " : " on. ");
        }
        if (has("keep black")) { extras->keepBlack = true; done += "Black objects stay as they are. "; }
        if (has("decorate black")) { extras->keepBlack = false; done += "Black objects get decorated too. "; }
        if (has("hide layout")) { extras->hideLayout = true; done += "Layout will be hidden. "; }
        if (has("show layout")) { extras->hideLayout = false; done += "Layout will stay visible. "; }
    }

    bool wantsDeco = false;
    for (auto word : {"decorate", "apply", "surprise"}) wantsDeco = wantsDeco || has(word);
    for (auto what : {"my level", "the level", "it", "this"}) wantsDeco = wantsDeco || has(std::string("deco ") + what);
    if (apply && wantsDeco) {
        *apply = true;
        return done.empty() ? "Decorating with the " + style.name + " style." : done + "Decorating now.";
    }

    if (done.empty())
        return "Offline mode. Describe a theme and say decorate: \"decorate my level like a haunted forest\", "
               "\"cyberpunk, apply\", \"surprise me\". Also: red theme, blue background, circuit blocks, more air, no grass. "
               "Add an API key in the mod settings for free-form chat.";
    return done + "Press Apply to use it.";
}

}  // namespace deco
