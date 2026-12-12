cmake_minimum_required(VERSION 3.28)
# Lichii needs macOS 15 or later, so the programs need no older one. project() reads this, so it comes first.
set(CMAKE_OSX_DEPLOYMENT_TARGET 15.0 CACHE STRING "The oldest macOS the programs run on")
# With no build type, CMake passes no optimization flag, and the tests take several times as long. project() sets
# Debug by itself for clang-cl, so this comes first.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "The type of build" FORCE)
endif()
project(kaepora VERSION 0.12.1 LANGUAGES C CXX) # x-release-please-version

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# The code uses no C++ modules. Scanning for them would need clang-scan-deps, which Ubuntu packages apart from Clang.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
# Release builds keep assert on, so a broken invariant stops the program instead of writing a bad seed.
add_compile_options(-UNDEBUG)

if(WIN32 OR APPLE)
    # Windows has no packages of these, and the macOS package must not need Homebrew's. EXCLUDE_FROM_ALL keeps their
    # install rules out of the package.
    include(FetchContent)
    set(ZSTD_BUILD_SHARED OFF)
    set(ZSTD_BUILD_PROGRAMS OFF)
    set(ZSTD_BUILD_TESTS OFF)
    FetchContent_Declare(nlohmann_json EXCLUDE_FROM_ALL SYSTEM
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa)
    FetchContent_Declare(spdlog EXCLUDE_FROM_ALL SYSTEM
        URL https://github.com/gabime/spdlog/archive/refs/tags/v1.17.0.tar.gz
        URL_HASH SHA256=d8862955c6d74e5846b3f580b1605d2428b11d97a410d86e2fb13e857cd3a744)
    FetchContent_Declare(zstd EXCLUDE_FROM_ALL SYSTEM
        URL https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz
        URL_HASH SHA256=eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3
        SOURCE_SUBDIR build/cmake)
    FetchContent_MakeAvailable(nlohmann_json spdlog zstd)
    set(ZSTD_LIBRARY libzstd_static)
else()
    find_package(nlohmann_json REQUIRED)
    find_package(spdlog REQUIRED)
    find_package(zstd REQUIRED)
    # zstd before 1.5.6, as on Ubuntu 24.04, names only its shared and static targets.
    set(ZSTD_LIBRARY zstd::libzstd_shared)
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

include(shipwright/CMake/soh-cvars.cmake)

