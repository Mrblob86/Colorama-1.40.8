// Colorama - originally by cal117 (GPL-2.0).
// Modified in December 2026 by Mrblob86: rewritten for Beat Saber 1.40.8 on Quest.
// This program is free software, licensed under the GNU General Public License, version 2
// (see the LICENSE file). It comes with ABSOLUTELY NO WARRANTY.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

#include "scotland2/shared/loader.hpp"
#include "paper2_scotland2/shared/logger.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-functions.hpp"
#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "custom-types/shared/register.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite.hpp"

#include "GlobalNamespace/ComboUIController.hpp"
#include "GlobalNamespace/GameEnergyUIPanel.hpp"
#include "GlobalNamespace/LightIdColorPair.hpp"
#include "GlobalNamespace/MainMenuViewController.hpp"
#include "GlobalNamespace/MenuLightsManager.hpp"
#include "GlobalNamespace/MenuLightsPresetSO.hpp"
#include "GlobalNamespace/ScoreMultiplierUIController.hpp"
#include "GlobalNamespace/SongProgressUIController.hpp"
#include "HMUI/ImageView.hpp"
#include "HMUI/ViewController.hpp"
#include "TMPro/TextMeshProUGUI.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/SpriteRenderer.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/Image.hpp"

using namespace UnityEngine;

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};
static constexpr auto logger = Paper::ConstLoggerContext("Colorama");

// ---- config: name -> value; colors are name_r / name_g / name_b ----
static std::map<std::string, float> cfg = {
    {"menuLights", 0}, {"menuLights_r", 0.2f}, {"menuLights_g", 0.6f}, {"menuLights_b", 1},
    {"feet", 0}, {"feet_r", 1}, {"feet_g", 1}, {"feet_b", 1},
    {"glowLines", 1}, {"noteDecor", 1}, {"fogRing", 1}, {"floor", 1},
    {"combo", 0}, {"comboTop_r", 1}, {"comboTop_g", 0.2f}, {"comboTop_b", 0.2f},
    {"comboBottom_r", 0.2f}, {"comboBottom_g", 0.2f}, {"comboBottom_b", 1},
    {"mult", 0}, {"rainbow8", 1},
    {"mult1_r", 1}, {"mult1_g", 1}, {"mult1_b", 1}, {"mult2_r", 1}, {"mult2_g", 0.8f}, {"mult2_b", 0.2f},
    {"mult4_r", 1}, {"mult4_g", 0.4f}, {"mult4_b", 0.1f}, {"mult8_r", 1}, {"mult8_g", 0.1f}, {"mult8_b", 0.1f},
    {"energy", 0}, {"rainbowFull", 0},
    {"low_r", 1}, {"low_g", 0}, {"low_b", 0}, {"mid_r", 1}, {"mid_g", 1}, {"mid_b", 0}, {"high_r", 0}, {"high_g", 1}, {"high_b", 0},
    {"progress", 0}, {"progress_r", 0.2f}, {"progress_g", 0.8f}, {"progress_b", 1}};

static const char* cfgDir = "/sdcard/ModData/com.beatgames.beatsaber/Configs";
static const char* cfgFile = "/sdcard/ModData/com.beatgames.beatsaber/Configs/Colorama.txt";

static void SaveCfg() {
    std::error_code ec;
    std::filesystem::create_directories(cfgDir, ec);
    std::ofstream out(cfgFile, std::ios::trunc);
    for (auto& [k, v] : cfg) out << k << ' ' << v << '\n';
}
static void LoadCfg() {
    std::ifstream in(cfgFile);
    if (!in) { SaveCfg(); return; }
    std::string k; float v;
    while (in >> k >> v)
        if (cfg.contains(k) && std::isfinite(v)) cfg[k] = v;
}
static bool On(const char* key) { return cfg[key] != 0; }
static Color Col(std::string name, float a = 1) {
    return Color(cfg[name + "_r"], cfg[name + "_g"], cfg[name + "_b"], a);
}

// ---- menu lighting ----
static std::map<void*, UnityW<GlobalNamespace::MenuLightsPresetSO>> tinted;
static std::vector<void*> tintedValues;

