// SPDX-License-Identifier: BSD-3-Clause
#include "save_ram.h"
#include "core_options.h"
#include "initial_nvram.h"
#include "nvram_settings.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <numeric>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace sm2;

int failures = 0;
std::map<std::string, std::string> option_labels;
std::map<std::string, std::string> option_infos;
std::map<std::string, bool> option_visibility;
std::map<std::string, std::string> option_values;
bool legacy_registration = false;
std::vector<std::string> legacy_keys;

bool option_environment(unsigned command, void* data)
{
    if (command == RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION) {
        *static_cast<unsigned*>(data) = legacy_registration ? 0 : 2;
        return true;
    }
    if (command == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2) {
        const auto* options = static_cast<retro_core_options_v2*>(data);
        for (auto* definition = options->definitions; definition && definition->key; ++definition) {
            option_labels[definition->key] = definition->desc ? definition->desc : "";
            option_infos[definition->key] = definition->info ? definition->info : "";
        }
        return true;
    }
    if (command == RETRO_ENVIRONMENT_SET_VARIABLES) {
        legacy_keys.clear();
        const auto* variables = static_cast<retro_variable*>(data);
        for (const auto* variable = variables; variable->key; ++variable)
            legacy_keys.emplace_back(variable->key);
        return true;
    }
    if (command == RETRO_ENVIRONMENT_GET_VARIABLE) {
        auto* variable = static_cast<retro_variable*>(data);
        const auto selected = option_values.find(variable->key);
        if (selected != option_values.end()) {
            variable->value = selected->second.c_str();
            return true;
        }
        if (std::string_view(variable->key) == "sm2_nvram_settings") {
            variable->value = "enabled";
            return true;
        }
        return false;
    }
    if (command == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY) {
        const auto* display = static_cast<retro_core_option_display*>(data);
        option_visibility[display->key] = display->visible;
        return true;
    }
    return command == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_UPDATE_DISPLAY_CALLBACK;
}
void expect(bool condition, const char* description)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

void expect_game(bool condition, std::string_view game, const char* description)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL [%.*s]: %s\n", static_cast<int>(game.size()),
                     game.data(), description);
        ++failures;
    }
}

libretro::SaveRam valid_vf2_save(std::array<u8, libretro::kBackupRamSize>& backup,
                                 std::array<u8, libretro::kEepromSize>& eeprom)
{
    backup.fill(0xff);
    eeprom.fill(0xff);
    backup[0x3306] = 0x18;
    backup[0x3307] = 0;
    constexpr std::string_view title = "VIRTUA FIGHTER 2";
    std::copy(title.begin(), title.end(), backup.begin() + 0x3308);
    const u16 crc = libretro::crc16_ccitt(std::span<const u8>(backup).subspan(0x3340, 29));
    backup[0x3302] = static_cast<u8>(crc);
    backup[0x3303] = static_cast<u8>(crc >> 8);
    libretro::SaveRam save{};
    libretro::export_save_ram("vf2", backup, eeprom, save);
    return save;
}
}

void check_sonic_energy_transitions()
{
    using namespace sm2;
    using namespace sm2::libretro;
    constexpr const char* keys[] = {"easy", "normal", "hard", "hardest"};
    // Executed original Service Menu callback results, in selector order.
    constexpr u16 native_energy[2][4] = {{176, 160, 144, 128}, {220, 200, 180, 160}};
    size_t cases = 0;
    for (const char* game : {"schamp", "sfight"}) {
        std::array<u8, kBackupRamSize> backup{};
        std::array<u8, kEepromSize> eeprom{};
        const auto seeded = initial_nvram::seed(game, backup, eeprom);
        expect_game(seeded == initial_nvram::SeedResult::Loaded, game,
                    "Sonic ENERGY regression template decodes");
        if (seeded != initial_nvram::SeedResult::Loaded) continue;
        const auto seed_backup = backup;
        const auto seed_eeprom = eeprom;
        const auto options = nvram::options_for_game(game);
        size_t fields[2] = {options.size(), options.size()};
        for (size_t i = 0; i < options.size(); ++i) {
            if (options[i].suffix == std::string_view("energy_1p")) fields[0] = i;
            if (options[i].suffix == std::string_view("energy_vs")) fields[1] = i;
        }
        expect_game(fields[0] < fields[1] && fields[1] < options.size(), game,
                    "Sonic ENERGY fields follow the native 1P then VS menu order");
        if (fields[0] >= fields[1] || fields[1] >= options.size()) continue;
        for (unsigned old_1p = 0; old_1p < 4; ++old_1p)
        for (unsigned old_vs = 0; old_vs < 4; ++old_vs)
        for (unsigned new_1p = 0; new_1p < 4; ++new_1p)
        for (unsigned new_vs = 0; new_vs < 4; ++new_vs)
        for (unsigned enabled = 1; enabled <= 3; ++enabled) {
            backup = seed_backup;
            eeprom = seed_eeprom;
            backup[0x3343] = static_cast<u8>(0xa0 | old_1p);
            backup[0x3344] = static_cast<u8>(0xb0 | old_vs);
            backup[0x3354] = 0x7b;
            backup[0x3355] = 0x12;
            const u16 crc = crc16_ccitt(std::span(backup).subspan(0x3340, 32));
            backup[0x3302] = static_cast<u8>(crc);
            backup[0x3303] = static_cast<u8>(crc >> 8);
            auto expected_backup = backup;
            std::vector<std::string> selected(options.size());
            if (enabled & 1) selected[fields[0]] = keys[new_1p];
            if (enabled & 2) selected[fields[1]] = keys[new_vs];
            const bool changed_1p = (enabled & 1) && old_1p != new_1p;
            const bool changed_vs = (enabled & 2) && old_vs != new_vs;
            u16 expected_energy = 0x127b;
            if (enabled & 1) expected_backup[0x3343] = static_cast<u8>(0xa0 | new_1p);
            if (enabled & 2) expected_backup[0x3344] = static_cast<u8>(0xb0 | new_vs);
            if (changed_1p) expected_energy = native_energy[0][new_1p];
            if (changed_vs) expected_energy = native_energy[1][new_vs];
            expected_backup[0x3354] = static_cast<u8>(expected_energy);
            expected_backup[0x3355] = static_cast<u8>(expected_energy >> 8);
            const auto result = nvram::apply(game, backup, eeprom, selected);
            expect_game(result == (changed_1p || changed_vs
                            ? nvram::ApplyResult::Changed : nvram::ApplyResult::Unchanged),
                        game, "ENERGY writes occur only when an enabled selector changes");
            expect_game(nvram::valid_layout(game, backup, eeprom), game,
                        "ENERGY callback preserves native backup integrity");
            expected_backup[0x3302] = backup[0x3302];
            expected_backup[0x3303] = backup[0x3303];
            expect_game(backup == expected_backup && eeprom == seed_eeprom, game,
                        "ENERGY writes the complete shared word and preserves all other bytes");
            const auto applied_backup = backup;
            expect_game(nvram::apply(game, backup, eeprom, selected) == nvram::ApplyResult::Unchanged
                            && backup == applied_backup && eeprom == seed_eeprom,
                        game, "ENERGY overrides are idempotent after a selector change");
            ++cases;
        }
    }
    expect(cases == 1536, "Sonic ENERGY covers all selector transitions and partial overrides");
    std::printf("Sonic ENERGY transitions checked: %zu cases\n", cases);
}