# shipwright/ holds only the upstream files this build reads, so every source in it is compiled.
file(GLOB_RECURSE SHIPWRIGHT_SOURCES CONFIGURE_DEPENDS shipwright/*.c shipwright/*.cpp)

# Everything but the generator programs' main files, compiled once for all of them.
add_library(kaepora-generator OBJECT
    generator/cvars.cpp
    generator/game_state.cpp
    generator/generate.cpp
    generator/hints.cpp
    generator/remake.cpp
    generator/seed_code.cpp
    generator/seed_settings.cpp
    generator/setup.cpp
    $<IF:$<PLATFORM_ID:Windows>,generator/traps_windows.cpp,generator/traps.cpp>
    ${SHIPWRIGHT_SOURCES}
)
# configure_file rewrites version.h only when its text changes, so a new version rebuilds only its includers.
configure_file(version.h.in include/version.h @ONLY)
target_include_directories(kaepora-generator PUBLIC
    .
    ${PROJECT_BINARY_DIR}/include
    shipwright/soh/include
    shipwright/soh/src
    shipwright/soh/assets
    shipwright/soh
    shipwright/libultraship/include
)
# functions.h needs a level for game prints. 6 turns them off, as in SoH.
target_compile_definitions(kaepora-generator PUBLIC LOG_LEVEL_GAME_PRINTS=6)
# The item icon table drops const from texture names. The generator only reads the slot tables next to it.
set_source_files_properties(shipwright/soh/src/code/z_inventory.c PROPERTIES COMPILE_OPTIONS
    $<IF:$<C_COMPILER_ID:Clang,AppleClang>,-Wno-incompatible-pointer-types-discards-qualifiers,-Wno-discarded-qualifiers>)
# GCC and Clang take #embed in C++20 as an extension and warn at each use.
set_source_files_properties(generator/remake.cpp patcher/colors.cpp patcher/mod.cpp kaepora/tracker.cpp
                            shipwright/soh/soh/Enhancements/Lang/Lang.cpp
    PROPERTIES COMPILE_OPTIONS $<IF:$<CXX_COMPILER_ID:Clang,AppleClang>,-Wno-c23-extensions,-Wno-c++26-extensions>)
target_link_libraries(kaepora-generator PUBLIC nlohmann_json::nlohmann_json spdlog::spdlog)

add_executable(kaepora-seedgen generator/main.cpp)
target_link_libraries(kaepora-seedgen PRIVATE kaepora-generator)

# Answers whether a location can be reached in a given world, for the logic tests.
add_executable(kaepora-reach generator/reach.cpp)
target_link_libraries(kaepora-reach PRIVATE kaepora-generator)

# Designated initializers leave out the members that start empty, which -Wextra would report. clang-cl reads -Wall as
# -Weverything, and its /W4 is Clang's -Wall -Wextra.
if(MSVC)
    set(WARNINGS /W4 -Wpedantic -Wno-missing-field-initializers)
else()
    set(WARNINGS -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()

add_library(kaepora-patch-files STATIC patcher/bfevfl.cpp patcher/byml.cpp patcher/compression.cpp
                                       patcher/cow_copy.cpp patcher/effect_link.cpp patcher/game_file.cpp
                                       patcher/gate.cpp patcher/layouts.cpp
                                       patcher/materials.cpp patcher/program_patch.cpp patcher/mod.cpp patcher/msbt.cpp
                                       patcher/new_actor.cpp patcher/sarc.cpp patcher/size_table.cpp
                                       patcher/held_model.cpp patcher/song_notes.cpp patcher/spin_swirl.cpp
                                       patcher/navi_lights.cpp)
target_include_directories(kaepora-patch-files PUBLIC patcher)
target_link_libraries(kaepora-patch-files PUBLIC nlohmann_json::nlohmann_json PRIVATE ${ZSTD_LIBRARY})
target_compile_options(kaepora-patch-files PRIVATE ${WARNINGS})

add_executable(kaepora-patch patcher/main.cpp)
target_link_libraries(kaepora-patch PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch PRIVATE ${WARNINGS})

add_executable(kaepora-dump patcher/dump.cpp)
target_link_libraries(kaepora-dump PRIVATE kaepora-patch-files)
target_compile_options(kaepora-dump PRIVATE ${WARNINGS})

add_executable(kaepora-patch-roundtrip tests/byml_roundtrip.cpp)
target_link_libraries(kaepora-patch-roundtrip PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-roundtrip PRIVATE ${WARNINGS})

add_executable(kaepora-patch-flow-roundtrip tests/bfevfl_roundtrip.cpp)
target_link_libraries(kaepora-patch-flow-roundtrip PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-flow-roundtrip PRIVATE ${WARNINGS})

add_executable(kaepora-patch-pack-roundtrip tests/pack_roundtrip.cpp)
target_link_libraries(kaepora-patch-pack-roundtrip PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-pack-roundtrip PRIVATE ${WARNINGS})

add_executable(kaepora-patch-text-roundtrip tests/text_roundtrip.cpp)
target_link_libraries(kaepora-patch-text-roundtrip PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-text-roundtrip PRIVATE ${WARNINGS})

add_executable(kaepora-patch-value-test tests/byml_value_test.cpp)
target_link_libraries(kaepora-patch-value-test PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-value-test PRIVATE ${WARNINGS})

add_executable(kaepora-patch-compression-test tests/compression_test.cpp)
target_link_libraries(kaepora-patch-compression-test PRIVATE kaepora-patch-files ${ZSTD_LIBRARY})
target_compile_options(kaepora-patch-compression-test PRIVATE ${WARNINGS})

add_executable(kaepora-patch-game-file-test tests/game_file_test.cpp)
target_link_libraries(kaepora-patch-game-file-test PRIVATE kaepora-patch-files ${ZSTD_LIBRARY})
target_compile_options(kaepora-patch-game-file-test PRIVATE ${WARNINGS})

add_executable(kaepora-patch-json-test tests/byml_json_test.cpp)
target_link_libraries(kaepora-patch-json-test PRIVATE kaepora-patch-files)
target_compile_options(kaepora-patch-json-test PRIVATE ${WARNINGS})

# Makes seed folders with the window's MakeSeed, for the tests.
add_executable(kaepora-make-seed tests/make_seed.cpp kaepora/seed.cpp)
target_link_libraries(kaepora-make-seed PRIVATE kaepora-generator kaepora-patch-files)
target_compile_options(kaepora-make-seed PRIVATE ${WARNINGS})

# The game's pictures. ARM's astc-encoder decodes them and encodes recolored ones, at one version on every system: Arch
# has no package of it, and Ubuntu 24.04's is 4.7. It builds for the instructions every x86-64 processor has, or for
# Apple silicon's. Its warnings are ARM's to fix, so they do not stop the build.
set(ASTCENC_CLI OFF)
set(ASTCENC_UNIVERSAL_BUILD OFF)
set(ASTCENC_WERROR OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64|ARM64)$")
    set(ASTCENC_ISA_NEON ON)
    set(ASTCENC_LIBRARY astcenc-neon-static)
else()
    set(ASTCENC_ISA_SSE2 ON)
    set(ASTCENC_LIBRARY astcenc-sse2-static)
endif()
include(FetchContent)
FetchContent_Declare(astcenc EXCLUDE_FROM_ALL SYSTEM
    URL https://github.com/ARM-software/astc-encoder/archive/refs/tags/5.7.1.tar.gz
    URL_HASH SHA256=37ff3928c4c156fb3ac0d1adb5df144ff9c5cdbc8a8e1ffeb20229cc7f35c767)
FetchContent_MakeAvailable(astcenc)

# bcdec decodes BC7: one header, at one commit, as the project has no tags. Its folder holds a test program of its own,
# which the build leaves out by naming a subfolder with no CMakeLists.txt.
FetchContent_Declare(bcdec
    URL https://github.com/iOrange/bcdec/archive/80859ed3b7afb1c527a2a99d70c61457bea72d0c.tar.gz
    URL_HASH SHA256=c54b589fd1db768994c8bb4bbe9dbd658fb9401ce56cb7a1c544cb1ca2c0a033
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(bcdec)

add_library(kaepora-pictures STATIC patcher/colors.cpp patcher/pictures.cpp)
target_include_directories(kaepora-pictures SYSTEM PRIVATE ${bcdec_SOURCE_DIR})
target_link_libraries(kaepora-pictures PUBLIC kaepora-patch-files PRIVATE ${ASTCENC_LIBRARY})
target_compile_options(kaepora-pictures PRIVATE ${WARNINGS})

# The window. Qt is found quietly, so everything else still builds where Qt is missing.
find_package(Qt6 QUIET COMPONENTS Widgets Network OPTIONAL_COMPONENTS Test)
if(Qt6_FOUND AND Qt6_VERSION VERSION_LESS 6.12)
    message(FATAL_ERROR "The window needs Qt 6.12 or later, and the Qt found is ${Qt6_VERSION}.")
endif()
if(Qt6_FOUND)
    add_library(kaepora-game-values STATIC kaepora/checks.cpp kaepora/game_values.cpp kaepora/game_watch.cpp
                                           kaepora/play.cpp kaepora/tracker.cpp)
    set_target_properties(kaepora-game-values PROPERTIES AUTOMOC ON)
    target_include_directories(kaepora-game-values PUBLIC kaepora)
    target_link_libraries(kaepora-game-values PUBLIC Qt6::Network PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-game-values PRIVATE ${WARNINGS})

    add_library(kaepora-tracker-page STATIC kaepora/tracker_page.cpp)
    target_include_directories(kaepora-tracker-page PUBLIC kaepora)
    target_link_libraries(kaepora-tracker-page PUBLIC Qt6::Gui Qt6::Network)
    target_compile_options(kaepora-tracker-page PRIVATE ${WARNINGS})

    add_library(kaepora-tracker-window STATIC kaepora/checks_window.cpp kaepora/tracker_painter.cpp
                                              kaepora/tracker_window.cpp)
    set_target_properties(kaepora-tracker-window PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-tracker-window PUBLIC kaepora-game-values kaepora-tracker-page Qt6::Widgets)
    target_compile_options(kaepora-tracker-window PRIVATE ${WARNINGS})

    add_executable(kaepora kaepora/color_choices.cpp kaepora/colors_dialog.cpp kaepora/main.cpp kaepora/new_version.cpp
                           kaepora/seed.cpp kaepora/settings_dialog.cpp kaepora/window.cpp
                           $<$<PLATFORM_ID:Windows>:kaepora/kaepora.rc>)
    target_link_libraries(kaepora PRIVATE kaepora-generator kaepora-pictures kaepora-tracker-window Qt6::Widgets
                                          Qt6::Network)
    target_compile_options(kaepora PRIVATE ${WARNINGS})
    set_target_properties(kaepora PROPERTIES WIN32_EXECUTABLE ON)

    # The window is the one program that installs, with the licenses of the code built into it. On Windows it sits at
    # the top of the folder, beside the Visual C++ runtime, as Windows looks for a program's libraries in its own folder
    # first. tools/package-windows.sh adds Qt there. On macOS it is the app Kaepora.app, which tools/package-macos.sh
    # fills with Qt and signs, so the licenses go beside it, outside its signature.
    if(WIN32)
        set(LICENSES licenses)
        install(TARGETS kaepora DESTINATION .)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
        include(InstallRequiredSystemLibraries)
    elseif(APPLE)
        set(LICENSES licenses)
        set(ICON dist/org.kaepora.Kaepora.icns)
        set_source_files_properties(${ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        target_sources(kaepora PRIVATE ${ICON})
        set_target_properties(kaepora PROPERTIES MACOSX_BUNDLE ON OUTPUT_NAME Kaepora
            MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/dist/Info.plist.in
            INSTALL_RPATH @executable_path/../Frameworks)
        install(TARGETS kaepora BUNDLE DESTINATION .)
    else()
        include(GNUInstallDirs)
        set(LICENSES ${CMAKE_INSTALL_DATADIR}/licenses)
        install(TARGETS kaepora)
        install(FILES dist/org.kaepora.Kaepora.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
        install(FILES dist/org.kaepora.Kaepora.svg
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
        install(FILES dist/org.kaepora.Kaepora.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    endif()
    if(WIN32 OR APPLE)
        install(FILES ${nlohmann_json_SOURCE_DIR}/LICENSE.MIT DESTINATION ${LICENSES}/nlohmann_json)
        install(FILES ${spdlog_SOURCE_DIR}/LICENSE DESTINATION ${LICENSES}/spdlog)
        install(FILES ${spdlog_SOURCE_DIR}/include/spdlog/fmt/bundled/fmt.license.rst DESTINATION ${LICENSES}/fmt)
        install(FILES ${zstd_SOURCE_DIR}/LICENSE DESTINATION ${LICENSES}/zstd)
    endif()
    install(FILES LICENSE DESTINATION ${LICENSES}/kaepora)
    install(FILES shipwright/libultraship/LICENSE DESTINATION ${LICENSES}/libultraship)
    install(FILES shipwright/soh/soh/Enhancements/randomizer/3drando/LICENSE.md DESTINATION ${LICENSES}/oot-randomizer)
endif()

enable_testing()
add_test(NAME upstream-tool COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tests/upstream_test.py)
add_test(NAME patch-byml-value COMMAND kaepora-patch-value-test)
add_test(NAME patch-compression COMMAND kaepora-patch-compression-test)
add_test(NAME patch-game-file COMMAND kaepora-patch-game-file-test)
add_test(NAME patch-byml-json COMMAND kaepora-patch-json-test)
foreach(TEST IN ITEMS only_shuffled_chests_change plan_lists_each_shuffled_chest plan_matches_spoiler
                     spoiler_log_lists_the_shuffled_locations_and_the_route
                     a_seed_with_no_settings_shuffles_what_sohs_default_seed_shuffles
                     route_names_no_gold_skulltula_token
                     route_names_each_boss_before_the_steps_that_wait_for_it
                     with_all_dungeons_the_route_takes_every_boss_before_zelda
                     with_all_dungeons_zelda_waits_for_every_boss_in_the_game
                     with_all_dungeons_the_prelude_brings_zelda_after_every_boss
                     with_all_dungeons_no_scene_sends_link_to_zelda_early
                     with_stones_the_route_takes_the_three_stones_before_the_moat
                     with_stones_a_child_reaches_the_three_stones
                     with_stones_zelda_flees_once_link_holds_the_three_stones_in_the_game
                     a_door_or_bridge_choice_rewrites_its_lines_alone
                     with_stones_a_hint_may_name_a_stone_and_no_medallion
                     with_medallions_or_all_nine_the_route_takes_each_reward_before_zelda
                     with_medallions_or_all_nine_zelda_waits_for_the_rewards_in_the_game
                     only_a_bridge_that_reads_the_medallions_has_the_prelude_and_the_nocturne_wait_for_them
                     with_medallions_sheiks_two_places_teach_their_songs_or_hand_over_with_no_lesson
                     with_medallions_a_hint_may_name_a_medallion_and_no_stone
                     a_route_with_the_forest_exit_open_may_never_enter_the_deku_tree
                     a_route_passes_the_deku_tree_scrubs_with_no_shield
                     a_route_opens_dodongos_cavern_with_gauntlets_a_child_holds
                     a_route_takes_the_hyrule_field_cow_grotto_cow_with_no_fire
                     route_takes_what_link_is_handed_over_what_he_buys route_steps_are_in_reach_in_their_sphere
                     a_route_that_goes_back_to_child_before_the_forest_temple_is_in_reach_in_its_sphere
                     a_route_warps_a_child_to_the_colossus_only_after_a_song_that_takes_him_out
                     a_route_may_free_epona_before_malons_lesson
                     plan_starts_what_every_seed_starts plan_keeps_quests_from_going_back
                     plan_keeps_king_zoras_ice_until_he_is_thawed
                     same_seed_same_files twenty_seeds_generate spirit_dungeon_items_stay_out_of_the_colossus
                     scrub_seeds_and_the_large_magic_jar_are_placed a_chest_kept_twice_holds_one_item
                     loose_items_the_remake_keeps_in_chests_are_shuffled
                     dampes_first_chest_holds_what_the_seed_places_there
                     dins_fire_comes_from_the_summit_great_fairy
                     spoiler_log_records_the_settings a_dungeon_s_released_name_loads_as_the_game_s_name
                     the_released_new_area_scenes_skip_is_read_and_dropped
                     default_settings_are_the_settings_left_out
                     an_unknown_setting_is_refused a_price_a_box_cannot_hold_or_a_range_upside_down_is_refused
                     a_price_setting_nothing_applies_is_refused the_spoiler_log_holds_only_the_prices_in_effect
                     a_dungeon_left_out_keeps_its_chests keys_stay_in_their_own_chests
                     keys_not_needed forest_open forest_closed_deku each_kokiri_who_blocks_loses_his_castle_entry
                     an_open_door_of_time_opens_the_door_and_the_first_pull_and_keeps_the_quest
                     with_song_only_the_song_opens_the_door_and_keeps_the_quest
                     an_adult_start_needs_the_door_open_and_the_forest_not_closed
                     an_adult_start_has_no_opening an_adult_start_begins_by_the_pedestal_with_the_sword_and_raurus_gift
                     an_adult_starts_route_is_in_reach_in_its_sphere
                     a_route_hookshots_onto_pierre_before_it_holds_an_ocarina an_adult_start_has_no_greeting
                     in_an_adult_start_no_stone_names_raurus_place
                     an_adult_start_starts_sarias_greeting_played
                     a_random_age_starts_the_seed_at_the_age_it_draws
                     an_adult_passes_zoras_rivers_boulders_before_the_water_quest
                     a_child_rides_zoras_river_down_past_its_boulders
                     an_adult_pulls_the_water_temples_lock_before_sheiks_lesson
                     an_adult_longshots_onto_lake_hylias_tree_before_the_longshot_chest
                     a_seller_left_off_the_route_stands_in_for_no_step a_route_buys_what_fills_a_bottle_after_a_bottle
                     bridge_always_open no_trials
                     the_kokiri_sword_stays_in_its_chest_at_vanilla
                     ganons_boss_key_stays_in_its_own_chest ganons_boss_key_is_needed_unless_its_own_setting_says_not
                     maps_and_compasses_stay_in_their_own_chests maps_and_compasses_given_at_the_start
                     lens_never_needed_leaves_the_lens_off_the_route
                     all_checks_reachable_leaves_no_placed_item_out_of_reach
                     songs_at_vanilla_with_ganon_in_reach_at_the_start_end_at_ganon
                     each_count_shuffles_the_first_goods_of_every_shop_in_its_order
                     a_random_number_per_shop_shuffles_one_to_seven_of_its_first_goods
                     seven_per_shop_sells_a_deku_shield_a_child_in_a_closed_forest_reaches
                     a_started_fairy_ocarina_with_shop_goods_shuffled_makes_a_seed
                     vanilla_prices_are_each_slots_own balanced_prices_go_past_cheap_ones one_price_for_every_slot
                     prices_between_two_prices shops_sell_no_dungeon_item_and_nothing_a_shop_may_refuse
                     a_route_that_buys_from_shops_is_in_reach_in_its_sphere hints_name_shop_goods_truly
                     hints_are_true_with_ganon_in_reach_and_the_goods_among_the_shops
                     a_place_whose_kept_shelf_the_route_needs_is_not_foolish
                     hints_name_the_goods_only_five_per_shop_shuffle
                     hints_name_the_goods_only_six_and_seven_per_shop_shuffle
                     gifts_shuffled shuffled_is_every_gift_group_of_its_release_and_vanilla_is_none
                     a_gift_group_named_twice_is_named_once
                     with_characters_alone_no_place_gives_a_bigger_stick_or_nut_bag
                     a_shuffled_scrub_offers_what_it_sells one_gift_group_shuffles_its_places_alone
                     the_gift_places_of_an_item_that_comes_in_steps_share_a_group
                     a_gift_given_at_two_sites_gives_one_item gifts_give_no_dungeon_item
                     what_a_shop_may_refuse_goes_to_any_other_shuffled_place
                     a_gift_can_hold_the_bow_and_the_slingshot
                     a_route_that_takes_gifts_is_in_reach_in_its_sphere hints_name_gifts_truly
                     each_bag_prize_gives_its_placed_item_at_every_site a_bigger_bag_has_one_name_wherever_it_lands
                     bigger_bags_stay_out_of_shops a_bigger_quiver_or_bullet_bag_is_no_weapon
                     a_start_with_the_bows_40_arrows_shuffles_no_bigger_quiver
                     the_eggs_the_letter_the_receipt_and_the_sword_go_only_to_places_that_give_them
                     biggoron_quest_shuffles_its_places_as_soh_does_with_adult_trade_off
                     with_malons_place_shuffled_the_vine_hatch_asks_for_the_weird_egg
                     a_route_with_the_weird_egg_elsewhere_still_meets_zelda
                     a_route_with_zeldas_letter_elsewhere_still_meets_zelda
                     a_child_meets_zelda_with_what_the_lost_dog_holds
                     the_gerudo_pass_the_zora_tunic_and_the_light_arrows_are_gifts
                     the_gerudo_pass_stays_at_the_rescue_unless_its_group_is_ticked
                     free_fortress_starts_after_the_rescue free_fortress_starts_with_the_pass
                     free_fortress_shuffles_the_pass_without_its_place
                     the_gerudo_follow_the_pass_when_it_is_shuffled the_gerudo_follow_the_rescue_when_the_pass_comes_with_it
                     the_gerudo_follow_a_started_pass the_temple_waits_for_the_rescue_when_the_pass_is_shuffled
                     fast_fortress_frees_three_carpenters the_goron_gifts_give_what_is_placed
                     the_100_token_reward_gives_the_seeds_item
                     the_100_token_reward_is_in_reach_in_every_seed
                     the_route_names_the_pass_the_rescue_and_zeldas_scene_before_what_waits_for_them
                     a_seed_with_the_pass_the_tunic_and_the_arrows_elsewhere_reaches_ganon
                     each_great_fairy_gives_her_placed_item_and_asks_her_own_bool_on_a_return
                     a_great_fairy_may_hold_an_item_another_place_gives
                     hints_name_the_fairy_outside_ganons_castle_at_ganondorfs_castle
                     a_great_fairy_with_a_hand_over_of_her_own_hands_another_item_over_as_the_castles_does
                     dungeon_rewards_shuffled dungeon_rewards_shuffled_among_themselves
                     stones_and_medallions_go_to_chests_gifts_and_the_nine_places
                     a_dungeon_left_out_keeps_its_boss_reward
                     hints_name_no_stone_or_medallion_as_an_item_to_find hints_name_dungeon_rewards_truly
                     gold_skulltulas_shuffled skulltulas_hold_the_bomb_bag_the_bow_and_the_slingshot
                     skulltulas_hold_the_spells_and_biggorons_sword
                     a_dungeon_left_out_keeps_its_skulltulas
                     a_route_with_gold_skulltulas_shuffled_is_in_reach_in_its_sphere
                     hints_name_the_place_a_skulltula_stands_in hints_name_gold_skulltulas_truly
                     loose_items_shuffled loose_keys_follow_the_keys_setting
                     loose_items_hold_the_bomb_bag_the_bow_and_the_slingshot
                     a_dungeon_left_out_keeps_its_loose_items
                     a_route_with_loose_items_shuffled_is_in_reach_in_its_sphere hints_name_loose_items_truly
                     the_letter_and_the_fairies_gifts_lie_only_in_chests_or_a_spell_on_a_skulltula
                     songs_shuffled_among_themselves a_route_that_learns_songs_at_other_places_is_in_reach_in_its_sphere
                     hints_name_song_places_truly a_route_reaches_the_colossus_only_with_a_way_out
                     every_setting_changed_at_once_400_to_419 every_setting_changed_at_once_420_to_439
                     every_setting_changed_at_once_440_to_459 every_setting_changed_at_once_460_to_479
                     every_setting_changed_at_once_480_to_499 seed_text_ignores_case every_hint_is_true
                     a_place_called_foolish_holds_nothing_the_seed_needs
                     every_stone_has_a_hint_that_fits_its_boxes hints_never_move_an_item
                     a_seeds_checks_name_each_place_it_shuffles_once_under_its_area
                     fixed_seed_matches_fixture
                     the_chest_game_owner_names_the_prize every_message_fits_its_box
                     mido_names_where_the_kokiri_sword_lies_and_a_deku_shield_is_sold
                     a_hint_about_items_is_written_where_one_lies_at_a_reward_whose_tokens_link_starts_with
                     kakariko_s_gate_guard_names_where_zelda_s_letter_lies king_zora_names_where_ruto_s_letter_lies
                     the_gerudo_name_where_the_gerudo_pass_lies
                     a_place_a_character_names_is_not_named_again_by_a_stone
                     a_stone_may_name_where_biggorons_sword_lies_in_a_chest_or_on_a_skulltula
                     characters_give_no_hints_at_vanilla
                     the_log_lists_each_sentence_of_a_hint_once
                     characters_name_what_their_places_give
                     sheik_names_what_the_moat_gives_where_the_door_opens_before_it
                     saria_names_every_place_that_holds_an_ocarina
                     the_altar_names_where_the_stones_and_the_medallions_are_and_the_rules
                     the_altar_says_ganon_s_boss_key_lies_in_its_tower_where_the_castle_is_not_shuffled
                     dampes_diary_names_what_his_grave_holds_and_where_both_hookshots_are
                     ganondorf_names_where_the_light_arrows_are_in_his_scene
                     more_characters_name_the_prize_the_seed_put_at_their_place
                     a_house_of_skulltula_reward_whose_tokens_link_starts_with_is_not_named
                     malon_names_her_cow_s_item_only_with_the_cows_shuffled
                     the_moat_waits_for_zelda_and_the_stone_bosses_do_not
                     a_seed_starts_with_what_is_chosen
                     a_seed_that_starts_with_the_kokiri_sword_starts_sarias_run_up_played
                     the_opening_movie_is_skipped_while_listed player_skippable_scenes_are_skipped_while_listed
                     tutorial_messages_are_skipped_while_listed
                     sarias_greeting_is_skipped_while_listed
                     a_seed_starts_with_each_item_that_comes_in_steps_at_its_highest_step
                     a_started_strength_step_leaves_darunias_bracelet_out a_started_tunic_leaves_the_gifts
                     a_seed_starts_with_magic_and_bottles_at_their_highest_step
                     a_started_item_of_one_step_leaves_the_place_that_gives_it
                     a_started_item_no_place_gives_stays_out_of_the_pool
                     a_started_item_whose_place_is_kept_is_refused
                     a_seed_starts_with_the_hearts_and_tokens_chosen
                     hearts_or_tokens_out_of_their_range_are_refused
                     a_place_that_gives_a_started_step_again_counts_for_nothing
                     sarias_place_gives_its_item_with_her_greeting_skipped_or_played
                     a_started_fairy_ocarina_leaves_one_ocarina_out_and_sarias_place_in
                     each_cow_gives_the_seeds_item_by_a_claim_of_its_own
                     a_route_takes_the_fortress_cows_item_once_the_gerudo_let_link_be
                     a_route_takes_the_moat_for_its_scene_whatever_the_moat_holds
                     no_place_holds_a_key_map_or_compass_the_start_makes_useless
                     the_words_of_released_seeds_for_keys_maps_and_compasses_load_as_their_new_words
                     a_released_seeds_closed_door_of_time_loads_as_vanilla
                     the_places_of_what_the_start_makes_useless_hold_the_pool
                     a_seed_starts_with_the_songs_chosen
                     a_warp_song_that_lands_outside_the_forest_starts_only_with_its_way_back_open
                     with_the_songs_shuffled_a_started_songs_place_holds_an_item_of_the_pool
                     with_songs_on_dungeon_rewards_the_songs_are_where_dungeons_end_and_no_lesson_plays
                     with_songs_on_dungeon_rewards_a_started_songs_place_holds_an_item_of_the_pool
                     songs_on_dungeon_rewards_need_the_forest_open_loose_items_and_the_dungeons_of_their_places
                     with_the_songs_anywhere_a_song_is_found_wherever_a_seed_puts_an_item
                     songs_anywhere_need_a_forest_that_lets_young_link_back_in
                     a_started_requiem_keeps_the_colossus_shut_until_its_ways_open
                     any_dungeon_puts_maps_and_compasses_in_dungeons_not_always_their_own
                     overworld_puts_no_map_or_compass_in_a_dungeon
                     maps_and_compasses_anywhere_end_at_ganon
                     no_dungeon_item_on_a_holder_not_seen_to_count_it
                     boss_keys_in_any_dungeon_and_ganons_in_the_overworld
                     boss_keys_in_the_overworld_and_ganons_in_any_dungeon
                     boss_keys_anywhere_end_at_ganon
                     ganons_boss_key_away_from_the_castle_is_a_major_item
                     small_keys_in_any_dungeon_not_always_their_own
                     small_keys_in_the_overworld
                     small_keys_anywhere_end_at_ganon
                     a_small_key_that_may_leave_is_named_for_its_dungeon_wherever_it_lands
                     any_key_fits_any_lock_draws_as_anywhere_and_names_no_dungeon
                     a_carpenter_free_from_the_start_counts_in_the_shared_key_total)
    add_test(NAME ${TEST} COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/seedgen_test.py
                                  $<TARGET_FILE:kaepora-seedgen> $<TARGET_FILE:kaepora-reach> ${PROJECT_VERSION}
                                  SeedgenTest.test_${TEST})
endforeach()
add_test(NAME logic COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/logic_test.py
                            $<TARGET_FILE:kaepora-reach>)

if(Qt6Test_FOUND)
    add_executable(kaepora-window-test tests/window_test.cpp kaepora/color_choices.cpp kaepora/colors_dialog.cpp
                                       kaepora/new_version.cpp kaepora/seed.cpp kaepora/settings_dialog.cpp
                                       kaepora/window.cpp)
    set_target_properties(kaepora-window-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-window-test PRIVATE kaepora-generator kaepora-pictures kaepora-tracker-window
                                                      Qt6::Widgets Qt6::Network Qt6::Test)
    target_compile_options(kaepora-window-test PRIVATE ${WARNINGS})
    # The window's tests that make no seed need no game file.
    set(WINDOW_TESTS lichiisModsFolderIsTheDefault theChoicesOfEachColumnLineUp whatJoinsTheShuffleHasItsOwnGroup
                     theHintsChoicesShareAGroup theLogicChoicesShareAGroup aChoiceShowsInTheSummary
                     defaultsSetsEveryControlBack
                     theSettingsStartWithSohsDefaultShuffles theKokiriForestRowExplainsClosedDeku
                     theRainbowBridgeRowSaysWhatTheBridgeNeeds rainbowBridgeOffersFiveChoices aBridgeChoiceIsRemembered
                     doorOfTimeOffersFourChoices theDoorOfTimeRowSaysWhatTheDoorNeeds
                     aGiftGroupSaysWhatItShuffles
                     theSummaryNamesUpToThreeDungeonsLeftOut dungeonRewardsOffersThreeChoices
                     ganonsBossKeyAnywhereInACastleLeftOutIsNotInTheSummary
                     shopGoodsOffersEachCountUpToSevenAndARandomNumber
                     shopPricesWaitForShopGoodsAndShowOnlyTheNumbersOfTheirChoice shopPricesAreRememberedAndShowInTheDetails
                     goodsBackAtVanillaLeaveNoPriceChoice rememberedPricesWithVanillaGoodsStartAsTheDefaults
                     longSettingsLeaveTheWindowWidth aSeedMadeBeforeASettingHasNoneOfIt
                     aSeedMadeBeforeTheOpeningSettingPlaysIt aSeedMadeBeforeTheCutscenesSettingPlaysThem
                     aSeedMadeBeforeTheSkipListSkipsWhatItsOpeningAndCutscenesSay
                     rememberedSettingsFromBeforeTheSkipListKeepTheirChoices
                     theShuffledDungeonsAreNamedAsTheGameNamesThem
                     theSkipRowHasACheckedBoxForEachSkipOneUnderAnother anUncheckedSkipShowsInTheSummary
                     aRandomAgeShowsInTheSummary anAdultStartWaitsForAnOpenDoorAndAForestNotClosed
                     theOpeningMovieWaitsForAStartThatCanBeAChild sariasGreetingWaitsForAStartThatCanBeAChild
                     aSeedOfTheLastReleaseListsWhatItsDefaultsShuffled
                     aSeedWhoseSpoilerLogCannotBeReadIsListed settingsAreRemembered
                     withNoProgramForTheSpoilerLogItsFolderOpens
                     rememberedSettingsWithTheDoorClosedReadItAsVanilla
                     unreadableRememberedSettingsStartAsTheDefaults theWindowShowsTheVersionRunning
                     aNewerVersionShowsTheNotice aNewerVersionAsksInAPopup thePopupsDownloadOpensTheReleasePage
                     returnOrEscapeClosesThePopupWithoutDownloading
                     laterLeavesTheNotice thePopupComesOncePerOpen aFailedRequestOffersTheNewerVersionSaved
                     anUntickedBoxAsksNothingUntilTicked quietOutcomesShowNothing theButtonsStayInAShortWindow
                     theBoxTurnsTheCheckOff everyOpenAsks aNewerVersionIsRememberedUntilItRuns
                     untickingStopsARequestInFlight theStartWithListHasTheItems
                     oneItemToStartWithIsOneItem cancelLeavesTheItemsToStartWith defaultsClearsTheItemsToStartWith
                     theSongsListHasTheTwelveSongs oneSongToStartWithIsOneSong
                     theSongsRowAndTheSongsThatStrandAChildExplainThemselves theItemsListShowsNoTooltipWithoutWords
                     anItemStartsOnlyWithItsPlaceShuffled shufflingGoldSkulltulasTicksTheEchoGem
                     aClosedForestStartsNoWarpSongThatLandsOutside
                     songsOnDungeonRewardsWaitForWhatTheyNeed songsAnywhereWaitForAForestThatLetsYoungLinkBackIn
                     theGiftsListHasTheGroups everyGiftGroupShowsAsGiftsShuffled
                     aSeedOfAReleaseWithGiftsShuffledListsItsTwentyOneGifts
                     rememberedSettingsWithGiftsShuffledTickEveryGroupOfTheirTime
                     theChecksButtonWaitsForASeedInUse aSeedMadeBeforeTheListOfChecksSaysSo
                     theChecksFollowTheSeedInUseAndCloseWithoutOneOrWithTheWindow
                     aReadSentForOneSeedNeverReachesTheNextSeedsList
                     aGameFileWithoutPicturesOpensNoTracker aRandomColorComesFromTheSeedAndTheEntry
                     aLightsRandomColorIsAtFullBrightness aSeedsEffectTintsAreTheSameOnEverySystem
                     aSeedsMaterialValuesAreTheSameOnEverySystem aSeedsSwirlColorsAreTheSameOnEverySystem
                     aFollowerAtRandomTakesItsLeadersColor aFollowerWithAChoiceOfItsOwnKeepsIt
                     aFollowersSwatchShowsTheColorItTakes
                     aChosenWhiteDrawsEachCallWhite naviBesideLinkFollowsHerBody
                     aChoiceKeptByAnEarlierBuildKeepsItsMeaning
                     everyEntryIsRandomUntilAChoiceIsKept colorsHaveAButtonInTheSeedRowAndALineUnderTheSettings
                     theColorsWindowListsTheGroupsAndEntriesOfTheList oneRowColorsTheHiltAndTheSheath
                     everyColorStartsRandomAndUnlocked
                     aNewNumberInTheSeedBoxClearsTheSelectionAndTheWindowShowsIt
                     aRowSelectedShowsItsSeedsDraw withNoRowAndNoNumberTheWindowShowsTheSeedInUse
                     theLineSaysTheSeedInUseTakesTheChoicesWhileAnotherSeedShows
                     eachChoiceShowsItsColorWithTheRowsKeepingTheirHeight
                     aCustomColorIsPickedWithQtsColorDialog aLockedEntryIsPassedOverByEachButton
                     eachButtonKeepsNaviOneColor eachPressOfRandomizeAllDrawsTheSeedsNextColor
                     theRandomButtonsDrawAgainForEachUnlockedPartAtRandom rerollDrawsTheNextColorOfTheRowsColorSource
                     advancedShowsSohsAdvancedEntries theColorsLineSaysWhatIsChosen
                     colorChoicesAreRemembered
                     theLineShowsWhileTheSeedInUseLacksTheColorsShown theWindowOpensWhenTheGamesColorsCannotBeRead
                     theColorsLineSaysWhenTheSeedInUseDoesNotHaveThem
                     aListedSeedOfTheSameNameThatIsAnotherGameMustBeDeleted everySettingSurvivesASeedCode
                     eachBridgeChoiceSurvivesASeedCode eachDoorChoiceSurvivesASeedCode
                     aSeedCodeOfAnotherVersionNamesBothVersions whatWasCopiedIsNotASeedCodeThisVersionCanRead
                     onlyASeedOfThisVersionHasASeedCode)
    if(NOT WIN32)
        list(APPEND WINDOW_TESTS playStartsLichiiWithItsDebugServerOn)
    endif()
    foreach(TEST IN LISTS WINDOW_TESTS)
        add_test(NAME window_${TEST} COMMAND kaepora-window-test ${TEST})
        set_tests_properties(window_${TEST} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
        if(WIN32)
            # On Windows, Qt asks the system for the folder that holds the seeds, and no variable moves it, so every
            # run of the test program shares one folder.
            set_tests_properties(window_${TEST} PROPERTIES RESOURCE_LOCK window-seeds-folder)
        endif()
    endforeach()

    add_executable(kaepora-game-values-test tests/game_values_test.cpp)
    set_target_properties(kaepora-game-values-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-game-values-test PRIVATE kaepora-game-values kaepora-patch-files Qt6::Test)
    target_compile_options(kaepora-game-values-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS readsAValueOfEachTypeByName readsAValueTheGameNamesOnlyByItsHash
                          readsAPerActorKeyByItsNumber saysTheGameIsStartingUntilItsDataIsThere refusesWhenNothingListens
                          refusesWhenLichiiRunsAnotherProgram refusesWhenTheProgramIsFoundTwice
                          aWatchReportsTheFirstReadAndEachChange aWatchSaysWhyBeforeItsFirstRead
                          aWatchSaysWhyItLostTheGameAndFindsItAgainAtAnotherAddress)
        add_test(NAME game_values_${TEST} COMMAND kaepora-game-values-test ${TEST})
    endforeach()

    add_executable(kaepora-tracker-test tests/tracker_test.cpp)
    set_target_properties(kaepora-tracker-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-tracker-test PRIVATE kaepora-game-values kaepora-pictures Qt6::Test)
    target_compile_options(kaepora-tracker-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS aTierShowsItsHighestStageHeld aChainShowsTheLastItemHeld aBottleShowsItsContents
                          theFifthBottleShowsItsContents magicShowsTheMeterThenTheGiftOfDoubledMagic
                          aCountShowsItsNumber aSmallKeyLightsFromTheFirstFoundAndCountsTheFoundOfItsDungeonsTotal
                          eachDungeonShowsItsSmallKeysWithNoSharedCount
                          withKeysThatFitAnyLockOneCountStandsBesideTheLabeledBossKeys
                          aBossLightsAloneOnceBeaten aBossFallenBeforeItsWarpOutShowsDark
                          aNewGameShowsEveryBossDark theQuestGroupHoldsItsCellsInPlace
                          theRewardsTakeTheBossMarksPlaces bothGroupsStandUnderARowOfTheCounts
                          aRewardLightsAloneOnceHeld
                          withTheBossMarksARewardHeldLightsNothing theQuestGroupChangesEitherWay
                          theMapsAndCompassesStandInPairsUnderTheirDungeons aMapOrACompassLightsAloneOnceHeld
                          aCellWithNothingHeldShowsItsFirstPictureUnlit nothingShowsFromTheTitleUntilPlay
                          aNewGameShowsWhatLinkHolds nothingShowsWhileTheGameBootsBeforeTheTitle)
        add_test(NAME tracker_${TEST} COMMAND kaepora-tracker-test ${TEST})
    endforeach()

    add_executable(kaepora-tracker-window-test tests/tracker_window_test.cpp)
    set_target_properties(kaepora-tracker-window-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-tracker-window-test PRIVATE kaepora-tracker-window kaepora-patch-files Qt6::Test)
    target_compile_options(kaepora-tracker-window-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS aLitCellShowsItsPicture anUnlitCellShowsItsPictureInAFaintGray aTintedCellShowsItsTint
                          aCountIsDrawnAtTheCellsLowerRight aCountOfAllIsDrawnInAColorOfItsOwn
                          aLabelStandsAboveItsOwnRow eachLabelStandsAboveItsOwnCell
                          neighborsWithOneLabelShareItCenteredOverThem aHiddenBlockTakesNoRoom
                          aPictureFillsACellOfTheLooksSide theBackgroundFillsTheGrid
                          aSeeThroughBackgroundLeavesSeeThroughPixels aWindowLightsWhatTheGameHolds
                          theBossesBeatenLightInTheWindowAndOnThePage ganonAloneLightsInTheWindowAndOnThePage
                          theRewardsHeldLightInTheWindowAndOnThePageAtTheSameSize
                          theWindowThePageAndTheEntriesFollowTheSeedInUse
                          bothChosenStandUnderTheCountsAndLightFromWhatIsHeld
                          aCountInARowOfItsOwnStandsCenteredOverTwoColumnsWithBothOrNeither
                          aChoiceOutlastsAChangeOfSeedAndANewWindow aChoiceEqualToTheSeedsDefaultFollowsTheNextSeed
                          theQuestEntriesWaitForTheQuestStatus
                          theMapsAndCompassesHeldLightInTheWindowAndOnThePage theMapsAndCompassesFollowTheSeedInUse
                          aMapsChoiceOutlastsAChangeOfSeedAndANewWindow
                          aMapsChoiceEqualToTheSeedsDefaultFollowsTheNextSeed
                          theMapsEntryFollowsTheDungeonKeysAndWorksWithThemHidden
                          theWindowAndThePageTakeTheSizeOfTheSeedsKeys
                          aWindowSaysWhatItDoesUntilItCloses
                          iconSizeChangesTheCells showHidesABlock oneColumnKeepsTheSizeOfTheStrip
                          columnsStandTheBlocksSideBySide columnsBeyondTheBlocksShownTakeNoRoom
                          theColumnsChosenAreRemembered
                          backgroundColorSetsTheColor aNewWindowOpensAsTheLastWasLeft pointingAtACellShowsItsName
                          thePageShowsTheGridOverTheBackgroundAtItsStrength
                          aListenerIsToldWhenACellLightsOrTheLookChangesWithTheWindowHidden
                          browserSourceGivesTheLinkAndThePagesSize theBoxLetsOtherComputersShowTheTracker
                          aNewWindowServesThePageAsTheLastLeftIt browserSourceSaysWhenAnotherProgramHoldsThePort)
        add_test(NAME tracker_window_${TEST} COMMAND kaepora-tracker-window-test ${TEST})
        set_tests_properties(tracker_window_${TEST} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    endforeach()

    add_executable(kaepora-checks-test tests/checks_test.cpp)
    set_target_properties(kaepora-checks-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-checks-test PRIVATE kaepora-tracker-window kaepora-patch-files Qt6::Test)
    target_compile_options(kaepora-checks-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS nothingIsTakenAtTheTitleOrBeforeAGamesFirstScene eachRecordMarksItsPlaceTakenWithWhatItHeld
                          theTitleClearsTheMarksAndANewGameShowsNone
                          linksSceneMakesItsAreaCurrentAndASceneOfNoAreaKeepsIt aShopSlotOfOneRupeeSaysRupee
                          aListOrALogNotAsASeedWritesItIsRefused theWindowFollowsTheGameInItsOwnWords
                          aSceneOfSeveralAreasMakesEachOfThemCurrent theTitleClosesEveryAreaWhileFollowLinkIsOn
                          followLinkOpensEveryAreaOfLinksScene
                          theWindowSaysWhyItCannotReadTheGame aGameThatLacksAValueOfTheSeedWasNotStartedWithIt
                          followLinkOpensLinksAreaAloneAndOffLeavesTheListAsItIs
                          searchOpensEveryAreaWithAMatchAndFollowLinkWaits
                          hideTakenHidesTakenPlacesAndAnAreaWithNothingLeft aNewWindowOpensAsTheLastWasLeft)
        add_test(NAME checks_${TEST} COMMAND kaepora-checks-test ${TEST})
        set_tests_properties(checks_${TEST} PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
    endforeach()

    add_executable(kaepora-tracker-page-test tests/tracker_page_test.cpp)
    set_target_properties(kaepora-tracker-page-test PROPERTIES AUTOMOC ON)
    target_link_libraries(kaepora-tracker-page-test PRIVATE kaepora-tracker-page Qt6::Test)
    target_compile_options(kaepora-tracker-page-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS thePageNamesThePictureAndTheChangesByAddressesItAnswers
                          thePictureIsThePngLastShownWithItsSeeThroughPixels aPictureIsAnsweredOnlyUnderItsOwnName
                          aListenerIsToldThePictureAtOnceAndAgainEachTimeAnotherIsShown
                          otherComputersReachThePageOnlyOnceTheNetworkIsAllowed aProxyLeavesThePageListeningToTheNetwork
                          junkLeavesThePageAnswering manyConnectionsLeaveThePageAnsweringAndItsListenersTold
                          aSecondPageOnTheSamePortCannotListen)
        add_test(NAME tracker_page_${TEST} COMMAND kaepora-tracker-page-test ${TEST})
    endforeach()
endif()

# The game's container is Nintendo's data and stays out of git, so the tests that read it need its path.
set(KAEPORA_GAME_NUP "" CACHE FILEPATH "The game's .nup container, read by the patcher tests")
set(KAEPORA_TESTED_MOD "" CACHE FILEPATH "The placement file of the chest-swap mod tested in the game")
set(KAEPORA_TESTED_START_MOD "" CACHE FILEPATH "The game data list of the start-flag mod tested in the game")
set(KAEPORA_TESTED_SUBSTITUTE_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with one item in a chest's item and substitute values")
set(KAEPORA_TESTED_ADDED_ITEM_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with an item value added to two chests that named none")
set(KAEPORA_TESTED_HAMMER_ROOM_MOD "" CACHE FILEPATH
    "The placement file of the mod tested in the game with the red rupee in the Training Ground hammer room chest")
set(KAEPORA_TESTED_GIFT_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with the Boomerang in the potion shop child's bottle gift")
set(KAEPORA_TESTED_FIRST_GIFTS_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with other items in eight gifts and four gift items in chests")
set(KAEPORA_TESTED_EVENT_TEXT_MODS "" CACHE STRING
    "The romfs folders of the mods tested in the game with the event texts every plan carries, as a list")
set(KAEPORA_TESTED_NEW_ACTOR_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with the Megaton Hammer for sale through a goods actor it adds")
set(KAEPORA_TESTED_SKULLTULA_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with a Gold Skulltula that drops a token giving the Boomerang")
set(KAEPORA_TESTED_PICKUP_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with the Mirror Shield at the Lon Lon Ranch heart piece")
set(KAEPORA_TESTED_SONG_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with Impa teaching the Minuet and the windmill Epona's Song")
set(KAEPORA_TESTED_COLOSSUS_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with the Colossus's ways out waiting for the Spirit quest")
set(KAEPORA_TESTED_PROGRAM_MOD "" CACHE PATH "The folder of the mod tested in the game with the patch to its program")
set(KAEPORA_TESTED_BOMB_MOD "" CACHE PATH
    "The folder of the mod tested in the game with the bomb's lift grade at None")
set(KAEPORA_TESTED_MIDO_MOD "" CACHE PATH
    "The folder of the mod tested in the game with Mido's castle entry taken out of his schedule")
set(KAEPORA_TESTED_SHOP_GOODS_MOD "" CACHE PATH
    "The folder of the mod tested in the game with every item that can reach a shop's shelf on one")
set(KAEPORA_TESTED_KEPT_GOODS_MODS "" CACHE STRING
    "The folders of the mods tested in the game with the game's goods on other shops' shelves, as a list")
set(KAEPORA_TESTED_PEDESTAL_MOD "" CACHE PATH
    "The folder of the mod tested in the game with the Master Sword pedestal open to every adult")
set(KAEPORA_TESTED_SHEIK_MOD "" CACHE PATH
    "The folder of the mod tested in the game with Sheik waiting behind the Master Sword pedestal")
set(KAEPORA_TESTED_OPENING_MOD "" CACHE PATH "The folder of the mod tested in the game with the opening skipped")
set(KAEPORA_TESTED_CUTSCENES_MOD "" CACHE PATH
    "The folder of the mod tested in the game with every skippable cutscene skipped")
set(KAEPORA_TESTED_STONE_TEXT_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with a text of ours on the Kokiri Forest gossip stone")
set(KAEPORA_TESTED_MESSAGE_TEXT_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with Mido's lines, the owner's, the children's and the sign")
set(KAEPORA_TESTED_EFFECT_COLOR_MOD "" CACHE PATH
    "The romfs folder of the mod tested in the game with the child's spin attack and charge effects green")
set(PATCH_TEST ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tests/patch_test.py)
if(KAEPORA_GAME_NUP)
    add_test(NAME patch-roundtrip COMMAND kaepora-patch-roundtrip "${KAEPORA_GAME_NUP}")
    add_test(NAME patch-flow-roundtrip COMMAND kaepora-patch-flow-roundtrip "${KAEPORA_GAME_NUP}")
    add_test(NAME patch-pack-roundtrip COMMAND kaepora-patch-pack-roundtrip "${KAEPORA_GAME_NUP}")
    add_test(NAME patch-text-roundtrip COMMAND kaepora-patch-text-roundtrip "${KAEPORA_GAME_NUP}")
    foreach(test larger-plan bad-input other-version size-table size-table-unchanged together start-values
                 start-value-names-a-quest-step start-items forced-steps
                 start-items-of-every-kind start-songs start-life-and-magic start-counts start-hearts start-magic-and-bottles
                 song-notes song-copies gift-songs
                 start-steps gift gift-size-table stone-texts message-texts message-copies boxes-after-messages
                 boxes-open-as-the-game-s-do shop shop-table new-actors shelf-placement single-goods-sign
                 bundle-goods-sign shop-scenes-whole gift-table reward-table dive-depth skulltulas
                 skulltula-table loose-items copies-play-every-get loose-item-heights goods-and-copies dungeon-item-copies
                 boss-key-copies small-key-copies small-keys-fit-any-lock
                 loose-item-table loose-spot-keys claims expressions redefined-expressions none-of-expressions
                 weapons-bring-containers
                 bigger-containers-bring-the-small-one bombs-bring-no-bag goron-shop-waits-for-the-gift
                 weapon-copies event-numbers event-nexts event-ends event-entries gates cow-copies reward-cast-poses
                 held-copies held-copy-items
                 module-texts module-copies pack-texts event-expressions song-table
                 fairies-and-summit-owl-without-dins-fire
                 a-child-comes-back-with-the-sword-he-left-with a-child-buys-a-tunic
                 a-potion-shop-sells-a-first-blue-fire a-shuffled-slot-sells-once the-kokiri-shop-gives-no-shield
                 a-scrub-never-hides-seeds-or-arrows kakariko-gate
                 a-child-sees-his-own-trade-item
                 schedule-entry castle-entries-removed presence lichii-built-ins opening-skipped cutscenes-skipped
                 kakariko-arrival-movie-plays sword-scene-left-out sword-scene-kept both-stones-before-zelda)
        add_test(NAME patch-${test} COMMAND ${PATCH_TEST} ${test} $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}")
    endforeach()
    add_test(NAME patch-fountain-claims COMMAND ${PATCH_TEST} fountain-claims $<TARGET_FILE:kaepora-patch>
                                                "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-fountain-hand-overs COMMAND ${PATCH_TEST} fountain-hand-overs $<TARGET_FILE:kaepora-patch>
                                                    "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-cows COMMAND ${PATCH_TEST} cows $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-maps-and-compasses-anywhere
             COMMAND ${PATCH_TEST} maps-and-compasses-anywhere $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-boss-keys-anywhere
             COMMAND ${PATCH_TEST} boss-keys-anywhere $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-ocarinas-held-up COMMAND ${PATCH_TEST} ocarinas-held-up $<TARGET_FILE:kaepora-patch>
                                                 "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-reward-casts COMMAND ${PATCH_TEST} reward-casts $<TARGET_FILE:kaepora-patch>
                                             "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-gift-casts COMMAND ${PATCH_TEST} gift-casts $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                                           $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-prop-copies COMMAND ${PATCH_TEST} prop-copies $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}")
    add_test(NAME patch-small-keys-anywhere
             COMMAND ${PATCH_TEST} small-keys-anywhere $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-any-key-fits-any-lock
             COMMAND ${PATCH_TEST} any-key-fits-any-lock $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-biggoron-place COMMAND ${PATCH_TEST} biggoron-place $<TARGET_FILE:kaepora-patch>
                                               "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-talon-goes-home-with-epona
             COMMAND ${PATCH_TEST} talon-goes-home-with-epona $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-mido-hint-every-talk COMMAND ${PATCH_TEST} mido-hint-every-talk $<TARGET_FILE:kaepora-patch>
                                                     "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-gatekeepers-hint-on-every-refusal
             COMMAND ${PATCH_TEST} gatekeepers-hint-on-every-refusal $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-saria-hint-every-talk COMMAND ${PATCH_TEST} saria-hint-every-talk $<TARGET_FILE:kaepora-patch>
                                                      "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-diary-hint-after-its-last-page
             COMMAND ${PATCH_TEST} diary-hint-after-its-last-page $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-skulltula-father-hint-every-talk
             COMMAND ${PATCH_TEST} skulltula-father-hint-every-talk $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-malon-hint-every-talk COMMAND ${PATCH_TEST} malon-hint-every-talk $<TARGET_FILE:kaepora-patch>
                                                      "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-the-altar-tells-each-age-its-own
             COMMAND ${PATCH_TEST} the-altar-tells-each-age-its-own $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                     $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-darunias-dance COMMAND ${PATCH_TEST} darunias-dance $<TARGET_FILE:kaepora-patch>
                                               "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-darunias-son COMMAND ${PATCH_TEST} darunias-son $<TARGET_FILE:kaepora-patch>
                                             "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-size-table-growth COMMAND ${PATCH_TEST} size-table-growth $<TARGET_FILE:kaepora-patch>
                                                  "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-dampes-race COMMAND ${PATCH_TEST} dampes-race $<TARGET_FILE:kaepora-patch>
                                            "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-dampes-race-again COMMAND ${PATCH_TEST} dampes-race-again $<TARGET_FILE:kaepora-patch>
                                                  "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-gatekeeper COMMAND ${PATCH_TEST} gatekeeper $<TARGET_FILE:kaepora-patch>
                                           "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-time-runs-from-the-start
        COMMAND ${PATCH_TEST} time-runs-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-lizalfos-stand COMMAND ${PATCH_TEST} lizalfos-stand $<TARGET_FILE:kaepora-patch>
                                               "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-pierre-stands-from-the-start
        COMMAND ${PATCH_TEST} pierre-stands-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-fire-temple-cell-chests-never-lock
        COMMAND ${PATCH_TEST} fire-temple-cell-chests-never-lock $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-the-quest-log-is-open-from-the-start
        COMMAND ${PATCH_TEST} the-quest-log-is-open-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-every-area-is-visited-from-the-start
        COMMAND ${PATCH_TEST} every-area-is-visited-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-the-field-owls-amiibo-is-held-from-the-start
        COMMAND ${PATCH_TEST} the-field-owls-amiibo-is-held-from-the-start $<TARGET_FILE:kaepora-patch>
                "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-sarias-farewell-leaves-the-fields-light
        COMMAND ${PATCH_TEST} sarias-farewell-leaves-the-fields-light $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-first-visit-scenes COMMAND ${PATCH_TEST} first-visit-scenes $<TARGET_FILE:kaepora-patch>
                                                     "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-deku-nuts-drop-from-the-start
        COMMAND ${PATCH_TEST} deku-nuts-drop-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-lost-dog-from-the-start
        COMMAND ${PATCH_TEST} lost-dog-from-the-start $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-started-songs COMMAND ${PATCH_TEST} started-songs $<TARGET_FILE:kaepora-patch>
                                              "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-sarias-greeting COMMAND ${PATCH_TEST} sarias-greeting $<TARGET_FILE:kaepora-patch>
                                                "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-tutorial-messages COMMAND ${PATCH_TEST} tutorial-messages $<TARGET_FILE:kaepora-patch>
                                                  "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-seedgen>)
    foreach(TEST IN ITEMS the_tables_and_placements_print_as_their_trees
                          a_message_file_in_a_text_pack_prints_as_its_labels_and_tagged_texts
                          the_key_names_the_table_of_contents_the_program_and_the_format
                          the_list_names_each_file_under_a_prefix
                          the_list_names_the_members_of_a_pack_as_files_takes_them
                          the_strings_of_a_file_are_its_runs_of_name_characters
                          the_whole_games_strings_hold_those_of_each_format_that_names_saved_values
                          a_mod_file_past_its_size_table_entry_is_named a_mod_with_no_romfs_folder_fits
                          an_error_exits_apart_from_a_file_too_large
                          a_mods_own_table_that_lowers_the_entry_of_a_file_it_lacks_names_that_file
                          a_file_check_mod_cannot_measure_is_named_unchecked
                          a_mods_own_size_table_is_the_one_its_files_must_fit
                          a_mod_kaepora_patch_made_fits_its_size_table_and_outgrows_the_games
                          a_mods_file_opens_as_the_games_own_with_the_mods_start_values
                          a_file_cut_short_is_refused_with_its_path
                          a_file_of_a_kind_whose_entries_share_no_overhead_is_named_unmeasured)
        add_test(NAME dump_${TEST}
                 COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/dump_test.py
                         $<TARGET_FILE:kaepora-dump> $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                         ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json DumpTest.test_${TEST})
    endforeach()
    add_test(NAME remake-tables
        COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/remake_tables_test.py "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-patch>)
    add_test(NAME patch-vine-hatch
        COMMAND ${PATCH_TEST} vine-hatch $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                $<TARGET_FILE:kaepora-seedgen>)
    add_test(NAME patch-fixed-seed-plan
        COMMAND ${PATCH_TEST} seed-plan $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json)
    add_test(NAME patch-entry-points-list-the-calls-they-reach
        COMMAND ${PATCH_TEST} entry-points-list-the-calls-they-reach $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json)
    foreach(TEST IN ITEMS same_files_as_the_two_programs a_seed_with_shop_goods_shuffled_is_patched
                          a_seed_with_gifts_and_shop_goods_shuffled_is_patched
                          a_seed_with_one_gift_group_shuffled_is_patched
                          a_seed_with_the_deku_scrubs_shuffled_is_patched
                          a_seed_with_gold_skulltulas_shuffled_is_patched
                          a_seed_with_loose_items_shuffled_is_patched a_seed_with_songs_shuffled_is_patched
                          a_seed_with_the_songs_anywhere_is_patched
                          a_seed_with_dungeon_rewards_shuffled_is_patched
                          an_adult_seed_with_a_piece_of_heart_at_raurus_place_is_patched two_seeds_in_one_process
                          same_seed_twice_in_one_process existing_folder_is_refused new_folder_in_a_missing_folder)
        add_test(NAME make_seed_${TEST}
                 COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tests/make_seed_test.py
                     $<TARGET_FILE:kaepora-make-seed> $<TARGET_FILE:kaepora-seedgen> $<TARGET_FILE:kaepora-patch>
                     "${KAEPORA_GAME_NUP}" MakeSeedTest.test_${TEST})
    endforeach()
    if(Qt6Test_FOUND)
        add_test(NAME tracker_theGameHasEveryPictureTheTableNames
                 COMMAND kaepora-tracker-test theGameHasEveryPictureTheTableNames)
        set_tests_properties(tracker_theGameHasEveryPictureTheTableNames PROPERTIES ENVIRONMENT
                             "KAEPORA_GAME_NUP=${KAEPORA_GAME_NUP}")
        # Every case of the window, in parts that ctest runs side by side. Each part takes its cases from the program.
        set(WINDOW_PARTS 4)
        foreach(PART RANGE 1 ${WINDOW_PARTS})
            add_test(NAME window_${PART}_of_${WINDOW_PARTS}
                     COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tests/window_part.py
                             $<TARGET_FILE:kaepora-window-test> ${PART} ${WINDOW_PARTS})
            set_tests_properties(window_${PART}_of_${WINDOW_PARTS} PROPERTIES ENVIRONMENT
                "QT_QPA_PLATFORM=offscreen;KAEPORA_GAME_NUP=${KAEPORA_GAME_NUP};KAEPORA_MAKE_SEED=$<TARGET_FILE:kaepora-make-seed>")
            if(WIN32)
                set_tests_properties(window_${PART}_of_${WINDOW_PARTS} PROPERTIES RESOURCE_LOCK window-seeds-folder)
            endif()
        endforeach()
    endif()
    if(KAEPORA_TESTED_MOD)
        add_test(NAME patch-tested-mod
            COMMAND ${PATCH_TEST} tested-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}" "${KAEPORA_TESTED_MOD}")
    endif()
    if(KAEPORA_TESTED_START_MOD)
        add_test(NAME patch-tested-start-mod
            COMMAND ${PATCH_TEST} tested-start-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_START_MOD}")
    endif()
    if(KAEPORA_TESTED_SUBSTITUTE_MOD)
        add_test(NAME patch-tested-substitute-mod
            COMMAND ${PATCH_TEST} tested-substitute-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_SUBSTITUTE_MOD}")
    endif()
    if(KAEPORA_TESTED_ADDED_ITEM_MOD)
        add_test(NAME patch-tested-added-item-mod
            COMMAND ${PATCH_TEST} tested-added-item-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_ADDED_ITEM_MOD}")
    endif()
    if(KAEPORA_TESTED_HAMMER_ROOM_MOD)
        add_test(NAME patch-tested-hammer-room-mod
            COMMAND ${PATCH_TEST} tested-hammer-room-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_HAMMER_ROOM_MOD}")
    endif()
    if(KAEPORA_TESTED_NEW_ACTOR_MOD)
        add_test(NAME patch-tested-new-actor-mod
            COMMAND ${PATCH_TEST} tested-new-actor-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_NEW_ACTOR_MOD}")
    endif()
    if(KAEPORA_TESTED_SKULLTULA_MOD)
        add_test(NAME patch-tested-skulltula-mod
            COMMAND ${PATCH_TEST} tested-skulltula-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_SKULLTULA_MOD}")
    endif()
    if(KAEPORA_TESTED_PICKUP_MOD)
        add_test(NAME patch-tested-pickup-mod
            COMMAND ${PATCH_TEST} tested-pickup-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_PICKUP_MOD}")
    endif()
    if(KAEPORA_TESTED_SONG_MOD)
        add_test(NAME patch-tested-song-mod
            COMMAND ${PATCH_TEST} tested-song-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_SONG_MOD}")
    endif()
    if(KAEPORA_TESTED_COLOSSUS_MOD)
        add_test(NAME patch-tested-colossus-mod
            COMMAND ${PATCH_TEST} tested-colossus-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_COLOSSUS_MOD}")
    endif()
    if(KAEPORA_TESTED_GIFT_MOD)
        add_test(NAME patch-tested-gift-mod
            COMMAND ${PATCH_TEST} tested-gift-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_GIFT_MOD}")
    endif()
    if(KAEPORA_TESTED_FIRST_GIFTS_MOD)
        add_test(NAME patch-tested-first-gifts-mod
            COMMAND ${PATCH_TEST} tested-first-gifts-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_FIRST_GIFTS_MOD}")
    endif()
    if(KAEPORA_TESTED_STONE_TEXT_MOD)
        add_test(NAME patch-tested-stone-text-mod
            COMMAND ${PATCH_TEST} tested-stone-text-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_STONE_TEXT_MOD}")
    endif()
    if(KAEPORA_TESTED_MESSAGE_TEXT_MOD)
        add_test(NAME patch-tested-message-text-mod
            COMMAND ${PATCH_TEST} tested-message-text-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_MESSAGE_TEXT_MOD}")
    endif()
    if(KAEPORA_TESTED_EVENT_TEXT_MODS)
        add_test(NAME patch-tested-event-text-mods
            COMMAND ${PATCH_TEST} tested-event-text-mods $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json ${KAEPORA_TESTED_EVENT_TEXT_MODS})
    endif()
    if(KAEPORA_TESTED_PROGRAM_MOD)
        add_test(NAME patch-tested-program-mod
            COMMAND ${PATCH_TEST} tested-program-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_PROGRAM_MOD}")
    endif()
    if(KAEPORA_TESTED_BOMB_MOD)
        add_test(NAME patch-tested-bomb-mod
            COMMAND ${PATCH_TEST} tested-bomb-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_BOMB_MOD}")
    endif()
    if(KAEPORA_TESTED_MIDO_MOD)
        add_test(NAME patch-tested-mido-mod
            COMMAND ${PATCH_TEST} tested-mido-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_MIDO_MOD}")
    endif()
    if(KAEPORA_TESTED_SHOP_GOODS_MOD)
        add_test(NAME patch-tested-shop-goods-mod
            COMMAND ${PATCH_TEST} tested-shop-goods-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_SHOP_GOODS_MOD}")
    endif()
    if(KAEPORA_TESTED_KEPT_GOODS_MODS)
        add_test(NAME patch-tested-kept-goods-mods
            COMMAND ${PATCH_TEST} tested-kept-goods-mods $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    ${KAEPORA_TESTED_KEPT_GOODS_MODS})
    endif()
    if(KAEPORA_TESTED_PEDESTAL_MOD)
        add_test(NAME patch-tested-pedestal-mod
            COMMAND ${PATCH_TEST} tested-pedestal-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json "${KAEPORA_TESTED_PEDESTAL_MOD}")
    endif()
    if(KAEPORA_TESTED_SHEIK_MOD)
        add_test(NAME patch-tested-sheik-mod
            COMMAND ${PATCH_TEST} tested-sheik-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    ${PROJECT_SOURCE_DIR}/tests/fixtures/plan-6332265119.json "${KAEPORA_TESTED_SHEIK_MOD}")
    endif()
    if(KAEPORA_TESTED_OPENING_MOD)
        add_test(NAME patch-tested-opening-mod
            COMMAND ${PATCH_TEST} tested-opening-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_OPENING_MOD}")
    endif()
    if(KAEPORA_TESTED_CUTSCENES_MOD)
        add_test(NAME patch-tested-cutscenes-mod
            COMMAND ${PATCH_TEST} tested-cutscenes-mod $<TARGET_FILE:kaepora-patch> "${KAEPORA_GAME_NUP}"
                    "${KAEPORA_TESTED_CUTSCENES_MOD}")
    endif()
endif()

add_executable(kaepora-pictures-test tests/pictures_test.cpp)
target_link_libraries(kaepora-pictures-test PRIVATE kaepora-pictures)
target_compile_options(kaepora-pictures-test PRIVATE ${WARNINGS})
add_test(NAME pictures COMMAND kaepora-pictures-test)
if(KAEPORA_GAME_NUP)
    add_test(NAME pictures-from-the-game COMMAND kaepora-pictures-test "${KAEPORA_GAME_NUP}")
endif()

if(KAEPORA_GAME_NUP)
    add_executable(kaepora-materials-test tests/materials_test.cpp)
    target_link_libraries(kaepora-materials-test PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-materials-test PRIVATE ${WARNINGS})
    add_test(NAME materials COMMAND kaepora-materials-test "${KAEPORA_GAME_NUP}")

    add_executable(kaepora-effect-colors tests/effect_colors.cpp)
    target_link_libraries(kaepora-effect-colors PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-effect-colors PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS unchanged spin-colors refused size-table)
        add_test(NAME effect-colors-${TEST}
                 COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/effect_colors_test.py ${TEST}
                         $<TARGET_FILE:kaepora-effect-colors> "${KAEPORA_GAME_NUP}")
    endforeach()
    add_executable(kaepora-spin-swirl-test tests/spin_swirl_test.cpp)
    target_link_libraries(kaepora-spin-swirl-test PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-spin-swirl-test PRIVATE ${WARNINGS})
    add_test(NAME spin-swirl-refused COMMAND kaepora-spin-swirl-test "${KAEPORA_GAME_NUP}")
    add_executable(kaepora-navi-lights-test tests/navi_lights_test.cpp)
    target_link_libraries(kaepora-navi-lights-test PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-navi-lights-test PRIVATE ${WARNINGS})
    add_test(NAME navi-lights-refused COMMAND kaepora-navi-lights-test "${KAEPORA_GAME_NUP}")
    add_executable(kaepora-put-colors tests/put_colors.cpp)
    target_link_libraries(kaepora-put-colors PRIVATE kaepora-pictures)
    target_compile_options(kaepora-put-colors PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS seed-colors no-effect-colors swirl-colors navi-lights)
        add_test(NAME effect-colors-${TEST}
                 COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/effect_colors_test.py ${TEST}
                         $<TARGET_FILE:kaepora-put-colors> "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-make-seed>)
    endforeach()
    add_test(NAME color-copies-kept-texture
             COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/color_copies_test.py kept-texture
                     $<TARGET_FILE:kaepora-put-colors> "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-make-seed>)
    foreach(TEST IN ITEMS seed-colors navi-copy)
        add_test(NAME material-colors-${TEST}
                 COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/material_colors_test.py ${TEST}
                         $<TARGET_FILE:kaepora-put-colors> "${KAEPORA_GAME_NUP}" $<TARGET_FILE:kaepora-make-seed>)
    endforeach()
    if(KAEPORA_TESTED_EFFECT_COLOR_MOD)
        add_test(NAME effect-colors-tested-mod
                 COMMAND ${Python3_EXECUTABLE} -I -B ${PROJECT_SOURCE_DIR}/tests/effect_colors_test.py tested-mod
                         $<TARGET_FILE:kaepora-effect-colors> "${KAEPORA_GAME_NUP}" "${KAEPORA_TESTED_EFFECT_COLOR_MOD}")
    endif()

    add_executable(kaepora-layouts-test tests/layouts_test.cpp)
    target_link_libraries(kaepora-layouts-test PRIVATE kaepora-patch-files)
    target_compile_options(kaepora-layouts-test PRIVATE ${WARNINGS})
    add_test(NAME layouts COMMAND kaepora-layouts-test "${KAEPORA_GAME_NUP}")

    add_executable(kaepora-split-test tests/split_test.cpp)
    target_link_libraries(kaepora-split-test PRIVATE kaepora-pictures)
    target_compile_options(kaepora-split-test PRIVATE ${WARNINGS})
    add_test(NAME split COMMAND kaepora-split-test "${KAEPORA_GAME_NUP}")

    add_executable(kaepora-kokiri-colors-test tests/kokiri_colors_test.cpp)
    target_link_libraries(kaepora-kokiri-colors-test PRIVATE kaepora-pictures)
    target_compile_options(kaepora-kokiri-colors-test PRIVATE ${WARNINGS})
    foreach(TEST IN ITEMS kokiri-alone link-alone both the-list)
        add_test(NAME kokiri-colors-${TEST} COMMAND kaepora-kokiri-colors-test ${TEST} "${KAEPORA_GAME_NUP}")
    endforeach()
endif()

if(Qt6_FOUND)
    install(FILES ${astcenc_SOURCE_DIR}/LICENSE.txt DESTINATION ${LICENSES}/astc-encoder)
    install(FILES ${bcdec_SOURCE_DIR}/LICENSE DESTINATION ${LICENSES}/bcdec)
endif()

# Windows finds a program's libraries beside it or on PATH, so the tests find Qt's on PATH. QTest writes to the debugger
# there when no console is attached, as under ctest, so Qt is told to write to the test's output.
if(WIN32 AND Qt6Test_FOUND)
    get_property(tests DIRECTORY PROPERTY TESTS)
    set_property(TEST ${tests} PROPERTY ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
                 QT_FORCE_STDERR_LOGGING=set:1)
endif()
