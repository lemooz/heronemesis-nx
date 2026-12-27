#include <algorithm>
#include <iterator>

#include <toml++/toml.hpp>

#include "app/app.h"
#include "audio/output.h"
#include "common/menu.h"
#include "common/mouse_keyboard.h"
#include "common/options.h"

namespace game {

namespace {

void Pad(int port, input::Pad& pad) {
    input::SeenPad(pad);
    if (port == 0) pad.connected = true;
    if (app::MenuOpen()) {
        pad = input::Pad{.connected = pad.connected};
        return;
    }
    if (Opt().swap_ab) std::swap(pad.analog[0], pad.analog[1]);
    if (Opt().swap_xy) std::swap(pad.analog[2], pad.analog[3]);
    if (port == 0) input::Keyboard(pad);
}

void Rumble(int port, uint16_t& left, uint16_t& right) {
    if (!Opt().rumble) {
        left = 0;
        right = 0;
        return;
    }
    if (port != 0 || !input::KeyboardActive()) return;
    left = 0;
    right = 0;
}

void Load(const void* table) {
    const toml::table& t = *static_cast<const toml::table*>(table);
    Options& o = Opt();
    o.mouse_sensitivity = float(t["mouse_sensitivity"].value_or(double(o.mouse_sensitivity)));
    o.touch_sensitivity = float(t["touch_sensitivity"].value_or(double(o.mouse_sensitivity)));
    o.left_sensitivity = float(t["left_stick_sensitivity"].value_or(double(o.left_sensitivity)));
    o.right_sensitivity = float(t["right_stick_sensitivity"].value_or(double(o.right_sensitivity)));
    std::string language = t["language"].value_or(o.language);
    bool known = std::find(std::begin(kLanguages), std::end(kLanguages), language) != std::end(kLanguages);
    if (known) o.language = language;
    if (const toml::table* keys = t["keys"].as_table())
        for (auto&& [id, value] : *keys)
            if (auto v = value.value<std::string>()) o.keys[std::string(id.str())] = *v;
}

void Init() {
    BootLanguage();
    input::LoadBindings();
    audio::SetOutputMode(Opt().audio_output);
    buttons::Init(app::ExeDir() / "game");
}

void Save(void* table) {
    toml::table& t = *static_cast<toml::table*>(table);
    const Options& o = Opt();
    t.insert("left_stick_sensitivity", double(o.left_sensitivity));
    t.insert("right_stick_sensitivity", double(o.right_sensitivity));
    t.insert("language", o.language);
}

}  // namespace

Options& Opt() {
    static Options o;
    return o;
}

const std::string& BootLanguage() {
    static const std::string language = Opt().language;
    return language;
}

bool OledBoost() { return Opt().oled != 0; }

bool LanguageAvailable(const std::string& code) {
    return code == "en" || code == "pt" || code == "es" || code == "fr" || code == "de" || code == "it";
}

}  // namespace game

const app::GameInfo app::kGame = {
    .title = L"Marvel Nemesis: Rise of the Imperfects",
    .short_title = L"Marvel Nemesis NX",
    .name = L"MarvelNemesisNX",
    .log = "marvelnemesis",
    .settings = "MarvelNemesisNX.ini",
    .splash = nullptr,
    .missing = L"Put your extracted Xbox copy of Marvel Nemesis in sdmc:/switch/MarvelNemesisNX/game/ (default.xbe and game folders).",
    .images = {{"default.xbe", "MarvelNemesisNX"}},
    .options = {{"fps_counter", &game::Opt().fps_counter, nullptr},
                {"skip_intros", &game::Opt().skip_intros, nullptr},
                {"render_percent_docked", nullptr, &game::Opt().render_percent_docked},
                {"object_distance", nullptr, &game::Opt().object_distance},
                {"rumble", &game::Opt().rumble, nullptr},
                {"swap_ab", &game::Opt().swap_ab, nullptr},
                {"swap_xy", &game::Opt().swap_xy, nullptr},
                {"screen_filter", nullptr, &game::Opt().screen_filter},
                {"brightness", nullptr, &game::Opt().brightness},
                {"render_wide", nullptr, &game::Opt().render_wide},
                {"oled_screen", nullptr, &game::Opt().oled},
                {"left_stick_deadzone", nullptr, &game::Opt().left_deadzone},
                {"right_stick_deadzone", nullptr, &game::Opt().right_deadzone},
                {"audio_output", nullptr, &game::Opt().audio_output}},
    .load = game::Load,
    .save = game::Save,
    .init = game::Init,
    .loaded = nullptr,
    .window = nullptr,
    .message = nullptr,
    .ui = app::DrawUi,
    .pad = game::Pad,
    .rumble = game::Rumble,
};