int main()
{
    check_sonic_energy_transitions();
    expect(libretro::retroarch_option_label("LINK ID") == "Link ID",
           "RetroArch option labels use title case and preserve ID");
    expect(libretro::retroarch_option_label("VJCOM DIFFICULTY") == "VJCOM Difficulty",
           "RetroArch option labels preserve game acronyms");
    expect(libretro::retroarch_option_label("ENERGY(1P)") == "Energy (1P)",
           "RetroArch option labels separate parenthesized player abbreviations");
    expect(libretro::retroarch_option_label("ENERGY(VS)") == "Energy (VS)",
           "RetroArch option labels separate parenthesized acronyms");
    expect(libretro::retroarch_option_label("VERY HARD") == "Very Hard"
               && libretro::retroarch_option_label("USA") == "USA"
               && libretro::retroarch_option_label("BLUE (No.2)") == "Blue (No.2)",
           "RetroArch value labels use title case while preserving acronyms and punctuation");
    expect(libretro::retroarch_option_label("URL ADDRESS") == "URL Address",
           "RetroArch option labels preserve URL");
    libretro::register_core_options(option_environment);
    expect(option_labels["sm2_nvram_settings"] == "NVRAM Settings (Service Menu)",
           "NVRAM master label matches the Supermodel convention");
    expect(option_labels["sm2_nvram_daytona_link_id"] == "Link ID"
               && option_labels["sm2_nvram_daytona_advertise_sound"] == "Advertise Sound",
           "registered Daytona option labels use RetroArch title case");
    const auto* definitions = libretro::registered_definitions.data();
    const auto find_definition = [definitions](std::string_view key) {
        for (const auto* definition = definitions; definition->key; ++definition)
            if (key == definition->key) return definition;
        return static_cast<const retro_core_option_v2_definition*>(nullptr);
    };
    const auto* profile_type = find_definition("sm2_controller_profile_type");
    const auto* first_input = definitions;
    while (first_input->key && (!first_input->category_key
           || std::string_view(first_input->category_key) != "input")) ++first_input;
    expect(profile_type && first_input == profile_type
               && std::string_view(profile_type->desc) == "Controller Profile Type"
               && std::string_view(profile_type->default_value) == "test_service"
               && std::string_view(profile_type->values[0].label) == "Normal"
               && std::string_view(profile_type->values[1].label) == "Normal + Test/Service",
           "Global controller type is first in Input with approved choices/default");
    expect(profile_type && profile_type[1].key
               && std::string_view(profile_type[1].key) == "sm2_gamepad_rumble",
           "Global rumble control follows the controller type before specialized input groups");
    for (const std::string_view category : {"audio", "input"}) {
        bool seen_game_option = false;
        std::string_view previous_game;
        for (const auto* item = definitions; item->key; ++item) {
            if (!item->category_key || category != item->category_key) continue;
            const std::string_view label(item->desc);
            const size_t separator = label.find(": ");
            if (separator == std::string_view::npos) {
                expect(!seen_game_option, "global options precede game-specific options");
                continue;
            }
            const std::string_view game = label.substr(0, separator);
            expect(previous_game.empty() || previous_game <= game,
                   "game-specific option groups follow displayed game-name order");
            previous_game = game;
            seen_game_option = true;
        }
    }
    const auto adjacent = [find_definition](std::string_view first, std::string_view second) {
        const auto* left = find_definition(first);
        return left && left[1].key && second == left[1].key;
    };
    const auto* method = find_definition("sm2_texture_filter_method");
    expect(method && adjacent("sm2_texture_filter", "sm2_texture_filter_method")
        && std::string_view(method->default_value) == "sm2"
        && std::string_view(method->values[0].label) == "SM2-Emu Shader"
        && std::string_view(method->values[1].label) == "GPU Hardware",
        "Anisotropic method follows filter quality and preserves the shader default");
    for (const char* name : {"sm2", "hardware", "unknown"}) {
        option_values["sm2_texture_filter_method"] = name;
        for (unsigned quality : {2u, 4u, 8u, 16u}) {
            option_values["sm2_texture_filter"] = std::to_string(quality);
            expect(libretro::texture_filter_quality() == (quality | (std::string_view(name) == "hardware" ? 256u : 0u)),
                   "Each anisotropy level retains the selected implementation");
        }
        option_values["sm2_texture_filter"] = "faithful";
        expect(libretro::texture_filter_quality() == 0, "Faithful ignores the anisotropic method");
    }
    option_values.erase("sm2_texture_filter_method");
    option_values.erase("sm2_texture_filter");
    const auto* widescreen = find_definition("sm2_widescreen_mode");
    expect(widescreen && adjacent("sm2_aspect_ratio", "sm2_widescreen_mode")
        && std::string_view(widescreen->default_value) == "stretch"
        && std::string_view(widescreen->values[0].label) == "Disabled"
        && std::string_view(widescreen->values[1].label) == "Expand 3D View Only"
        && !libretro::expand_3d_view(),
        "Widescreen follows Aspect Ratio in the menu and defaults to Disabled");
    option_values["sm2_widescreen_mode"] = "expand_3d";
    expect(libretro::expand_3d_view(), "Expand 3D View reads the frontend selection");
    for (const char* name : {"vf2", "daytona", "indy500", "stcc", "sgt24h"}) {
        rom::GameSpec game;
        game.name = name;
        const bool native = game.name == "indy500" || game.name == "stcc" || game.name == "sgt24h";
        for (const char* aspect : {"auto", "4_3", "16_9"}) {
            option_values["sm2_aspect_ratio"] = aspect;
            expect(libretro::expand_3d_view_for(game, true) == (!native && std::string_view(aspect) != "4_3")
                       && !libretro::expand_3d_view_for(game, false),
                   "Expand accepts Auto/16:9, honors forced 4:3 and preserves native-capable games and Software");
            expect(option_values["sm2_aspect_ratio"] == aspect,
                   "Expand does not rewrite the saved Aspect Ratio");
        }
    }
    option_values.erase("sm2_aspect_ratio");
    option_values.erase("sm2_widescreen_mode");
    expect(adjacent("sm2_renderer", "sm2_software_renderer_threading")
               && adjacent("sm2_software_renderer_threading", "sm2_internal_resolution")
               && adjacent("sm2_internal_resolution", "sm2_upscale_2d")
               && adjacent("sm2_upscale_2d", "sm2_texture_filter"),
           "renderer, software threading and 2D/3D hardware controls follow reviewed order");
    expect(adjacent("sm2_music_volume", "sm2_audio_balance")
               && adjacent("sm2_audio_balance", "sm2_scsp_gain")
               && adjacent("sm2_scsp_gain", "sm2_dsb_gain")
               && adjacent("sm2_dsb_gain", "sm2_multipcm1_gain")
               && adjacent("sm2_multipcm1_gain", "sm2_multipcm2_gain")
               && adjacent("sm2_multipcm2_gain", "sm2_ym3438_gain")
               && adjacent("sm2_ym3438_gain", "sm2_scsp_output_low_pass_filter"),
           "music level leads the balance, numbered gains and SCSP filter");
    expect(adjacent("sm2_hide_shot_flash", "sm2_crosshairs")
               && adjacent("sm2_crosshairs", "sm2_crosshair_style")
               && adjacent("sm2_crosshair_style", "sm2_crosshair_timeout")
               && adjacent("sm2_crosshair_timeout", "sm2_gun_input")
               && adjacent("sm2_gun_input", "sm2_gun_stick_control")
               && adjacent("sm2_gun_stick_control", "sm2_offscreen_reload_shortcut")
               && adjacent("sm2_offscreen_reload_shortcut", "sm2_mouse_edge_offscreen_reload"),
           "lightgun controls retain their approved order");
    expect(libretro::special_analog_options().gun_stick_control == libretro::GunStickControl::Relative,
           "Absent Gun Analog Stick Control preserves Relative");
    option_values["sm2_gun_stick_control"] = "absolute";
    expect(libretro::special_analog_options().gun_stick_control == libretro::GunStickControl::Absolute,
           "Gun Analog Stick Control reads Absolute immediately");
    option_values.erase("sm2_gun_stick_control");
    expect(adjacent("sm2_desert_elevation_control", "sm2_desert_elevation_speed")
               && adjacent("sm2_desert_elevation_speed", "sm2_desert_elevation_axis")
               && adjacent("sm2_four_speed_shifter", "sm2_gear_shift_neutral_time")
               && adjacent("sm2_gear_shift_neutral_time", "sm2_automatic_start_gear")
               && adjacent("sm2_steering_response", "sm2_steering_output_range")
               && adjacent("sm2_steering_output_range", "sm2_accelerator_output_range")
               && adjacent("sm2_accelerator_output_range", "sm2_brake_output_range"),
           "gear, steering, pedal and Desert Tank groups retain their reviewed order");
    expect(libretro::controller_test_service_enabled(), "Absent profile option preserves full default");
    option_values["sm2_controller_profile_type"] = "normal";
    expect(!libretro::controller_test_service_enabled(), "Normal disables Test/Service globally");
    option_values["sm2_controller_profile_type"] = "test_service";
    expect(libretro::controller_test_service_enabled(), "Full profile enables Test/Service globally");
    option_values["sm2_controller_profile_type"] = "unknown";
    expect(libretro::controller_test_service_enabled(), "Unknown profile option uses approved default");
    option_values.erase("sm2_controller_profile_type");
    const auto* relay_gain = find_definition("sm2_power_sled_relay_audio_gain");
    expect(relay_gain && std::string_view(relay_gain->default_value) == "auto"
        && std::string_view(relay_gain->values[0].label) == "Auto"
        && std::string_view(relay_gain->values[1].label) == "Mute"
        && std::string_view(relay_gain->values[1].value) == "0",
        "Relay audio uses shared Auto/Mute gain convention");
    option_values["sm2_power_sled_relay_audio_gain"] = "0";
    expect(libretro::audio_gain("sm2_power_sled_relay_audio_gain") == 0
        && !libretro::audio_gain_automatic("sm2_power_sled_relay_audio_gain"),
        "Relay Mute is explicit zero");
    option_values.erase("sm2_power_sled_relay_audio_gain");
    const auto* top_response = find_definition("sm2_top_skater_curving_response");
    const auto* sled_commands = find_definition("sm2_power_sled_relay_commands");
    expect(sled_commands && std::string_view(sled_commands->category_key) == "system"
               && std::string_view(sled_commands->default_value) == "enabled"
               && libretro::power_sled_relay_commands_enabled(),
           "Experimental Master commands default to Enabled in System");
    option_values["sm2_power_sled_relay_commands"] = "disabled";
    expect(!libretro::power_sled_relay_commands_enabled(), "Master command selector reads Disabled");
    option_values["sm2_power_sled_relay_commands"] = "enabled";
    expect(libretro::power_sled_relay_commands_enabled(), "Master command selector reads Enabled");
    option_values.erase("sm2_power_sled_relay_commands");
    expect(top_response && std::string_view(top_response->default_value) == "progressive"
        && std::string_view(top_response->values[0].label) == "Linear"
        && std::string_view(top_response->values[1].label) == "Progressive (Fine Center)",
        "Top Skater defaults to approved Progressive with the shared response labels");
    expect(libretro::special_analog_options().top_skater_progressive,
           "Top Skater Progressive is effective without a saved preference");
    option_values["sm2_top_skater_curving_response"] = "linear";
    expect(!libretro::special_analog_options().top_skater_progressive,
           "Top Skater Linear is read from frontend settings");
    option_values.erase("sm2_top_skater_curving_response");
    const auto* gunblade_mapping = find_definition("sm2_gunblade_aim_mapping");
    expect(gunblade_mapping
        && std::string_view(gunblade_mapping->desc) == "Gunblade NY: Aim Mapping"
        && std::string_view(gunblade_mapping->default_value) == "upstream"
        && std::string_view(gunblade_mapping->values[0].label) == "Custom (SM2-Emu)"
        && std::string_view(gunblade_mapping->values[1].label) == "Linear (MAME)"
        && adjacent("sm2_gunblade_aim_mapping", "sm2_hotd_prototype_aim_mapping")
        && libretro::special_analog_options().gunblade_upstream,
        "Gunblade offers the established mapping selector and defaults to Custom");
    option_values["sm2_gunblade_aim_mapping"] = "previous";
    expect(!libretro::special_analog_options().gunblade_upstream,
           "Gunblade Linear is read from frontend settings");
    option_values.erase("sm2_gunblade_aim_mapping");
    const auto* flash = find_definition("sm2_hide_shot_flash");
    expect(flash && std::string_view(flash->desc) == "Hide Shot Flash"
        && std::string_view(flash->default_value) == "disabled"
        && std::string_view(flash->values[0].label) == "Disabled"
        && std::string_view(flash->values[1].label) == "Enabled",
        "Hide Shot Flash uses the shared label and disabled default");
    for (const char* game : {"vf2", "vcop", "vcop2", "hotd", "von", ""}) {
        libretro::set_option_game(game);
        expect(option_visibility["sm2_hide_shot_flash"],
               "Hide Shot Flash stays visible for every game and without content");
    }
    option_values["sm2_hide_shot_flash"] = "enabled";
    expect(libretro::hide_shot_flash_enabled(), "flash option enabled takes effect");
    option_values["sm2_hide_shot_flash"] = "disabled";
    expect(!libretro::hide_shot_flash_enabled(), "flash option disabled takes effect");
    option_values.erase("sm2_hide_shot_flash");
    const auto* difficulty = find_definition("sm2_nvram_daytona_difficulty");
    for (size_t source = 0; source < libretro::audio_source_keys.size(); ++source) {
        const auto* gain = find_definition(libretro::audio_source_keys[source]);
        expect(gain && std::string_view(gain->default_value) == "auto"
                   && std::string_view(gain->values[0].value) == "auto"
                   && std::string_view(gain->values[0].label) == "Auto"
                   && std::string_view(gain->values[1].value) == "0"
                   && std::string_view(gain->values[1].label) == "Mute"
                   && !gain->values[12].value,
               "every source Gain defaults to Auto, then Mute and ten numeric steps");
        for (unsigned step = 1; gain && step <= 10; ++step) {
            const std::string raw = std::to_string(step * 10);
            expect(gain->values[step + 1].value
                       && std::string_view(gain->values[step + 1].value) == raw
                       && std::string_view(gain->values[step + 1].label) == raw + "%",
                   "source Gain choices match TGPulse in order and saved values");
        }
        for (const auto& [raw, expected] : std::vector<std::pair<std::string, unsigned>>{
                 {"auto",100}, {"0",0}, {"Mute",0}, {"mute",0}, {"10",10},
                 {"100",100}, {"150",150}, {"200",200}, {"invalid",100}}) {
            option_values[libretro::audio_source_keys[source]] = raw;
            expect(libretro::audio_source_gain(source) == expected,
                   "Gain Auto and saved legacy values preserve the reference mix");
            if (raw != "invalid")
                expect(libretro::audio_source_gain_automatic(source) == (raw == "auto"),
                       "Gain Auto remains distinct from manual 100 percent and Mute");
        }
        option_values.erase(libretro::audio_source_keys[source]);
    }
    expect(option_labels["sm2_multipcm1_gain"] == "MultiPCM 1 Gain"
               && option_labels["sm2_multipcm2_gain"] == "MultiPCM 2 Gain"
               && option_labels["sm2_dsb_gain"] == "DSB (MPEG) Gain"
               && option_labels["sm2_ym3438_gain"] == "FM (YM3438) Gain",
           "source Gain labels use the shared convention without an Absolute suffix");
    option_values["sm2_multipcm1_gain"] = "150";
    libretro::register_core_options(option_environment);
    const auto selected_gain = std::find_if(libretro::compatible_definitions.begin(),
        libretro::compatible_definitions.end(), [](const auto& gain) {
            return gain.key && std::string_view(gain.key) == "sm2_multipcm1_gain";
        });
    expect(selected_gain != libretro::compatible_definitions.end()
               && std::string_view(selected_gain->values[12].value) == "150"
               && !selected_gain->values[13].value,
           "only an active saved legacy Gain is retained by registration");
    option_values.erase("sm2_multipcm1_gain");
    libretro::register_core_options(option_environment);
    const auto* cabinet = find_definition("sm2_nvram_daytona_cabinet");
    const auto* manxtt_cabinet = find_definition("sm2_nvram_manxtt_cabinet_type");
    const auto* sfight_automatic = find_definition("sm2_nvram_sfight_automatic");
    const auto* stcc_cabinet = find_definition("sm2_nvram_stcc_cabinet_type");
    const auto* sgt24h_io_type = find_definition("sm2_nvram_sgt24h_io_type");
    const auto* steering_response = find_definition("sm2_steering_response");
    const auto* steering_range = find_definition("sm2_steering_output_range");
    const auto* accelerator_range = find_definition("sm2_accelerator_output_range");
    const auto* brake_range = find_definition("sm2_brake_output_range");
    const auto* gamepad_rumble = find_definition("sm2_gamepad_rumble");
    const auto* audio_balance = find_definition("sm2_audio_balance");
    const auto* music_volume = find_definition("sm2_music_volume");
    const auto* i960_rounding = find_definition("sm2_i960_round_nearest_even");
    expect(sfight_automatic && std::string_view(sfight_automatic->default_value) == "off",
           "Sonic the Fighters preserves its native Automatic Off default");
    const auto* crosshairs = find_definition("sm2_crosshairs");
    const auto* style = find_definition("sm2_crosshair_style");
    const auto* timeout = find_definition("sm2_crosshair_timeout");
    expect(style && std::string_view(style->default_value) == "sm2"
           && std::string_view(style->values[0].value) == "auto"
           && std::string_view(style->values[1].label) == "SM2-Emu"
           && std::string_view(style->values[3].value) == "custom",
           "Crosshair styles add Auto/Custom while preserving saved values and the default");
    expect(timeout && std::string_view(timeout->default_value) == "disabled"
           && std::string_view(timeout->values[3].value) == "3"
           && std::string_view(timeout->values[12].value) == "60",
           "Crosshair inactivity is optional with a configurable 1-60 second timeout");

    const auto* mouse_edge_reload =
        find_definition("sm2_mouse_edge_offscreen_reload");
    const auto* linked_cabinets = find_definition("sm2_linked_cabinets_daytona");
    const auto* stcc_linked_cabinets = find_definition("sm2_linked_cabinets_stcc");
    const auto* rally_linked_cabinets = find_definition("sm2_linked_cabinets_srallyc");
    const auto* indy_linked_cabinets = find_definition("sm2_linked_cabinets_indy500");
    const auto* motor_linked_cabinets = find_definition("sm2_linked_cabinets_motoraid");
    const auto* sgt24h_linked_cabinets = find_definition("sm2_linked_cabinets_sgt24h");
    const auto* overrev_linked_cabinets = find_definition("sm2_linked_cabinets_overrev");
    const auto* manxtt_linked_cabinets = find_definition("sm2_linked_cabinets_manxtt");
    const auto* von_linked_cabinets = find_definition("sm2_linked_cabinets_von");
    const auto* vonr_linked_cabinets = find_definition("sm2_linked_cabinets_vonr");
    const auto* nvram_settings = find_definition("sm2_nvram_settings");
    const auto* overrev_hardware = find_definition("sm2_nvram_overrev_hardware_type");
    expect(overrev_hardware
               && std::string_view(overrev_hardware->default_value) == "sega_stcc"
               && std::string_view(overrev_hardware->values[3].label) == "Sega Stcc (Default)",
           "Over Rev registered Hardware Type defaults to SEGA STCC");
    expect(difficulty && std::string_view(difficulty->values[0].label) == "Normal (Default)"
               && std::string_view(difficulty->values[1].label) == "Hard",
           "registered NVRAM values use RetroArch title case without changing keys");
    expect(cabinet && std::string_view(cabinet->default_value) == "deluxe"
               && std::string_view(cabinet->values[2].label) == "Deluxe (Default)",
           "Daytona Cabinet core option defaults to Deluxe");
    expect(manxtt_cabinet && std::string_view(manxtt_cabinet->default_value) == "twin"
               && std::string_view(manxtt_cabinet->values[1].label) == "Twin (Default)",
           "Manx TT Cabinet Type core option defaults to Twin");
    expect(stcc_cabinet && std::string_view(stcc_cabinet->values[1].value) == "delux"
               && std::string_view(stcc_cabinet->values[1].label) == "Deluxe",
           "STCC displays Deluxe without changing its native NVRAM key");
    expect(sgt24h_io_type && std::string_view(sgt24h_io_type->desc) == "I/O Type"
               && std::string_view(sgt24h_io_type->default_value) == "b"
               && std::string_view(sgt24h_io_type->values[1].label) == "B (Default)",
           "Super GT 24h I/O Type core option defaults to B");
    expect(steering_response && std::string_view(steering_response->default_value) == "linear"
               && std::string_view(steering_response->values[1].label)
                    == "Progressive (Fine Center)"
               && std::string_view(steering_response->values[2].label)
                    == "FBNeo Logarithmic (Fine Center)",
           "Driving Steering Response matches the Supermodel convention");
    expect(steering_range && accelerator_range && brake_range
               && std::string_view(steering_range->default_value) == "100"
               && std::string_view(accelerator_range->default_value) == "100"
               && std::string_view(brake_range->default_value) == "100"
               && std::string_view(steering_range->values[0].label) == "50%"
               && std::string_view(steering_range->values[2].label) == "63% (30-80-D0)"
               && std::string_view(steering_range->values[11].label) == "150%"
               && std::string_view(accelerator_range->values[3].label) == "75.3% (00-C0)"
               && std::string_view(brake_range->values[3].label) == "75.3% (00-C0)",
           "Driving analog ranges expose the Supermodel calibration presets");
    expect(gamepad_rumble
               && std::string_view(gamepad_rumble->desc) == "Gamepad Rumble"
               && std::string_view(gamepad_rumble->default_value) == "enabled",
           "Gamepad rumble is enabled by default");
    expect(!i960_rounding, "i960 rounding is native CPU behavior, with no Core Option");
    const auto* automatic_start_gear = find_definition("sm2_automatic_start_gear");
    expect(automatic_start_gear
               && std::string_view(automatic_start_gear->desc)
                    == "Automatic Start Gear (Restart Required)"
               && std::string_view(automatic_start_gear->default_value) == "enabled"
               && std::string_view(automatic_start_gear->values[0].label) == "Enabled"
               && std::string_view(automatic_start_gear->values[1].label) == "Disabled",
           "Automatic Start Gear exposes the upstream rolling-start behaviour");
    const auto* neutral_time = find_definition("sm2_gear_shift_neutral_time");
    expect(neutral_time && std::string_view(neutral_time->default_value) == "100"
        && std::string_view(neutral_time->category_key) == "input"
        && std::string_view(neutral_time->values[0].value) == "0"
        && std::string_view(neutral_time->values[50].value) == "500"
        && neutral_time->values[51].value == nullptr,
        "Gear neutral interval exposes upstream 0-500 ms, 10 ms steps, default 100");
    expect(libretro::gear_shift_neutral_ms() == 100, "Absent neutral interval uses upstream default");
    for (unsigned value = 0; value <= 500; value += 10) {
        option_values["sm2_gear_shift_neutral_time"] = std::to_string(value);
        expect(libretro::gear_shift_neutral_ms() == value, "Neutral interval parses registered values");
    }
    for (const char* value : {"bad", "-10", "501", "100ms", "", "9999999999999999999999", "105"}) {
        option_values["sm2_gear_shift_neutral_time"] = value;
        expect(libretro::gear_shift_neutral_ms() == 100, "Invalid neutral interval uses default");
    }
    option_values.erase("sm2_gear_shift_neutral_time");
    expect(libretro::audio_balance_enabled(), "Enhanced Audio Balance is enabled by default");
    expect(audio_balance
               && std::string_view(audio_balance->desc) == "Enhanced Audio Balance"
               && std::string_view(audio_balance->default_value) == "enabled"
               && std::string_view(audio_balance->category_key) == "audio",
           "upstream audio balance is enabled globally by default in Audio");
    const auto* low_pass = find_definition("sm2_scsp_output_low_pass_filter");
    expect(low_pass && std::string_view(low_pass->desc) == "SCSP Output Low-Pass Filter"
               && std::string_view(low_pass->category_key) == "audio"
               && std::string_view(low_pass->default_value) == "enabled"
               && std::string_view(low_pass->values[0].label) == "Disabled"
               && std::string_view(low_pass->values[1].label) == "Enabled"
               && !low_pass->values[2].value,
           "SCSP low-pass has exactly two choices and defaults to enabled");
    expect(libretro::scsp_output_low_pass_enabled(), "SCSP filter defaults to enabled");
    option_values["sm2_scsp_output_low_pass_filter"] = "enabled";
    expect(libretro::scsp_output_low_pass_enabled(), "SCSP filter reads enabled");
    option_values["sm2_scsp_output_low_pass_filter"] = "disabled";
    expect(!libretro::scsp_output_low_pass_enabled(), "SCSP filter respects saved disabled");
    option_values.erase("sm2_scsp_output_low_pass_filter");
    expect(music_volume
               && std::string_view(music_volume->desc) == "Music Volume"
               && std::string_view(music_volume->default_value) == "100"
               && std::string_view(music_volume->category_key) == "audio"
               && std::string_view(music_volume->values[0].label) == "0%"
               && std::string_view(music_volume->values[10].label) == "100%"
               && std::string_view(music_volume->values[20].label) == "200%",
           "DSB music volume matches the Supermodel range and default");
    expect(crosshairs && std::string_view(crosshairs->default_value) == "auto"
               && std::string_view(crosshairs->values[0].label) == "Automatic",
           "crosshair option uses one game-aware Automatic default");
    expect(mouse_edge_reload
               && std::string_view(mouse_edge_reload->desc)
                    == "Mouse Edge Off-Screen Reload"
               && std::string_view(mouse_edge_reload->default_value) == "disabled",
           "Mouse edge reload remains an optional fallback disabled by default");
    expect(linked_cabinets && stcc_linked_cabinets && rally_linked_cabinets
               && indy_linked_cabinets
               && motor_linked_cabinets && sgt24h_linked_cabinets
               && overrev_linked_cabinets && manxtt_linked_cabinets
               && von_linked_cabinets && vonr_linked_cabinets
               && nvram_settings
               && linked_cabinets < stcc_linked_cabinets
               && stcc_linked_cabinets < rally_linked_cabinets
               && rally_linked_cabinets < indy_linked_cabinets
               && indy_linked_cabinets < motor_linked_cabinets
               && motor_linked_cabinets < nvram_settings
               && std::string_view(linked_cabinets->default_value) == "-1"
               && std::string_view(linked_cabinets->values[0].value) == "-1"
               && std::string_view(linked_cabinets->values[0].label) == "1 Cabinet / Disabled"
               && std::string_view(linked_cabinets->values[1].value) == "2"
               && std::string_view(linked_cabinets->values[1].label) == "2 Cabinets"
               && std::string_view(linked_cabinets->values[7].value) == "8"
               && std::string_view(linked_cabinets->values[7].label) == "8 Cabinets"
               && std::string_view(indy_linked_cabinets->values[7].label) == "8 Cabinets"
               && std::string_view(stcc_linked_cabinets->values[8].label) == "9 Cabinets"
               && std::string_view(rally_linked_cabinets->values[4].label) == "5 Cabinets"
               && rally_linked_cabinets->values[5].value == nullptr
               && std::string_view(motor_linked_cabinets->values[4].label) == "5 Cabinets"
               && motor_linked_cabinets->values[5].value == nullptr
               && std::string_view(sgt24h_linked_cabinets->values[3].label) == "4 Cabinets"
               && sgt24h_linked_cabinets->values[4].value == nullptr
               && std::string_view(overrev_linked_cabinets->values[3].label) == "4 Cabinets"
               && overrev_linked_cabinets->values[4].value == nullptr
               && std::string_view(manxtt_linked_cabinets->values[2].label) == "3 Cabinets"
               && manxtt_linked_cabinets->values[3].value == nullptr
               && std::string_view(von_linked_cabinets->values[2].label) == "3 Cabinets"
               && von_linked_cabinets->values[3].value == nullptr
               && std::string_view(vonr_linked_cabinets->values[1].label) == "3 Cabinets"
               && vonr_linked_cabinets->values[2].value == nullptr,
           "Linked Cabinets precedes NVRAM Settings and applies each game's cabinet limit");
    for (const auto& game : libretro::linked_cabinet_games) {
        const std::string key = "sm2_linked_cabinets_" + std::string(game.name);
        expect_game(option_infos[key] == libretro::linked_cabinets_help, game.name,
                    "Linked Cabinets uses the same help text for every supported game");
    }
    option_values["sm2_linked_cabinets_daytona"] = "2";
    expect(libretro::linked_cabinets("daytona") == 2,
           "Linked Cabinets reads the validated two-cabinet value");
    option_values["sm2_linked_cabinets_daytona"] = "8";
    expect(libretro::linked_cabinets("daytona") == 8,
           "Linked Cabinets reads the eight-cabinet value");
    expect(libretro::linked_cabinets("daytona93") == 1,
           "Daytona 1993 stays excluded because its menu has no link settings");
    option_values["sm2_linked_cabinets_daytona93"] = "4";
    expect(libretro::linked_cabinets("daytona93") == 1,
           "A stale Daytona 1993 option cannot enable linked cabinets");
    option_values["sm2_linked_cabinets_stcc"] = "9";
    expect(libretro::linked_cabinets("stcc") == 9,
           "STCC accepts eight cars plus its Relay cabinet");
    expect(libretro::linked_cabinets("stcca") == 1,
           "STCC clone values remain independent from the parent");
    option_values["sm2_linked_cabinets_srallycc"] = "5";
    expect(libretro::linked_cabinets("srallycc") == 5,
           "Sega Rally revision C accepts four cars plus its Relay cabinet");
    expect(libretro::linked_cabinets("srallycdx") == 1
               && libretro::linked_cabinets("srallycdxa") == 1,
           "Sega Rally Deluxe sets stay excluded from linked play");
    option_values["sm2_linked_cabinets_indy500to"] = "8";
    expect(libretro::linked_cabinets("indy500to") == 8,
           "Indy 500 clone accepts the family's eight-cabinet limit");
    option_values["sm2_linked_cabinets_motoraid"] = "4";
    expect(libretro::linked_cabinets("motoraid") == 4,
           "Motor Raid accepts four linked cabinets");
    option_values["sm2_linked_cabinets_motoraid"] = "6";
    expect(libretro::linked_cabinets("motoraid") == 1,
           "Motor Raid rejects a cabinet count above its hardware limit");
    option_values["sm2_linked_cabinets_sgt24h"] = "4";
    expect(libretro::linked_cabinets("sgt24h") == 4,
           "Super GT 24h accepts its four-cabinet limit");
    option_values["sm2_linked_cabinets_overrevba"] = "4";
    expect(libretro::linked_cabinets("overrevba") == 4,
           "Over Rev Revision A accepts its four-cabinet limit");
    option_values["sm2_linked_cabinets_manxttc"] = "3";
    expect(libretro::linked_cabinets("manxttc") == 3,
           "Manx TT Revision C accepts Master, Slave and Relay");
    expect(libretro::linked_cabinets("manxttdx") == 1,
           "Manx TT Deluxe stays excluded because its menu has no Link Type");
    option_values["sm2_linked_cabinets_von"] = "3";
    option_values["sm2_linked_cabinets_vonr"] = "3";
    expect(libretro::linked_cabinets("von") == 3
               && libretro::linked_cabinets("vonr") == 3,
           "Virtual On Twin and dedicated Relay programs share a three-participant limit");
    option_values["sm2_linked_cabinets_vonr"] = "2";
    expect(libretro::linked_cabinets("vonr") == 1,
           "Virtual On Relay rejects a session without both Twin participants");
    for (const auto game : {"powsledm", "powsled", "powsledr"}) {
        const std::string key = "sm2_linked_cabinets_" + std::string(game);
        const auto* definition = find_definition(key.c_str());
        expect(definition && std::string_view(definition->values[1].value) == "2"
                   && std::string_view(definition->values[4].value) == "5"
                   && definition->values[5].value == nullptr,
               "Power Sled registers two through five cabinets");
        for (const auto* value : {"2", "3", "4", "5"}) {
            option_values[key] = value;
            expect(libretro::linked_cabinets(game) == static_cast<unsigned>(value[0] - '0'),
                   "Power Sled accepts every registered cabinet total");
        }
        for (const auto* value : {"1", "6", "2junk"}) {
            option_values[key] = value;
            expect(libretro::linked_cabinets(game) == 1,
                   "Power Sled rejects invalid cabinet totals");
        }
        option_values.erase(key);
    }
    expect(libretro::linked_cabinet_network_family("von") == "von"
               && libretro::linked_cabinet_network_family("vonj") == "von"
               && libretro::linked_cabinet_network_family("vonu") == "von"
               && libretro::linked_cabinet_network_family("vonr") == "von"
               && libretro::linked_cabinet_network_family("daytona") == "daytona",
           "Virtual On programs use one compatible Netpacket family");
    expect(libretro::linked_cabinets("vf2") == 1,
           "Linked Cabinets does not leak into an unrelated game");
    option_values["sm2_linked_cabinets_daytona"] = "enabled";
    expect(libretro::linked_cabinets("daytona") == 1,
           "Linked Cabinets rejects the obsolete Enabled value");
    option_values.erase("sm2_linked_cabinets_daytona");
    option_values.erase("sm2_linked_cabinets_daytona93");
    option_values.erase("sm2_linked_cabinets_stcc");
    option_values.erase("sm2_linked_cabinets_srallycc");
    option_values.erase("sm2_linked_cabinets_indy500to");
    option_values.erase("sm2_linked_cabinets_motoraid");
    option_values.erase("sm2_linked_cabinets_sgt24h");
    option_values.erase("sm2_linked_cabinets_overrevba");
    option_values.erase("sm2_linked_cabinets_manxttc");
    option_values.erase("sm2_linked_cabinets_von");
    option_values.erase("sm2_linked_cabinets_vonr");
#if defined(SM2_LIBRETRO_VULKAN) || defined(SM2_LIBRETRO_OPENGL)
    const auto* texture_filter = find_definition("sm2_texture_filter");
    const auto* upscale_2d = find_definition("sm2_upscale_2d");
    expect(texture_filter && std::string_view(texture_filter->desc) == "3D Texture Filtering"
               && std::string_view(texture_filter->default_value) == "faithful"
               && std::string_view(texture_filter->values[1].label) == "Anisotropic 2x"
               && std::string_view(texture_filter->values[4].label) == "Anisotropic 16x",
           "3D texture filter exposes the upstream quality levels with a faithful default");
    expect(upscale_2d && std::string_view(upscale_2d->desc) == "2D Layer Upscaling Filter"
               && std::string_view(upscale_2d->default_value) == "faithful"
               && std::string_view(upscale_2d->values[1].label) == "xBR"
               && std::string_view(upscale_2d->values[2].label) == "ScaleFX",
           "2D layer upscaling exposes the upstream filters with a faithful default");
#endif
    option_values = {
        {"sm2_steering_response", "fbneo"},
        {"sm2_steering_output_range", "140"},
        {"sm2_accelerator_output_range", "75.3"},
        {"sm2_brake_output_range", "80"},
        {"sm2_gamepad_rumble", "disabled"},
        {"sm2_audio_balance", "disabled"},
        {"sm2_music_volume", "170"},
    };
    const auto driving_options = libretro::driving_analog_options();
    expect(driving_options.steering_response == libretro::SteeringResponse::FBNeoLogarithmic
               && driving_options.steering_output_range == 140
               && driving_options.accelerator_output_range_per_mille == 753
               && driving_options.brake_output_range_per_mille == 800,
           "Driving analog options read the frontend values independently");
    expect(!libretro::gamepad_rumble_enabled(),
           "gamepad rumble switch reads the frontend value");
    expect(!libretro::audio_balance_enabled(),
           "per-game audio balance switch reads the frontend value");
    expect(libretro::music_volume_percent() == 170,
           "music volume reads the frontend value");
    option_values["sm2_music_volume"] = "999";
    expect(libretro::music_volume_percent() == 200,
           "music volume clamps invalid high values");
    option_values["sm2_texture_filter"] = "8";
    option_values["sm2_upscale_2d"] = "scalefx";
    expect(libretro::texture_filter_quality() == 8 && libretro::upscale_2d_mode() == 2,
           "renderer enhancement options read the selected frontend values");
    option_values["sm2_texture_filter"] = "invalid";
    option_values["sm2_upscale_2d"] = "invalid";
    expect(libretro::texture_filter_quality() == 0 && libretro::upscale_2d_mode() == 0,
           "invalid renderer enhancement values fall back to faithful rendering");
    option_values.clear();
    expect(option_infos["sm2_nvram_daytona_link_id"].find("LINK ID") == std::string::npos
               && option_infos["sm2_nvram_daytona_link_id"].find("daytona's") == std::string::npos,
           "registered option descriptions use frontend-facing text");
    option_visibility.clear();
    libretro::set_option_game("daytona");
    for (const char* game : {"powsled", "powsledm", "powsledr"}) {
        const auto options = libretro::nvram::options_for_game(game);
        expect(options.size() == 7u, "Power Sled exposes only reviewed fields");
        expect(libretro::nvram::catalog_for_game(game, "powsled") == game,
               "Power Sled variants use their own option catalog");
        std::array<u8, libretro::kBackupRamSize> backup{};
        std::array<u8, libretro::kEepromSize> eeprom{};
        expect(libretro::initial_nvram::seed(game, backup, eeprom) ==
               libretro::initial_nvram::SeedResult::Loaded, "Power Sled independent template decodes");
        constexpr std::array<u8, 8> calibrated_endpoints = {
            0xff, 0x00, 0xff, 0x00, 0xff, 0x00, 0xff, 0x00};
        for (const size_t base : {0u, 0x100u, 0x200u})
            expect(std::equal(calibrated_endpoints.begin(), calibrated_endpoints.end(),
                              backup.begin() + base),
                   "Power Sled initial images contain approved calibration in all native copies");
        const auto original = backup;
        const auto original_eeprom = eeprom;
        for (const auto& option : options) {
            expect(option.value_count < RETRO_NUM_CORE_OPTION_VALUES_MAX,
                   "Power Sled numeric list fits the Libretro option limit");
            const std::string key = "sm2_nvram_" + std::string(game) + "_" + option.suffix;
            const auto* definition = find_definition(key);
            expect(definition && std::string_view(definition->desc) ==
                   libretro::retroarch_option_label(option.label), "Power Sled uses shared frontend labels");
            expect(definition && definition->values[option.value_count - 1].value
                   && !definition->values[option.value_count].value,
                   "Power Sled frontend numeric ranges are not truncated");
        }
        for (size_t index = 0; index < options.size(); ++index) {
            for (size_t value = 0; value < options[index].value_count; ++value) {
                backup = original; eeprom = original_eeprom;
                std::vector<std::string> selected(options.size());
                selected[index] = options[index].values[value].key;
                const auto result = libretro::nvram::apply(game, backup, eeprom, selected);
                expect(result == libretro::nvram::ApplyResult::Changed ||
                       result == libretro::nvram::ApplyResult::Unchanged, "Every Power Sled value applies");
                for (size_t byte = 0; byte < backup.size(); ++byte) {
                    const auto& option = options[index];
                    const auto patch = std::find_if(option.patches, option.patches + option.patch_count,
                        [byte](const auto& p) { return p.offset == byte; });
                    const u8 wanted = patch == option.patches + option.patch_count ? original[byte]
                        : option.values[value].desired[patch - option.patches];
                    expect(backup[byte] == wanted, "Power Sled writes only the selected field in three copies");
                }
                expect(eeprom == original_eeprom, "Power Sled preserves EEPROM and calibration bytes");
                expect(libretro::nvram::apply(game, backup, eeprom, selected) ==
                       libretro::nvram::ApplyResult::Unchanged, "Power Sled writes are idempotent");
            }
        }
        std::vector<std::string> selected(options.size());
        selected.back() = "45.0";
        for (unsigned invalid = 0; invalid < 3; ++invalid) {
            backup = original;
            if (invalid == 0) backup[0x100] ^= 1;
            else backup.fill(invalid == 1 ? 0xff : 0);
            const auto before = backup;
            expect(libretro::nvram::apply(game, backup, eeprom, selected) ==
                   libretro::nvram::ApplyResult::LayoutNotReady && backup == before,
                   "Power Sled leaves discordant or blank layouts to native recovery");
        }
        libretro::set_option_game(game, game);
        expect(option_visibility["sm2_nvram_" + std::string(game) + "_checkpoint_0"],
               "Power Sled NVRAM options are visible for the loaded program");
        expect(!option_visibility["sm2_nvram_daytona_link_id"],
               "Power Sled retains per-game NVRAM visibility");
    }
    libretro::set_option_game("daytona");
    size_t visible_daytona = 0;
    size_t visible_other_games = 0;
    for (const auto& [key, visible] : option_visibility) {
        if (!visible || key == "sm2_nvram_settings") continue;
        if (key.starts_with("sm2_nvram_daytona_")) ++visible_daytona;
        else if (key.starts_with("sm2_nvram_")) ++visible_other_games;
    }
    expect(visible_daytona == libretro::nvram::options_for_game("daytona").size() && visible_other_games == 0,
           "only the loaded game's NVRAM option group is visible");
    for (const auto* definition = definitions; definition->key; ++definition) {
        const std::string_view key = definition->key;
        if (key != "sm2_nvram_settings" && !key.starts_with("sm2_nvram_")
            && !key.starts_with("sm2_linked_cabinets_")
            && !key.starts_with("sm2_automatic_network_")
            && !key.starts_with("sm2_power_sled_")
            && std::find_if(libretro::audio_source_keys.begin(),
                libretro::audio_source_keys.end(), [&](const char* source) {
                    return key == source;
                }) == libretro::audio_source_keys.end())
            expect(option_visibility[definition->key],
                   "all non-NVRAM options remain visible for Daytona");
    }
    libretro::set_audio_sources({false, false, true, true, true});
    expect(!option_visibility["sm2_scsp_gain"] && !option_visibility["sm2_dsb_gain"]
               && option_visibility["sm2_multipcm1_gain"]
               && option_visibility["sm2_multipcm2_gain"]
               && option_visibility["sm2_ym3438_gain"],
           "Model 1 board exposes only its three sound chips");
    libretro::set_audio_sources({true, true, false, false, false});
    expect(option_visibility["sm2_scsp_gain"] && option_visibility["sm2_dsb_gain"]
               && !option_visibility["sm2_multipcm1_gain"]
               && !option_visibility["sm2_multipcm2_gain"]
               && !option_visibility["sm2_ym3438_gain"],
           "Model 2 with DSB exposes only the two present sources");
    expect(option_visibility["sm2_linked_cabinets_daytona"],
           "Linked Cabinets is visible for the supported Daytona family");
    option_values["sm2_nvram_settings"] = "disabled";
    libretro::update_option_visibility();
    expect(option_visibility["sm2_automatic_network_daytona"],
           "ANRS remains visible with NVRAM Settings disabled");
    option_values["sm2_nvram_settings"] = "enabled";
    libretro::update_option_visibility();
    expect(option_visibility["sm2_automatic_network_daytona"]
               && !option_visibility["sm2_automatic_network_stcc"],
           "Automatic Network Settings is visible only for the loaded set");
    option_values.erase("sm2_nvram_settings");
    option_visibility.clear();
    libretro::set_option_game("von", "vonr");
    expect(option_visibility["sm2_linked_cabinets_vonr"]
               && !option_visibility["sm2_linked_cabinets_von"],
           "Virtual On Relay exposes only its own Linked Cabinets option");
    option_values["sm2_nvram_settings"] = "disabled";
    std::set<std::string> nvram_games;
    for (const auto& option : libretro::nvram::all_options())
        nvram_games.emplace(option.game);
    for (const auto& game : nvram_games) {
        option_visibility.clear();
        libretro::set_option_game(game);
        for (const auto* definition = definitions; definition->key; ++definition) {
            const std::string_view key = definition->key;
            if (key.starts_with("sm2_nvram_") && key != "sm2_nvram_settings")
                expect_game(!option_visibility[definition->key], game,
                            "NVRAM child option is hidden when NVRAM Settings is disabled");
        }
        expect_game(option_visibility["sm2_scsp_output_low_pass_filter"], game,
                    "SCSP output filter stays visible for every game");
        expect_game(option_visibility["sm2_manxtt_cabinet_audio"], game,
                    "Manx TT Cabinet Audio stays visible for every game");
        for (const auto key : {"sm2_power_sled_relay_commands", "sm2_power_sled_relay_audio",
                               "sm2_power_sled_standalone", "sm2_power_sled_ai_finish_speed_fix"})
            expect_game(option_visibility[key] == (game == "powsledm"
                            || (game == "powsledr" && std::string_view(key) == "sm2_power_sled_standalone")), game,
                        "Power Sled Master shows all System switches, Relay only Standalone, Slave none");
        expect_game(option_visibility["sm2_power_sled_relay_audio_gain"], game,
                    "Relay gain follows the default visible/no-op Audio convention");
        for (const auto& linked_game : libretro::linked_cabinet_games) {
            const std::string key = "sm2_linked_cabinets_" + std::string(linked_game.name);
            expect_game(option_visibility[key] == (game == linked_game.name), game,
                        "only the loaded game's Linked Cabinets option is visible");
        }
    }
    option_values.clear();
    libretro::set_option_game("daytona");
    for (const auto& game : libretro::linked_cabinet_games) {
        option_visibility.clear();
        libretro::set_option_game(std::string(game.nvram_game), std::string(game.name));
        for (const auto& linked_game : libretro::linked_cabinet_games) {
            const std::string key = "sm2_linked_cabinets_" + std::string(linked_game.name);
            expect_game(option_visibility[key] == (game.name == linked_game.name), game.name,
                        "parent and clones expose only their own networking option");
        }
    }
    option_visibility.clear();
    libretro::set_option_game("daytona");
    {
        const auto options = libretro::nvram::all_options();
        std::set<std::string> keys;
        expect(options.size() == 340, "reviewed NVRAM option catalog has 340 entries");
        for (const auto& option : options) {
            const std::string key = std::string(option.game) + ":" + option.suffix;
            expect(keys.insert(key).second, "NVRAM option keys are unique");
            const auto default_value = std::find_if(option.values, option.values + option.value_count,
                [&](const auto& value) { return std::string_view(value.key) == option.default_value; });
            expect(default_value != option.values + option.value_count,
                   "every NVRAM option default belongs to its value list");
            const std::string_view suffix = option.suffix;
            if (suffix == "country" || suffix == "nation") {
                const auto export_value = std::find_if(
                    option.values, option.values + option.value_count,
                    [](const auto& value) {
                        const std::string_view key = value.key;
                        return key == "export" || key == "exp";
                    });
                const auto europe_value = std::find_if(
                    option.values, option.values + option.value_count,
                    [](const auto& value) {
                        const std::string_view key = value.key;
                        return key == "europe" || key == "eur";
                    });
                const std::string_view expected = export_value != option.values + option.value_count
                    ? std::string_view(export_value->key)
                    : europe_value != option.values + option.value_count
                        ? std::string_view(europe_value->key) : std::string_view("usa");
                expect(std::string_view(option.default_value) == expected
                           || (expected == "usa" && std::string_view(option.default_value) == "u_s_a"),
                       "Country/Nation follows Export, Europe, USA priority");
            }
        }
        expect(libretro::nvram::options_for_game("airwlkrs").size() == 4,
               "Air Walkers exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("von").size() == 8,
               "Virtual On exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("sgt24h").size() == 8,
               "Super GT 24h exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("gunblade").size() == 5,
               "Gunblade NY exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("bel").size() == 3,
               "Behind Enemy Lines exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("hpyagu98").size() == 4,
               "Hanguk Pro Yagu 98 exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("pltkids").size() == 3,
               "Pilot Kids exposes the reviewed option set");
        expect(libretro::nvram::options_for_game("sfight").size() == 12,
               "Sonic the Fighters exposes its dedicated reviewed option set");
        expect(libretro::nvram::options_for_game("daytona93").size() == 4,
               "Daytona USA '93 exposes its reduced Game System menu");
        expect(libretro::nvram::options_for_game("daytonas").size() == 9,
               "Daytona USA Saturn advertisement exposes Promote Saturn");
        expect(libretro::nvram::options_for_game("stccb").size() == 9,
               "STCC revision B exposes its clone-specific Country layout");
        expect(libretro::nvram::options_for_game("stcca").size() == 8,
               "STCC revision A omits Default View from the parent option set");
        expect(libretro::nvram::options_for_game("stcco").size() == 8,
               "STCC older revision omits Default View from the parent option set");
        expect(libretro::nvram::options_for_game("dyndeka2").size() == 3
                   && libretro::nvram::options_for_game("dyndeka2b").size() == 3,
               "Dynamite Deka 2 revisions expose the three reviewed editable settings");
        const auto manxttdx_options = libretro::nvram::options_for_game("manxttdx");
        static constexpr std::string_view manxttdx_order[] = {
            "advertise_sound", "country", "bike_color", "race_mode",
            "laxey_game_difficulty", "tt_game_difficulty",
        };
        expect(manxttdx_options.size() == std::size(manxttdx_order)
                   && std::equal(manxttdx_options.begin(), manxttdx_options.end(),
                                 std::begin(manxttdx_order), std::end(manxttdx_order),
                                 [](const auto& option, const auto suffix) {
                                     return std::string_view(option.suffix) == suffix;
                                 }),
               "Manx TT DX exposes only its reviewed editable Game Assignments");
        const auto motoraiddx_options = libretro::nvram::options_for_game("motoraiddx");
        expect(motoraiddx_options.size() == 8,
               "Motor Raid Deluxe omits read-only Engine Volume and adds Cabinet Type");
        static constexpr std::string_view motoraiddx_order[] = {
            "game_difficulty", "race_mode", "enemy_level", "advertise_sound",
            "country", "network_type", "cabinet_id", "cabinet_type",
        };
        expect(std::equal(motoraiddx_options.begin(), motoraiddx_options.end(),
                          std::begin(motoraiddx_order), std::end(motoraiddx_order),
                          [](const auto& option, const auto suffix) {
                              return std::string_view(option.suffix) == suffix;
                          }),
               "Motor Raid Deluxe options follow the acquired Service Menu order");
        expect(libretro::nvram::options_for_game("srallycdx").size() == 4,
               "Sega Rally Deluxe exposes its reduced Game Assignments menu");
        expect(libretro::nvram::options_for_game("srallycdxa").size() == 4,
               "Sega Rally Deluxe revision A exposes its reduced Game Assignments menu");
        expect(libretro::nvram::options_for_game("hotdp").size() == 4,
               "House of the Dead prototype exposes its reviewed option subset");

        std::set<std::string> games;
        for (const auto& option : options) games.insert(option.game);
        expect(games.size() == 56, "initial NVRAM catalog covers 56 reviewed sets");
        const std::set<std::pair<std::string, std::string>> offline = {
            {"daytona", "link_id"}, {"daytonagtx", "link_id"}, {"daytonas", "link_id"},
            {"manxtt", "link_type"}, {"motoraiddx", "network_type"}, {"indy500d", "network_type"},
            {"overrev", "link_max"}, {"sgt24h", "link_type"},
            {"srallyc", "link_type"}, {"stcc", "link_type"},
            {"stcca", "link_type"}, {"stccb", "link_type"},
            {"stcco", "link_type"},
            {"von", "network_link_attribute"},
        };
        const std::set<std::pair<std::string, std::string>> title_defaults = {
            {"daytona", "cabinet"}, {"daytonagtx", "cabinet"}, {"daytona93", "cabinet"},
            {"daytonas", "cabinet"},
            {"manxtt", "cabinet_type"},
            {"motoraiddx", "cabinet_type"},
            {"overrev", "hardware_type"},
            {"sgt24h", "io_type"},
        };
        const std::set<std::pair<std::string, std::string>> compound_defaults = {
            // The visible native default is C.R.T.; selecting it also writes the
            // captured companion calibration fields, so byte identity is not a
            // valid default check for this option.
            {"lastbrnx", "display_type"},
        };
        for (const auto& game : games) {
            expect_game(libretro::initial_nvram::has_template(game), game,
                        "reviewed parent has an initial NVRAM template");
            std::array<u8, libretro::kBackupRamSize> initial_backup{};
            std::array<u8, libretro::kEepromSize> initial_eeprom{};
            expect_game(libretro::initial_nvram::seed(game, initial_backup, initial_eeprom) ==
                            libretro::initial_nvram::SeedResult::Loaded,
                        game, "validated initial NVRAM template decodes");
            const auto game_options = libretro::nvram::options_for_game(game);
            const auto selected = libretro::nvram::initial_values(game);
            if (game == "overrev" || game == "sgt24h") {
                const auto country = std::find_if(game_options.begin(), game_options.end(),
                    [](const auto& option) { return std::string_view(option.suffix) == "country"; });
                expect(country != game_options.end(), "Europe-priority game has Country");
                const char* expected = game == "overrev" ? "europe" : "eur";
                expect(std::string_view(country->default_value) == expected
                           && selected[country - game_options.begin()] == expected,
                       "Country selector and automatic initial setup both prefer Europe to USA");
            }
            expect(selected.size() == game_options.size(),
                   "initial NVRAM selection matches the game option layout");
            for (size_t i = 0; i < game_options.size(); ++i) {
                const std::string suffix = game_options[i].suffix;
                const bool expected = suffix == "country" || suffix == "nation"
                    || offline.contains({game, suffix})
                    || title_defaults.contains({game, suffix});
                expect(selected[i].empty() != expected,
                       "initial NVRAM changes only country, offline and explicit core-default fields");
                if (!expected && !compound_defaults.contains({game, suffix})) {
                    auto default_backup = initial_backup;
                    auto default_eeprom = initial_eeprom;
                    std::vector<std::string> default_selection(game_options.size());
                    default_selection[i] = game_options[i].default_value;
                    const std::string default_description =
                        "Core Option default matches native NVRAM: " + suffix;
                    expect_game(libretro::nvram::apply(
                                    game, default_backup, default_eeprom,
                                    default_selection) ==
                                    libretro::nvram::ApplyResult::Unchanged,
                                game,
                                default_description.c_str());
                }
            }
            const auto applied = libretro::nvram::apply(
                game, initial_backup, initial_eeprom, selected);
            expect_game(applied == libretro::nvram::ApplyResult::Changed
                            || applied == libretro::nvram::ApplyResult::Unchanged,
                        game, "initial NVRAM defaults apply before the first frame");
            if (game == "daytona" || game == "daytona93" || game == "daytonas" || game == "daytonagtx") {
                expect(initial_backup[0x1a] == 0 && initial_backup[0x9a] == 0,
                       "Daytona initial NVRAM applies DELUXE to both settings banks");
                expect(initial_eeprom[0x1a] == initial_backup[0x1b]
                           && initial_eeprom[0x1b] == initial_backup[0x1a],
                           "Daytona initial NVRAM synchronizes the DELUXE setting to EEPROM");
            } else if (game == "manxtt") {
                expect(initial_eeprom[0x0a] == 1,
                       "Manx TT initial NVRAM applies TWIN cabinet type");
            } else if (game == "motoraiddx") {
                expect((initial_eeprom[0x0c] & 0x03) == 0x02
                           && initial_eeprom[0x17] == 0x00
                           && (initial_eeprom[0x30] & 0x03) == 0x02
                           && initial_eeprom[0x3b] == 0x00,
                       "Motor Raid Deluxe automatic setup applies TWIN to both compound fields and mirrors");
            } else if (game == "overrev") {
                expect(initial_eeprom[0x27] == 4 && initial_eeprom[0x5b] == 4,
                       "Over Rev automatic setup applies SEGA STCC to both EEPROM banks");
                std::vector<std::string> manual_selection(game_options.size());
                for (size_t i = 0; i < game_options.size(); ++i) {
                    if (std::string_view(game_options[i].suffix) == "hardware_type") {
                        expect(std::string_view(game_options[i].default_value) == "sega_stcc",
                               "Over Rev selector default matches automatic setup");
                        option_values.erase("sm2_nvram_overrev_hardware_type");
                        expect(libretro::selected_nvram_values(game)[i] == "sega_stcc",
                               "Over Rev missing-variable fallback uses SEGA STCC");
                        option_values["sm2_nvram_overrev_hardware_type"] = "normal_2in1";
                        expect(libretro::selected_nvram_values(game)[i] == "normal_2in1",
                               "Over Rev preserves an explicit saved NORMAL Core Option");
                        option_values.erase("sm2_nvram_overrev_hardware_type");
                        manual_selection[i] = "normal_2in1";
                    }
                }
                auto manual_backup = initial_backup;
                auto manual_eeprom = initial_eeprom;
                expect(libretro::nvram::apply(game, manual_backup, manual_eeprom,
                                             manual_selection) ==
                           libretro::nvram::ApplyResult::Changed
                           && manual_eeprom[0x27] == 0 && manual_eeprom[0x5b] == 0,
                       "Over Rev explicit NORMAL selection remains available");
                expect(libretro::nvram::apply(game, manual_backup, manual_eeprom,
                                             manual_selection) ==
                           libretro::nvram::ApplyResult::Unchanged,
                       "Over Rev manual override produces valid idempotent settings");
            }
            libretro::SaveRam initial_save{};
            libretro::export_save_ram(game, initial_backup, initial_eeprom, initial_save);
            std::array<u8, libretro::kBackupRamSize> roundtrip_backup{};
            std::array<u8, libretro::kEepromSize> roundtrip_eeprom{};
            expect(libretro::import_save_ram(game, initial_save, roundtrip_backup,
                                             roundtrip_eeprom) ==
                       libretro::SaveImportResult::Loaded
                       && roundtrip_backup == initial_backup
                       && roundtrip_eeprom == initial_eeprom,
                   "initial NVRAM persists through the frontend save container");
        }
        const std::set<std::string_view> compatible_clones = {
            "daytonam", "fvipersa", "fvipersb", "hotdo", "lastbrnxj", "lastbrnxu",
            "overrevb", "overrevba", "pltkidsa", "rchase2a", "srallycb", "srallycc",
            "topskatrj", "topskatru", "topskatruo", "vcopa", "vonj", "vonr", "vonu",
            "zerogunaj", "zerogunj",
        };
        for (const auto game : compatible_clones)
            expect_game(libretro::initial_nvram::can_use_parent_template(game), game,
                        "byte-identical clone may inherit its parent template");

        static constexpr std::pair<std::string_view, std::string_view> parent_catalog_clones[] = {
            {"daytonam", "daytona"}, {"fvipersa", "fvipers"},
            {"fvipersb", "fvipers"}, {"hotdo", "hotd"},
            {"lastbrnxj", "lastbrnx"}, {"lastbrnxu", "lastbrnx"},
            {"overrevb", "overrev"}, {"overrevba", "overrev"},
            {"pltkidsa", "pltkids"}, {"rchase2a", "rchase2"},
            {"srallycb", "srallyc"}, {"srallycc", "srallyc"},
            {"topskatrj", "topskatr"}, {"topskatru", "topskatr"},
            {"topskatruo", "topskatr"}, {"vcopa", "vcop"},
            {"vonj", "von"}, {"vonr", "von"}, {"vonu", "von"},
            {"zerogunj", "zerogun"},
            {"daytonase", "daytona"}, {"indy500to", "indy500"},
            {"manxttc", "manxtt"},
            {"doaa", "doa"},
            {"doaab", "doa"}, {"doaae", "doa"}, {"doab", "doa"},
            {"dynamcopb", "dynamcop"}, {"dynamcopc", "dynamcop"},
            {"vf2b", "vf2"},
        };
        expect(std::size(parent_catalog_clones) == 30,
               "30 clone Service Menus reuse the reviewed parent catalog");
        for (const auto& [clone, parent] : parent_catalog_clones) {
            expect_game(libretro::nvram::options_for_game(clone).empty(), clone,
                        "parent-compatible clone does not shadow the parent catalog");
            expect_game(!libretro::nvram::options_for_game(parent).empty(), clone,
                        "parent-compatible clone resolves to a reviewed parent catalog");
            expect_game(libretro::nvram::catalog_for_game(clone, parent) == parent, clone,
                        "the core selects the reviewed parent catalog");
        }

        expect(libretro::nvram::catalog_for_game("zerogunaj", "zerogun") == "zeroguna",
               "Zero Gunner 2A Japan retains its 2A operator catalog under the MAME parent");

        for (const auto& [game, donor] : {
                 std::pair{"zerogun", "zerogun"}, {"zerogunj", "zerogun"},
                 {"zeroguna", "zeroguna"}, {"zerogunaj", "zeroguna"}}) {
            const auto catalog = libretro::nvram::catalog_for_game(game, "zerogun");
            expect_game(catalog == donor, game, "MAME parent preserves the reviewed operator donor");
            std::array<u8, libretro::kBackupRamSize> backup{};
            std::array<u8, libretro::kEepromSize> eeprom{};
            expect_game(libretro::initial_nvram::seed(catalog, backup, eeprom) ==
                            libretro::initial_nvram::SeedResult::Loaded,
                        game, "resolved automatic initial template decodes");
            const auto applied = libretro::nvram::apply(
                catalog, backup, eeprom, libretro::nvram::initial_values(catalog));
            expect_game(applied == libretro::nvram::ApplyResult::Changed
                            || applied == libretro::nvram::ApplyResult::Unchanged,
                        game, "approved initial defaults apply to the resolved template");
            expect_game(libretro::nvram::valid_layout(catalog, backup, eeprom),
                        game, "initial settings preserve native EEPROM integrity");
            libretro::SaveRam saved{};
            libretro::export_save_ram(game, backup, eeprom, saved);
            const auto expected_backup = backup;
            const auto expected_eeprom = eeprom;
            backup.fill(0);
            eeprom.fill(0);
            expect_game(libretro::import_save_ram(game, saved, backup, eeprom) ==
                            libretro::SaveImportResult::Loaded
                            && backup == expected_backup && eeprom == expected_eeprom,
                        game, "save RAM round trip retains set identity and exact payload");
        }

        static constexpr std::string_view clone_specific_catalogs[] = {
            "daytonagtx", "daytona93", "daytonas", "dyndeka2", "dyndeka2b", "hotdp",
            "indy500d", "manxttdx", "motoraiddx", "sfight", "srallycdx", "srallycdxa",
            "stcca", "stccb", "stcco", "vf2a", "vf2o", "vstrikero",
        };
        expect(std::size(clone_specific_catalogs) == 18,
               "18 clone Service Menus use a reviewed clone-specific catalog");
        for (const auto clone : clone_specific_catalogs)
        {
            expect_game(!libretro::nvram::options_for_game(clone).empty(), clone,
                        "clone-specific catalog is available");
            expect_game(libretro::nvram::catalog_for_game(clone, "") == clone, clone,
                        "the core selects the reviewed clone-specific catalog");
        }
        expect(libretro::nvram::catalog_for_game("rascot2", "").empty(),
               "Royal Ascot II exposes no ordinary NVRAM Settings catalog");

        static constexpr std::pair<std::string_view, std::string_view> clone_templates[] = {
            {"daytonagtx", "daytonagtx"}, {"daytonase", "daytona"}, {"indy500to", "indy500"},
            {"manxttc", "manxtt"}, {"sfight", "sfight"},
            {"srallycdx", "srallycdx"},
            {"doaa", "doa"}, {"doaab", "doa"}, {"doaae", "doa"}, {"doab", "doa"},
            {"dynamcopb", "dynamcop"}, {"dynamcopc", "dynamcop"},
            {"dyndeka2", "dyndeka2"}, {"dyndeka2b", "dyndeka2b"},
            {"manxttdx", "manxttdx"}, {"motoraiddx", "motoraiddx"},
            {"stcca", "stcca"}, {"stcco", "stcco"}, {"vf2b", "vf2"},
            {"daytona93", "daytona93"}, {"daytonas", "daytonas"},
            {"stccb", "stccb"}, {"vf2a", "vf2a"}, {"vf2o", "vf2o"},
            {"indy500d", "indy500d"}, {"vstrikero", "vstrikero"},
            {"srallycdxa", "srallycdxa"}, {"hotdp", "hotdp"},
        };
        for (const auto& [clone, parent] : clone_templates) {
            expect_game(libretro::initial_nvram::has_template(clone), clone,
                        "validated clone has a dedicated initial NVRAM template");
            std::array<u8, libretro::kBackupRamSize> clone_backup{};
            std::array<u8, libretro::kEepromSize> clone_eeprom{};
            expect_game(libretro::initial_nvram::seed(clone, clone_backup, clone_eeprom) ==
                            libretro::initial_nvram::SeedResult::Loaded,
                        clone, "dedicated clone template decodes");
            const auto parent_options = libretro::nvram::options_for_game(parent);
            const auto initial = libretro::nvram::initial_values(parent);
            const auto initial_result = libretro::nvram::apply(
                parent, clone_backup, clone_eeprom, initial);
            expect_game(initial_result == libretro::nvram::ApplyResult::Changed
                            || initial_result == libretro::nvram::ApplyResult::Unchanged,
                        clone, "parent initial defaults apply to clone template");
            expect_game(libretro::nvram::apply(parent, clone_backup, clone_eeprom, initial) ==
                            libretro::nvram::ApplyResult::Unchanged,
                        clone, "clone retains parent initial defaults");
            for (size_t option_index = 0; option_index < parent_options.size(); ++option_index) {
                for (size_t value_index = 0;
                     value_index < parent_options[option_index].value_count; ++value_index) {
                    expect_game(libretro::initial_nvram::seed(
                                    clone, clone_backup, clone_eeprom) ==
                                    libretro::initial_nvram::SeedResult::Loaded,
                                clone, "clone template resets before option value check");
                    std::vector<std::string> selection(parent_options.size());
                    selection[option_index] = parent_options[option_index].values[value_index].key;
                    const auto write = libretro::nvram::apply(
                        parent, clone_backup, clone_eeprom, selection);
                    expect_game(write == libretro::nvram::ApplyResult::Changed
                                    || write == libretro::nvram::ApplyResult::Unchanged,
                                clone, "every parent option value applies to clone template");
                    if (clone == "vf2a" || clone == "vf2o")
                        expect_game(clone_backup[0x3001] == 0xff
                                        && clone_backup[0x3306] == (clone == "vf2a" ? 0x13 : 0x12)
                                        && clone_backup[0x3318] == 0x2f,
                                    clone, "option writes preserve the clone revision bytes");
                    expect_game(libretro::nvram::apply(
                                    parent, clone_backup, clone_eeprom,
                                    std::vector<std::string>(parent_options.size())) ==
                                    libretro::nvram::ApplyResult::Unchanged,
                                clone, "clone integrity remains valid after parent option write");
                }
            }
            if (clone == "vf2a" || clone == "vf2o") {
                clone_backup[0x3318] = 0xce;
                clone_backup[0x3319] = 0x0b;
                expect_game(libretro::nvram::apply(
                                parent, clone_backup, clone_eeprom,
                                std::vector<std::string>(parent_options.size())) ==
                                libretro::nvram::ApplyResult::Unchanged,
                            clone, "runtime header data is not a fixed revision marker");
            }
            if (clone == "vstrikero") {
                expect_game(clone_backup[0x06] == 0x01, clone,
                            "original revision identifier is preserved");
                expect_game(clone_backup[0x21] == 0x02 && clone_backup[0x0a] == 0x00,
                            clone, "native fields outside the selected clone catalog are preserved");
                expect_game(clone_backup[0x08] == 0x0a && clone_backup[0x09] == 0x00,
                            clone, "fixed original-revision integrity marker is preserved");
                expect_game(std::equal(clone_backup.begin(), clone_backup.begin() + 0x80,
                                       clone_backup.begin() + 0x80),
                            clone, "original-revision settings mirror remains synchronized");
                expect_game(parent_options.size() == 9, clone,
                            "original revision omits One Match Mode from Core Options");

                expect_game(libretro::initial_nvram::seed(
                                clone, clone_backup, clone_eeprom) ==
                                libretro::initial_nvram::SeedResult::Loaded,
                            clone, "original revision resets before offset check");
                std::vector<std::string> advertise_selection(parent_options.size());
                const auto advertise = std::find_if(
                    parent_options.begin(), parent_options.end(), [](const auto& option) {
                        return std::string_view(option.suffix) == "advertise_sound";
                    });
                expect_game(advertise != parent_options.end(), clone,
                            "Advertise Sound is exposed");
                if (advertise != parent_options.end())
                    advertise_selection[static_cast<size_t>(
                        advertise - parent_options.begin())] = "off";
                expect_game(libretro::nvram::apply(
                                clone, clone_backup, clone_eeprom,
                                advertise_selection) == libretro::nvram::ApplyResult::Changed,
                            clone, "Advertise Sound applies to the clone layout");
                expect_game(clone_backup[0x17] == 1 && clone_backup[0x97] == 1
                                && clone_backup[0x19] == 0 && clone_backup[0x99] == 0,
                            clone, "Advertise Sound uses the older revision offset only");
            }
            if (clone == "indy500d") {
                std::array<u8, libretro::kBackupRamSize> parent_backup{};
                std::array<u8, libretro::kEepromSize> parent_eeprom{};
                expect(libretro::initial_nvram::seed("indy500", parent_backup, parent_eeprom) ==
                           libretro::initial_nvram::SeedResult::Loaded,
                       "parent comparison template decodes");
                expect_game(libretro::nvram::apply(
                                clone, parent_backup, parent_eeprom,
                                std::vector<std::string>(parent_options.size())) ==
                                libretro::nvram::ApplyResult::LayoutNotReady,
                            clone, "Deluxe rejects the parent's 36-byte bank");
                expect_game(parent_options.size() == 7, clone,
                            "Deluxe omits Engine Volume and Default View");
            }
            if (clone == "srallycdxa") {
                expect_game(clone_eeprom[2] == 0x2c && clone_eeprom[3] == 0,
                            clone, "Deluxe revision A preserves its 44-byte layout");
                expect_game(parent_options.size() == 4, clone,
                            "Deluxe revision A omits Cabinet Type and Link Type");
                expect_game(clone_eeprom[0x0a] == 0 && clone_eeprom[0x0b] == 0,
                            clone, "fields absent from the menu remain at native values");
            }
            if (clone == "hotdp") {
                expect_game(parent_options.size() == 4, clone,
                            "prototype exposes only the four reviewed Core Options");
                const auto blood = std::find_if(
                    parent_options.begin(), parent_options.end(), [](const auto& option) {
                        return std::string_view(option.suffix) == "blood_color";
                    });
                expect_game(blood != parent_options.end() && blood->value_count == 2,
                            clone, "prototype Blood Color exposes only Red and Green");
                expect_game(clone_eeprom[0x1a] == 0 && clone_eeprom[0x1d] == 9
                                && clone_eeprom[0x1f] == 1,
                            clone, "excluded Cabinet, Life and Blowback fields retain native defaults");
                expect_game(std::equal(clone_eeprom.begin() + 0x08,
                                       clone_eeprom.begin() + 0x20,
                                       clone_eeprom.begin() + 0x20),
                            clone, "prototype 24-byte settings bank remains mirrored");
            }
            libretro::SaveRam clone_save{};
            libretro::export_save_ram(clone, clone_backup, clone_eeprom, clone_save);
            expect_game(libretro::import_save_ram(clone, clone_save,
                            clone_backup, clone_eeprom) == libretro::SaveImportResult::Loaded,
                        clone, "dedicated clone NVRAM persists in its own save container");
        }

        {
            std::array<u8, libretro::kBackupRamSize> clone_backup{};
            std::array<u8, libretro::kEepromSize> clone_eeprom{};
            expect_game(libretro::initial_nvram::seed(
                            "motoraiddx", clone_backup, clone_eeprom) ==
                            libretro::initial_nvram::SeedResult::Loaded,
                        "motoraiddx", "dedicated template decodes for cabinet test");
            const auto motor_options = libretro::nvram::options_for_game("motoraiddx");
            std::vector<std::string> selections(motor_options.size());
            const auto cabinet_option = std::find_if(
                motor_options.begin(), motor_options.end(),
                [](const auto& option) {
                    return std::string_view(option.suffix) == "cabinet_type";
                });
            expect_game(cabinet_option != motor_options.end(), "motoraiddx",
                        "Cabinet Type is exposed");
            if (cabinet_option != motor_options.end()) {
                const size_t cabinet_index = cabinet_option - motor_options.begin();
                const auto* definition = find_definition("sm2_nvram_motoraiddx_cabinet_type");
                expect(definition && std::string_view(definition->default_value) == "twin"
                           && std::string_view(definition->values[1].label) == "Twin (Default)",
                       "Motor Raid Deluxe selector marks Twin as the core default");
                option_values.erase("sm2_nvram_motoraiddx_cabinet_type");
                expect(libretro::selected_nvram_values("motoraiddx")[cabinet_index] == "twin",
                       "Motor Raid Deluxe missing-variable fallback follows the automatic default");
                option_values["sm2_nvram_motoraiddx_cabinet_type"] = "deluxe";
                expect(libretro::selected_nvram_values("motoraiddx")[cabinet_index] == "deluxe",
                       "Motor Raid Deluxe preserves an explicit Deluxe Core Option");
                option_values.erase("sm2_nvram_motoraiddx_cabinet_type");
                selections[cabinet_index] = cabinet_option->default_value;
            }
            expect_game(libretro::nvram::apply(
                            "motoraiddx", clone_backup, clone_eeprom, selections) ==
                            libretro::nvram::ApplyResult::Changed,
                        "motoraiddx", "Twin applies to the clone layout");
            expect((clone_eeprom[0x0c] & 0x03) == 0x02
                       && clone_eeprom[0x17] == 0x00
                       && (clone_eeprom[0x30] & 0x03) == 0x02
                       && clone_eeprom[0x3b] == 0x00,
                   "Motor Raid Deluxe Twin matches the acquired compound encoding");
            expect_game(libretro::nvram::apply(
                            "motoraiddx", clone_backup, clone_eeprom,
                            std::vector<std::string>(motor_options.size())) ==
                            libretro::nvram::ApplyResult::Unchanged,
                        "motoraiddx", "Twin keeps checksum and mirror valid");
        }

    }

    std::array<u8, libretro::kBackupRamSize> backup{};
    std::array<u8, libretro::kEepromSize> eeprom{};
    auto save = valid_vf2_save(backup, eeprom);

    std::array<u8, libretro::kBackupRamSize> restored_backup{};
    std::array<u8, libretro::kEepromSize> restored_eeprom{};
    expect(libretro::import_save_ram("vf2", save, restored_backup, restored_eeprom) ==
           libretro::SaveImportResult::Loaded, "versioned save imports");
    expect(restored_backup == backup && restored_eeprom == eeprom, "save round trip preserves payload");
    expect(libretro::import_save_ram("daytona", save, restored_backup, restored_eeprom) ==
           libretro::SaveImportResult::Invalid, "save from another game is rejected");
    save.back() ^= 1;
    expect(libretro::import_save_ram("vf2", save, restored_backup, restored_eeprom) ==
           libretro::SaveImportResult::Invalid, "corrupt payload is rejected");

    valid_vf2_save(backup, eeprom);
    std::vector<std::string> vf2_selections;
    const auto vf2_options = libretro::nvram::options_for_game("vf2");
    for (const auto& option : vf2_options) vf2_selections.emplace_back(option.default_value);
    auto select_vf2 = [&](std::string_view suffix, std::string value) {
        const auto option = std::find_if(vf2_options.begin(), vf2_options.end(),
            [suffix](const auto& candidate) { return suffix == candidate.suffix; });
        expect(option != vf2_options.end(), "requested VF2 option exists");
        if (option != vf2_options.end())
            vf2_selections[static_cast<size_t>(option - vf2_options.begin())] = std::move(value);
    };
    select_vf2("country", "usa");
    select_vf2("drink", "ok");
    select_vf2("difficulty", "hardest");
    select_vf2("display_type", "crt");
    expect(vf2_selections.size() == 8, "VF2 exposes the reviewed option set");
    expect(libretro::nvram::apply("vf2", backup, eeprom, vf2_selections) ==
           libretro::nvram::ApplyResult::Changed, "VF2 reviewed values apply to a valid layout");
    expect((backup[0x3350] & 0x03) == 1, "VF2 applies the selected USA value");
    expect((backup[0x3351] & 0x08) == 0, "VF2 Country and Drink remain independent");
    expect((backup[0x3342] & 0x03) == 3 && (backup[0x334f] & 0x1f) == 13 &&
           (backup[0x3352] & 0x30) == 0 && (backup[0x3354] & 0x7c) == 0x20,
           "Hardest applies the verified dependent fields");
    expect((backup[0x3351] & 0x04) && (backup[0x3356] & 0x35) == 0x35 &&
           (backup[0x3359] & 0x07) == 0x02,
           "CRT applies the verified calibration fields");
    const u16 vf2_stored_crc = static_cast<u16>(backup[0x3302] | (backup[0x3303] << 8));
    expect(vf2_stored_crc ==
           libretro::crc16_ccitt(std::span<const u8>(backup).subspan(0x3340, 29)),
           "VF2 settings CRC is regenerated");
    expect(libretro::nvram::apply("vf2", backup, eeprom, vf2_selections) ==
           libretro::nvram::ApplyResult::Unchanged, "reapplying VF2 values is idempotent");
    auto invalid = backup;
    invalid[0x3308] = 0;
    expect(libretro::nvram::apply("vf2", invalid, eeprom, vf2_selections) ==
           libretro::nvram::ApplyResult::LayoutNotReady, "unknown VF2 layout is not modified");
    expect(libretro::nvram::apply("vf2a", backup, eeprom, vf2_selections) ==
           libretro::nvram::ApplyResult::LayoutNotReady, "VF2 revision rejects a mismatched parent header");

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        auto make_sega_bank = [&](size_t start) {
            settings_backup[start + 0] = 'S'; settings_backup[start + 1] = 'E';
            settings_backup[start + 2] = 'G'; settings_backup[start + 3] = 'A';
            const u16 crc = libretro::crc16_ccitt(
                std::span<const u8>(settings_backup).subspan(start + 10, 118));
            settings_backup[start + 8] = static_cast<u8>(crc);
            settings_backup[start + 9] = static_cast<u8>(crc >> 8);
        };
        make_sega_bank(0);
        std::copy_n(settings_backup.begin(), 0x80, settings_backup.begin() + 0x80);
        std::vector<std::string> selections;
        for (const auto& option : libretro::nvram::options_for_game("daytona"))
            selections.emplace_back(option.default_value);
        expect(selections.size() == 8, "Daytona exposes the reviewed option set");
        expect(libretro::nvram::apply("daytona", settings_backup, settings_eeprom, selections) ==
               libretro::nvram::ApplyResult::Changed, "Daytona defaults apply to a valid layout");
        expect(settings_backup[0x0b] == 0, "Daytona defaults to SINGLE for offline boot");
        expect(settings_backup[0x1a] == 0, "Daytona defaults to DELUXE cabinet");
        expect(settings_backup[0x1b] == 2, "Daytona defaults to Export");
        expect(std::equal(settings_backup.begin(), settings_backup.begin() + 0x80,
                          settings_backup.begin() + 0x80), "Daytona settings mirror is synchronized");
        expect(static_cast<u16>(settings_backup[8] | (settings_backup[9] << 8)) ==
               libretro::crc16_ccitt(std::span<const u8>(settings_backup).subspan(10, 118)),
               "Daytona CRC is regenerated");
        expect(settings_eeprom[0] == settings_backup[1] &&
               settings_eeprom[1] == settings_backup[0], "Daytona EEPROM copy uses word-swapped order");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        settings_eeprom[0x08] = 0;
        std::copy_n(settings_eeprom.begin() + 0x08, 36, settings_eeprom.begin() + 0x2c);
        std::vector<std::string> selections;
        for (const auto& option : libretro::nvram::options_for_game("doa"))
            selections.emplace_back(option.default_value);
        expect(libretro::nvram::apply("doa", settings_backup, settings_eeprom, selections) ==
               libretro::nvram::ApplyResult::Changed, "DOA defaults apply to a valid EEPROM layout");
        expect(settings_eeprom[0x1e] == 2, "DOA Nation defaults to Export");
        expect(settings_eeprom[0x08] == static_cast<u8>(std::accumulate(
                   settings_eeprom.begin() + 0x09, settings_eeprom.begin() + 0x2c, 0u)),
               "DOA additive checksum is regenerated");
        expect(std::equal(settings_eeprom.begin() + 0x08, settings_eeprom.begin() + 0x2c,
                          settings_eeprom.begin() + 0x2c), "DOA EEPROM mirror is synchronized");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        settings_backup[0] = 0x85;
        settings_backup[1] = 0xad;
        settings_backup[0x68] = 0x12;
        settings_backup[0x69] = 0x34;
        settings_backup[0x6a] = 0x56;
        settings_backup[0x6b] = 0x78;
        settings_backup[0x14] = 3;
        settings_backup[0x0a] = 1;
        settings_backup[0x1a] = 0;
        settings_backup[0x1c] = 1;
        settings_backup[0x1e] = 1;
        settings_backup[0x20] = 1;
        settings_eeprom[0x10] = 0x85;
        settings_eeprom[0x11] = 0xad;
        settings_eeprom[0x19] = 4;
        settings_eeprom[0x1a] = 0;
        settings_eeprom[0x1b] = 0;
        settings_eeprom[0x1c] = 3;
        const u16 initial_sum = static_cast<u16>(std::accumulate(
            settings_eeprom.begin() + 0x0a, settings_eeprom.begin() + 0x28, 0u));
        settings_eeprom[0x08] = static_cast<u8>(initial_sum);
        settings_eeprom[0x09] = static_cast<u8>(initial_sum >> 8);
        std::copy_n(settings_eeprom.begin() + 0x08, 32,
                    settings_eeprom.begin() + 0x28);

        std::vector<std::string> selections;
        for (const auto& option : libretro::nvram::options_for_game("sgt24h"))
            selections.emplace_back(option.default_value);
        expect(selections.size() == 8, "Super GT 24h has eight approved selections");
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed,
               "Super GT 24h defaults apply to valid native layouts");
        expect(settings_eeprom[0x19] == 1 && settings_eeprom[0x1a] == 1 &&
               settings_eeprom[0x1b] == 1 && settings_eeprom[0x1c] == 0,
               "Super GT 24h NOT LINK retains the required internal Link Max sentinel");
        expect(settings_backup[0x1a] == 2, "Super GT 24h defaults to Europe");
        expect(settings_backup[0x14] == 0 && settings_backup[0x1c] == 0 &&
               settings_backup[0x1e] == 0 && settings_backup[0x20] == 0,
               "Super GT 24h gameplay and sound defaults are stored");
        expect(settings_backup[0x0a] == 3,
               "Super GT 24h defaults to I/O Type B");
        expect(settings_backup[0x68] == 0x12 && settings_backup[0x69] == 0x34 &&
               settings_backup[0x6a] == 0x56 && settings_backup[0x6b] == 0x78,
               "Super GT 24h runtime counter is not treated as integrity data");
        const u16 stored_sum = static_cast<u16>(settings_eeprom[0x08] |
                                                (settings_eeprom[0x09] << 8));
        expect(stored_sum == static_cast<u16>(std::accumulate(
                   settings_eeprom.begin() + 0x0a, settings_eeprom.begin() + 0x28, 0u)),
               "Super GT 24h additive checksum is regenerated");
        expect(std::equal(settings_eeprom.begin() + 0x08,
                          settings_eeprom.begin() + 0x28,
                          settings_eeprom.begin() + 0x28),
               "Super GT 24h EEPROM mirror is synchronized");
        selections[0] = "car_no1_master";
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed
                   && settings_eeprom[0x19] == 2 && settings_eeprom[0x1a] == 0
                   && settings_eeprom[0x1b] == 1 && settings_eeprom[0x1c] == 0,
               "Super GT 24h applies Link Max 2 only for CAR NO1 Master");
        selections[0] = "not_link";
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed
                   && settings_eeprom[0x19] == 1,
               "Super GT 24h restores the NOT LINK sentinel after leaving master mode");
        selections.back() = "a";
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed
                   && settings_backup[0x0a] == 1,
               "Super GT 24h I/O Type A writes its captured NVRAM value");
        selections.back() = "b";
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed
                   && settings_backup[0x0a] == 3,
               "Super GT 24h I/O Type B writes its captured NVRAM value");
        selections.back() = "c";
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed
                   && settings_backup[0x0a] == 0,
               "Super GT 24h I/O Type C writes its captured NVRAM value");
        expect(libretro::nvram::apply("sgt24h", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Unchanged,
               "reapplying Super GT 24h values is idempotent");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        std::copy_n("SEGAGBNY", 8, settings_eeprom.begin());
        settings_eeprom[0x08] = 0x41;
        settings_eeprom[0x09] = 0x8f;
        settings_eeprom[0x10] = 0x58;
        settings_eeprom[0x14] = 1;
        settings_eeprom[0x17] = 3;
        settings_eeprom[0x19] = 3;
        settings_eeprom[0x1a] = 3;
        settings_eeprom[0x1d] = 1;
        const auto gunblade_checksum = [](std::span<const u8> bytes) {
            u16 crc = 0xffff;
            for (u8 value : bytes) {
                crc ^= static_cast<u16>(value) << 8;
                for (unsigned bit = 0; bit < 8; ++bit)
                    crc = static_cast<u16>((crc & 0x8000) ?
                        (crc << 1) ^ 0x1021 : crc << 1);
            }
            return static_cast<u16>((~crc) ^ 0x1d0f);
        };
        std::vector<std::string> selections;
        for (const auto& option : libretro::nvram::options_for_game("gunblade"))
            selections.emplace_back(option.default_value);
        expect(selections.size() == 5, "Gunblade NY has five approved selections");
        expect(libretro::nvram::apply("gunblade", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed,
               "Gunblade NY defaults apply to a valid native layout");
        expect(settings_eeprom[0x14] == 1 && settings_eeprom[0x15] == 2 &&
               settings_eeprom[0x19] == 3 && settings_eeprom[0x17] == 3 &&
               settings_eeprom[0x1e] == 0,
               "Gunblade NY approved defaults are stored");
        expect(static_cast<u16>(settings_eeprom[0x08] |
                                (settings_eeprom[0x09] << 8)) == 0x4f73,
               "Gunblade NY known EEPROM integrity word is regenerated");
        expect(gunblade_checksum(std::span<const u8>(settings_eeprom).subspan(
                   0x10, 0x4a)) == 0x4f73,
               "Gunblade NY regenerated integrity word validates independently");
        expect(libretro::nvram::apply("gunblade", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Unchanged,
               "reapplying Gunblade NY values is idempotent");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        settings_eeprom.fill(0xff);
        std::copy_n("LMC!", 4, settings_eeprom.begin() + 4);
        settings_eeprom[0x13] = 0;
        settings_eeprom[0x15] = 2;
        settings_eeprom[0x22] = 9;
        const auto bel_checksum = [](std::span<const u8> bank) {
            u32 sum = 0x000c;
            for (size_t offset = 2; offset < bank.size(); offset += 2)
                sum += static_cast<u16>(bank[offset] |
                    (static_cast<u16>(bank[offset + 1]) << 8));
            return static_cast<u16>(sum);
        };
        auto first = std::span<u8>(settings_eeprom).first(0x40);
        const u16 initial_checksum = bel_checksum(first);
        first[0] = static_cast<u8>(initial_checksum);
        first[1] = static_cast<u8>(initial_checksum >> 8);
        std::copy_n(first.begin(), first.size(), settings_eeprom.begin() + 0x40);
        std::vector<std::string> selections;
        for (const auto& option : libretro::nvram::options_for_game("bel"))
            selections.emplace_back(option.default_value);
        expect(selections.size() == 3, "Behind Enemy Lines has three approved selections");
        expect(libretro::nvram::apply("bel", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed,
               "Behind Enemy Lines defaults apply to a valid native layout");
        expect(settings_eeprom[0x15] == 2 && settings_eeprom[0x13] == 1 &&
               settings_eeprom[0x22] == 5,
               "Behind Enemy Lines approved defaults are stored");
        expect(std::equal(settings_eeprom.begin(), settings_eeprom.begin() + 0x40,
                          settings_eeprom.begin() + 0x40),
               "Behind Enemy Lines EEPROM mirror is synchronized");
        expect(static_cast<u16>(settings_eeprom[0] | (settings_eeprom[1] << 8)) ==
                   bel_checksum(std::span<const u8>(settings_eeprom).first(0x40)),
               "Behind Enemy Lines additive checksum is regenerated");
        expect(libretro::nvram::apply("bel", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Unchanged,
               "reapplying Behind Enemy Lines values is idempotent");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        settings_eeprom.fill(0xff);
        const std::array<u8, 4> protection = {0xfa, 0xe3, 0xa6, 0x29};
        std::copy(protection.begin(), protection.end(), settings_eeprom.begin() + 0x08);
        settings_eeprom[0x1c] = 1;
        settings_eeprom[0x1d] = 1;
        settings_eeprom[0x1e] = 8;
        settings_eeprom[0x1f] = 2;
        const auto sega_crc = [](std::span<const u8> bytes) {
            u32 crc = 0xdebdeb00u;
            for (u8 value : bytes) {
                crc = (crc & 0xffffff00u) + value;
                for (unsigned bit = 0; bit < 8; ++bit)
                    crc = (crc & 0x80000000u) ?
                        (crc << 1) + 0x10210000u : crc << 1;
            }
            return static_cast<u16>(crc >> 16);
        };
        const u16 initial_crc = sega_crc(
            std::span<const u8>(settings_eeprom).subspan(0x0e, 26));
        settings_eeprom[0x0c] = static_cast<u8>(initial_crc);
        settings_eeprom[0x0d] = static_cast<u8>(initial_crc >> 8);
        std::copy_n(settings_eeprom.begin() + 0x0c, 28,
                    settings_eeprom.begin() + 0x28);

        const auto options = libretro::nvram::options_for_game("hpyagu98");
        std::vector<std::string> selections;
        for (const auto& option : options) selections.emplace_back(option.default_value);
        auto select = [&](std::string_view suffix, std::string value) {
            const auto option = std::find_if(options.begin(), options.end(),
                [suffix](const auto& candidate) { return suffix == candidate.suffix; });
            expect(option != options.end(), "requested Hanguk Pro Yagu 98 option exists");
            if (option != options.end())
                selections[static_cast<size_t>(option - options.begin())] = std::move(value);
        };
        select("game_difficulty", "hardest");
        select("advertise_sound", "off");
        select("cabinet_type", "megalo");
        select("favorite", "tigers");
        expect(libretro::nvram::apply("hpyagu98", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed,
               "Hanguk Pro Yagu 98 values apply to a valid EEPROM layout");
        expect(settings_eeprom[0x1c] == 3 && settings_eeprom[0x1d] == 0 &&
               settings_eeprom[0x1e] == 7 && settings_eeprom[0x1f] == 1,
               "Hanguk Pro Yagu 98 approved values are stored");
        expect(std::equal(protection.begin(), protection.end(), settings_eeprom.begin() + 0x08),
               "Hanguk Pro Yagu 98 protection prefix is preserved");
        expect(std::equal(settings_eeprom.begin() + 0x0c,
                          settings_eeprom.begin() + 0x28,
                          settings_eeprom.begin() + 0x28),
               "Hanguk Pro Yagu 98 EEPROM mirror is synchronized");
        expect(static_cast<u16>(settings_eeprom[0x0c] |
                                (settings_eeprom[0x0d] << 8)) ==
                   sega_crc(std::span<const u8>(settings_eeprom).subspan(0x0e, 26)),
               "Hanguk Pro Yagu 98 CRC is regenerated");
        expect(libretro::nvram::apply("hpyagu98", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Unchanged,
               "reapplying Hanguk Pro Yagu 98 values is idempotent");
        auto invalid_hpyagu98 = settings_eeprom;
        invalid_hpyagu98[0x08] ^= 1;
        expect(libretro::nvram::apply("hpyagu98", settings_backup, invalid_hpyagu98, selections) ==
                   libretro::nvram::ApplyResult::LayoutNotReady,
               "invalid Hanguk Pro Yagu 98 protection prefix is not modified");
    }

    {
        std::array<u8, libretro::kBackupRamSize> settings_backup{};
        std::array<u8, libretro::kEepromSize> settings_eeprom{};
        settings_eeprom.fill(0xff);
        std::copy_n("S32A", 4, settings_eeprom.begin());
        settings_eeprom[0x11] = 1;
        settings_eeprom[0x12] = 0;
        settings_eeprom[0x17] = 0;
        const auto sega_crc = [](std::span<const u8> bytes) {
            u32 crc = 0xdebdeb00u;
            for (u8 value : bytes) {
                crc = (crc & 0xffffff00u) + value;
                for (unsigned bit = 0; bit < 8; ++bit)
                    crc = (crc & 0x80000000u) ?
                        (crc << 1) + 0x10210000u : crc << 1;
            }
            return static_cast<u16>(crc >> 16);
        };
        const u16 initial_crc = sega_crc(
            std::span<const u8>(settings_eeprom).subspan(0x0a, 26));
        settings_eeprom[0x08] = static_cast<u8>(initial_crc);
        settings_eeprom[0x09] = static_cast<u8>(initial_crc >> 8);
        std::copy_n(settings_eeprom.begin() + 0x08, 28,
                    settings_eeprom.begin() + 0x24);

        const auto options = libretro::nvram::options_for_game("pltkids");
        std::vector<std::string> selections;
        for (const auto& option : options) selections.emplace_back(option.default_value);
        auto select = [&](std::string_view suffix, std::string value) {
            const auto option = std::find_if(options.begin(), options.end(),
                [suffix](const auto& candidate) { return suffix == candidate.suffix; });
            expect(option != options.end(), "requested Pilot Kids option exists");
            if (option != options.end())
                selections[static_cast<size_t>(option - options.begin())] = std::move(value);
        };
        select("difficulty", "more_difficult");
        select("demo_sound", "on");
        select("continue", "off");
        expect(libretro::nvram::apply("pltkids", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Changed,
               "Pilot Kids values apply to a valid EEPROM layout");
        expect(settings_eeprom[0x11] == 3 && settings_eeprom[0x12] == 1 &&
               settings_eeprom[0x17] == 1,
               "Pilot Kids approved values are stored");
        expect(std::equal(settings_eeprom.begin(), settings_eeprom.begin() + 4, "S32A"),
               "Pilot Kids EEPROM signature is preserved");
        expect(std::equal(settings_eeprom.begin() + 0x08,
                          settings_eeprom.begin() + 0x24,
                          settings_eeprom.begin() + 0x24),
               "Pilot Kids EEPROM mirror is synchronized");
        expect(static_cast<u16>(settings_eeprom[0x08] |
                                (settings_eeprom[0x09] << 8)) ==
                   sega_crc(std::span<const u8>(settings_eeprom).subspan(0x0a, 26)),
               "Pilot Kids CRC is regenerated");
        expect(libretro::nvram::apply("pltkids", settings_backup, settings_eeprom,
                                     selections) == libretro::nvram::ApplyResult::Unchanged,
               "reapplying Pilot Kids values is idempotent");
        auto invalid_pltkids = settings_eeprom;
        invalid_pltkids[0] = 0;
        expect(libretro::nvram::apply("pltkids", settings_backup, invalid_pltkids, selections) ==
                   libretro::nvram::ApplyResult::LayoutNotReady,
               "invalid Pilot Kids signature is not modified");
    }

    for (const auto& linked : libretro::linked_cabinet_games) {
        const std::string key = "sm2_automatic_network_" + std::string(linked.name);
        const auto* definition = find_definition(key.c_str());
        const bool relay_program = linked.name == "vonr" || linked.name == "powsledr";
        const auto choices = libretro::network::choices(
            relay_program ? linked.name : linked.nvram_game, linked.max_cabinets);
        const bool sled = libretro::power_sled_program_role(linked.name) != 0;
        expect(definition && std::string_view(definition->default_value) ==
                   libretro::network::default_preset(relay_program ? linked.name : linked.nvram_game)
                   && definition->category_key == std::string_view("system"),
               "automatic network option is registered for each linked set");
        const auto options = libretro::nvram::options_for_game(linked.nvram_game);
        if (relay_program) {
            expect(choices.size() == 2 && choices[0].key == "-1" && choices[1].key == "r",
                   "dedicated Relay programs offer Disabled and their implicit Relay role");
        } else if (sled) {
            expect(choices.size() == 5 && choices[0].key == "-1"
                       && choices[1].key == "1" && choices[2].key == "2"
                       && choices[3].key == "3" && choices[4].key == "4",
                   "Power Sled automatic network offers reviewed colors only");
            expect(libretro::network::managed_values(linked.nvram_game, 3, "master").empty(),
                   "Power Sled ROM role cannot be changed by automatic color settings");
        }
        for (const auto& choice : choices) {
            option_values[key] = choice.key;
            expect(libretro::automatic_network_preset(linked.name) == choice.key,
                   "frontend ANS values follow the canonical convention");
            if (choice.key == "-1") continue;
            for (unsigned total : {1u, linked.max_cabinets}) {
                const auto managed = libretro::network::managed_values(
                    relay_program ? linked.name : linked.nvram_game, total, choice.key);
                expect(linked.name == "powsledr" ? managed.empty() : !managed.empty(),
                       "Relay Power Sled preserves native fields; other presets manage reviewed fields");
                for (const auto& field : managed) {
                    const auto option = std::find_if(options.begin(), options.end(),
                        [&](const auto& item) { return field.suffix == item.suffix; });
                    expect(option != options.end(),
                           "automatic network field exists in reviewed NVRAM catalogue");
                    if (option == options.end()) continue;
                    expect(std::any_of(option->values, option->values + option->value_count,
                        [&](const auto& value) { return field.key == value.key; }),
                           "automatic network value exists in reviewed NVRAM catalogue");
                }
            }
        }
        for (const auto* old : {"master", "slave_2", "disabled", "silver", "red", "black"}) {
            option_values[key] = old;
            expect(libretro::automatic_network_preset(linked.name) == libretro::network::default_preset(relay_program ? linked.name : linked.nvram_game),
                   "ANS does not interpret old development values");
        }
        option_values.erase(key);
    }
    for (const auto& game : libretro::linked_cabinet_games) {
        for (const bool enabled : {false, true}) {
            option_values["sm2_nvram_settings"] = enabled ? "enabled" : "disabled";
            libretro::set_option_game(std::string(game.nvram_game), std::string(game.name));
            for (const auto& other : libretro::linked_cabinet_games) {
                const std::string key = "sm2_automatic_network_" + std::string(other.name);
                expect(option_visibility[key] == (game.name == other.name),
                       "ANRS is visible for the loaded network set independently of NVRAM Settings");
            }
        }
    }
    option_values.erase("sm2_nvram_settings");
    const std::array<const char*, 4> sled_order{"sm2_power_sled_standalone",
        "sm2_power_sled_relay_audio", "sm2_power_sled_relay_commands",
        "sm2_power_sled_ai_finish_speed_fix"};
    const retro_core_option_v2_definition* previous_sled = nullptr;
    for (const auto* key : sled_order) {
        const auto* item = find_definition(key);
        expect(item && std::string_view(item->default_value) == "enabled",
               "approved Power Sled System switches default to Enabled");
        expect(!previous_sled || (item && item > previous_sled),
               "Standalone precedes Relay Audio, Relay Commands and AI Finish Speed Fix");
        previous_sled = item;
    }
    expect(libretro::power_sled_standalone_enabled() && libretro::power_sled_relay_audio_enabled()
               && libretro::power_sled_relay_commands_enabled()
               && libretro::power_sled_ai_finish_speed_fix_enabled(),
           "Power Sled getters use enabled defaults when variables are absent");

    auto managed_key = [](std::string_view game, unsigned total, std::string_view preset,
                          std::string_view suffix) {
        const auto values = libretro::network::managed_values(game, total, preset);
        const auto found = std::find_if(values.begin(), values.end(), [&](const auto& value) {
            return value.suffix == suffix;
        });
        return found == values.end() ? std::string{} : found->key;
    };
    expect(managed_key("daytona", 2, "1", "link_id") == "master"
               && managed_key("daytona", 2, "2", "link_id") == "slave"
               && managed_key("daytona", 2, "2", "car_number") == "2",
           "numeric ANS preserves Daytona native roles and car numbers");
    expect(managed_key("stcc", 3, "r", "link_type") == "relay"
               && managed_key("vonr", 3, "r", "network_link_attribute") == "no_link",
           "relay preserves native generic and dedicated-program settings");
    for (const auto game : {"powsledm", "powsled"}) {
        expect(managed_key(game, 3, "1", "ride_id") == "silver"
                   && managed_key(game, 3, "2", "ride_id") == "red"
                   && managed_key(game, 3, "3", "ride_id") == "black"
                   && managed_key(game, 5, "4", "ride_id") == "yellow"
                   && libretro::network::managed_values(game, 3, "0").empty(),
               "Power Sled numeric ANS maps ordered colors and disabled");
    }

    for (const auto& linked : libretro::linked_cabinet_games) {
        const std::string topology_key = "sm2_linked_cabinets_" + std::string(linked.name);
        for (const char* alias : {"0", "1"}) {
            option_values[topology_key] = alias;
            expect(libretro::linked_cabinets(linked.name) == 1,
                   "Linked Cabinets accepts parser-only single-cabinet aliases");
        }
        option_values.erase(topology_key);
        const bool relay_program = linked.name == "vonr" || linked.name == "powsledr";
        const auto choices = libretro::network::choices(
            relay_program ? linked.name : linked.nvram_game, linked.max_cabinets);
        if (std::any_of(choices.begin(), choices.end(), [](const auto& choice) { return choice.key == "r"; })) {
            const std::string role_key = "sm2_automatic_network_" + std::string(linked.name);
            for (const char* alias : {"l", "s"}) {
                option_values[role_key] = alias;
                expect(libretro::automatic_network_preset(linked.name) == "r",
                       "ANRS accepts l/s only as parsing aliases for canonical r");
            }
            option_values.erase(role_key);
        }
    }

    legacy_registration = true;
    libretro::register_core_options(option_environment);
    legacy_registration = false;
    std::vector<std::string> v2_keys;
    for (const auto* item = definitions; item->key; ++item)
        v2_keys.emplace_back(item->key);
    expect(legacy_keys == v2_keys,
           "legacy registration preserves final V2 presentation order");

    if (failures) return 1;
    std::puts("All Libretro save RAM checks passed");
    return 0;
}