static GlobalNamespace::MenuLightsPresetSO* Tint(GlobalNamespace::MenuLightsPresetSO* preset) {
    for (auto v : tintedValues) if (v == (void*) preset) return preset;  // already tinted
    auto it = tinted.find(preset);
    if (it != tinted.end() && it->second) return it->second.ptr();
    auto copy = Object::Instantiate(preset);
    auto pairs = copy->_lightIdColorPairs;
    for (int i = 0; i < (int) pairs.size(); i++) {
        if (!pairs[i]) continue;
        pairs[i]->_useScriptableObjectColor = false;
        pairs[i]->color = Col("menuLights");
    }
    tinted[preset] = copy;
    tintedValues.push_back(copy);
    return copy;
}

MAKE_HOOK_MATCH(SetColorPreset, &GlobalNamespace::MenuLightsManager::SetColorPreset, void,
                GlobalNamespace::MenuLightsManager* self, GlobalNamespace::MenuLightsPresetSO* preset, bool animated, float duration) {
    if (On("menuLights") && preset) preset = Tint(preset);
    SetColorPreset(self, preset, animated, duration);
}

static void SetActiveIfFound(Transform* parent, const char* name, bool active) {
    auto child = parent->Find(name);
    if (child) child->get_gameObject()->SetActive(active);
}

static void ApplyMenuObjects() {
    auto env = GameObject::Find("DefaultMenuEnvironment");
    if (env) {
        auto t = env->get_transform();
        SetActiveIfFound(t, "GlowLines", On("glowLines"));
        SetActiveIfFound(t, "GlowLines (1)", On("glowLines"));
        SetActiveIfFound(t, "PileOfNotes", On("noteDecor"));
        SetActiveIfFound(t, "Notes", On("noteDecor"));
        SetActiveIfFound(t, "MenuFogRing", On("fogRing"));
        SetActiveIfFound(t, "BasicMenuGround", On("floor"));
    }
    if (On("feet")) {
        auto place = GameObject::Find("PlayersPlace");
        if (place) {
            auto sprite = place->GetComponentInChildren<SpriteRenderer*>();
            if (sprite) sprite->set_color(Col("feet"));
        }
    }
}

MAKE_HOOK_MATCH(MainMenuDidActivate, &GlobalNamespace::MainMenuViewController::DidActivate, void,
                GlobalNamespace::MainMenuViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    MainMenuDidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);
    ApplyMenuObjects();
}

// ---- gameplay: combo ----
MAKE_HOOK_MATCH(ComboStart, &GlobalNamespace::ComboUIController::Start, void, GlobalNamespace::ComboUIController* self) {
    ComboStart(self);
    if (!On("combo")) return;
    auto lines = self->GetComponentsInChildren<HMUI::ImageView*>();
    if (lines.size() < 2) return;
    for (int i = 0; i < 2; i++) {
        lines[i]->_gradient = false;
        lines[i]->set_color(Col(i == 0 ? "comboTop" : "comboBottom"));
    }
}

// ---- gameplay: multiplier ----
MAKE_HOOK_MATCH(MultiplierUpdate, &GlobalNamespace::ScoreMultiplierUIController::Update, void, GlobalNamespace::ScoreMultiplierUIController* self) {
    MultiplierUpdate(self);
    if (!On("mult")) return;
    auto texts = self->_multiplierTexts;
    auto bgT = self->get_transform()->Find("BGCircle");
    auto fg = self->_multiplierProgressImage;
    if (texts.size() < 2 || !texts[1] || !bgT || !fg) return;
    auto bg = bgT->GetComponent<UI::Image*>();
    if (!bg) return;

    std::string number = static_cast<std::string>(texts[1]->get_text());
    const char* key = number == "1" ? "mult1" : number == "2" ? "mult2" : number == "4" ? "mult4" : number == "8" ? "mult8" : nullptr;
    if (!key) return;
    Color c = Col(key);
    if (number == "8" && On("rainbow8")) {
        float t = std::fmod(Time::get_time() * 0.5f, 2.0f);
        bg->set_color(Color::HSVToRGB(t > 1 ? 2 - t : t, 1, 1));
        return;
    }
    bg->set_color(Color(c.r, c.g, c.b, 0.25f));
    fg->set_color(c);
}

// ---- gameplay: energy bar ----
MAKE_HOOK_MATCH(EnergyRefresh, &GlobalNamespace::GameEnergyUIPanel::RefreshEnergyUI, void, GlobalNamespace::GameEnergyUIPanel* self, float energy) {
    EnergyRefresh(self, energy);
    if (!On("energy") || !self->_energyBar) return;
    Color c;
    if (On("rainbowFull") && energy >= 0.999f) {
        float t = std::fmod(Time::get_time() * 0.5f, 2.0f);
        c = Color::HSVToRGB(t > 1 ? 2 - t : t, 1, 1);
    } else if (energy >= 0.5f) {
        c = Color::Lerp(Col("mid"), Col("high"), (energy - 0.5f) * 2);
    } else {
        c = Color::Lerp(Col("low"), Col("mid"), energy * 2);
    }
    self->_energyBar->set_color(c);
}

// ---- gameplay: progress bar ----
MAKE_HOOK_MATCH(ProgressStart, &GlobalNamespace::SongProgressUIController::Start, void, GlobalNamespace::SongProgressUIController* self) {
    ProgressStart(self);
    if (On("progress") && self->_progressImage) self->_progressImage->set_color(Col("progress"));
}

// ---- settings ----
static void Toggle(Transform* p, StringW label, std::string key, bool menuObjects = false) {
    BSML::Lite::CreateToggle(p, label, cfg[key] != 0, [key, menuObjects](bool v) {
        cfg[key] = v; SaveCfg();
        if (menuObjects) ApplyMenuObjects();
    });
}
static void Picker(Transform* p, StringW label, std::string name) {
    BSML::Lite::CreateColorPicker(p, label, Col(name), [name](Color c) {
        cfg[name + "_r"] = c.r; cfg[name + "_g"] = c.g; cfg[name + "_b"] = c.b; SaveCfg();
        if (name == "menuLights") { tinted.clear(); tintedValues.clear(); }
        if (name == "feet") ApplyMenuObjects();
    });
}

static void SettingsActivated(HMUI::ViewController* self, bool firstActivation, bool, bool) {
    if (!firstActivation) return;
    auto box = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
    Transform* p = box->get_transform().ptr();

    BSML::Lite::CreateText(p, "Menu (lighting changes show after the next menu change)", 4.0f);
    Toggle(p, "Custom Menu Lighting", "menuLights"); Picker(p, "Menu Lighting Color", "menuLights");
    Toggle(p, "Custom Feet Marker Color", "feet"); Picker(p, "Feet Marker Color", "feet");
    Toggle(p, "Logo Glow Lines", "glowLines", true);
    Toggle(p, "Floating Notes", "noteDecor", true);
    Toggle(p, "Fog Ring", "fogRing", true);
    Toggle(p, "Floor", "floor", true);

    BSML::Lite::CreateText(p, "Combo (next song)", 4.0f);
    Toggle(p, "Custom Combo Lines", "combo"); Picker(p, "Top Line", "comboTop"); Picker(p, "Bottom Line", "comboBottom");

    BSML::Lite::CreateText(p, "Multiplier (next song)", 4.0f);
    Toggle(p, "Custom Multiplier Colors", "mult"); Toggle(p, "Rainbow At 8x", "rainbow8");
    Picker(p, "1x", "mult1"); Picker(p, "2x", "mult2"); Picker(p, "4x", "mult4"); Picker(p, "8x", "mult8");

    BSML::Lite::CreateText(p, "Energy Bar (next song)", 4.0f);
    Toggle(p, "Custom Energy Colors", "energy"); Toggle(p, "Rainbow At Full Energy", "rainbowFull");
    Picker(p, "Low Energy", "low"); Picker(p, "Mid Energy", "mid"); Picker(p, "High Energy", "high");

    BSML::Lite::CreateText(p, "Progress Bar (next song)", 4.0f);
    Toggle(p, "Custom Progress Bar Color", "progress"); Picker(p, "Progress Bar Color", "progress");
}

extern "C" __attribute__((visibility("default"))) void setup(CModInfo* info) {
    *info = modInfo.to_c();
    Paper::Logger::RegisterFileContextId(MOD_ID);
    LoadCfg();
}

extern "C" __attribute__((visibility("default"))) void late_load() {
    il2cpp_functions::Init();
    custom_types::Register::AutoRegister();
    BSML::Init();
    BSML::Register::RegisterSettingsMenu("Colorama", SettingsActivated, false);
    INSTALL_HOOK(logger, SetColorPreset);
    INSTALL_HOOK(logger, MainMenuDidActivate);
    INSTALL_HOOK(logger, ComboStart);
    INSTALL_HOOK(logger, MultiplierUpdate);
    INSTALL_HOOK(logger, EnergyRefresh);
    INSTALL_HOOK(logger, ProgressStart);
    logger.info("Colorama hooks installed");
}
