option(WATCH_OFFICIAL_PEDOMETER "Use unmodified bundled SensorLib pedometer example adapter (diagnostic)" OFF)
set(WATCH_STEPS_SOURCE watch_steps.c watch_step_algorithm.c third_party/bangle_stepcount/stepcount.c)
if(WATCH_OFFICIAL_PEDOMETER)
    set(WATCH_STEPS_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../../experiments/qmi-official/watch_steps_official.cpp")
endif()
option(CHICK_USE_VEC_PET "Use the 0.69x true-alpha vector chick (chick_vec/)" ON)
if(NOT CHICK_USE_VEC_PET)
    message(FATAL_ERROR "Legacy 192x192 sprite pet has been retired; keep CHICK_USE_VEC_PET=ON")
endif()
set(CHICK_VEC_SRCS
    chick_vec/chick_pack.c
    chick_vec/chick_touch.c
    chick_vec/chick_fsm.c
    chick_vec/chick_player.c
    chick_vec/chick_bg.c
    chick_vec/chick_scene_coop.c
    chick_vec/chick_scene.c
    chick_vec/chick_wardrobe.c
    chick_vec/chick_sfx.c
    chick_vec/chick_frame_prof.c
    chick_vec/chick_battle.c
    chick_vec/chick_battle_pack.c
    chick_vec/chick_battle_view.c
    chick_vec/chick_battle_runtime.c
    chick_vec/chick_battle_settings_font.c)
idf_component_register(
    SRCS main.c ${CHICK_VEC_SRCS} ${WATCH_STEPS_SOURCE} watch_steps_font_24.c watch_step_numbers_30.c watch_pill_numbers_24.c watch_date_26.c pet.c watch_clock.c watch_home_clock.c watch_cartoon_68.c watch_wifi.c watch_weather_core.c watch_weather.c watch_settings.c watch_font_24.c watch_time_sync.c watch_power.c watch_battery_log.c watch_panel.c watch_idle_diag.c watch_audio.c
    INCLUDE_DIRS . chick_vec)

option(CHICK_BOOT_BATTLE "Boot directly into Stage 1 Rock Beetle battle" OFF)
target_compile_definitions(${COMPONENT_LIB} PRIVATE CHICK_BOOT_BATTLE=$<BOOL:${CHICK_BOOT_BATTLE}>)
option(WATCH_ENABLE_POWER_MANAGEMENT "Use watch power policy (OFF only for timed A/B comparison)" ON)
option(WATCH_BATTERY_LOG_ENABLED "Low-rate rolling battery history for day-long observation" ON)
target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_BATTERY_LOG_ENABLED=$<BOOL:${WATCH_BATTERY_LOG_ENABLED}>)
option(WATCH_OPT_DFS "Allow idle CPU frequency scaling" ON)
option(WATCH_OPT_TICK "Replace periodic LVGL tick with monotonic clock" ON)
option(WATCH_OPT_SCENE "Pause hidden cloud and wind work" ON)
option(WATCH_OPT_SLEEP "Allow automatic light sleep while screen is black" ON)
option(WATCH_OPT_DEEP_IDLE "Reduce black-screen wakeup rate (event-driven keys, slow tick, adaptive steps, max-modem Wi-Fi)" ON)
option(WATCH_OPT_WRIST_WAKE "Allow IMU wrist-raise wake from black screen" ON)
foreach(WATCH_OPT DFS TICK SCENE SLEEP DEEP_IDLE WRIST_WAKE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_OPT_${WATCH_OPT}=$<BOOL:${WATCH_OPT_${WATCH_OPT}}>)
endforeach()
set(WATCH_CPU_MIN_MHZ 80 CACHE STRING "Idle CPU frequency: 40 or 80 MHz")
set(WATCH_CPU_MAX_MHZ 240 CACHE STRING "Busy CPU frequency: 80, 160 or 240 MHz")
if(NOT WATCH_CPU_MIN_MHZ MATCHES "^(40|80)$" OR NOT WATCH_CPU_MAX_MHZ MATCHES "^(80|160|240)$")
    message(FATAL_ERROR "Unsupported watch CPU frequency range")
endif()
target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_CPU_MIN_MHZ=${WATCH_CPU_MIN_MHZ}
    WATCH_CPU_MAX_MHZ=${WATCH_CPU_MAX_MHZ})
if(WATCH_ENABLE_POWER_MANAGEMENT)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_POWER_ENABLED=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_POWER_ENABLED=0)
endif()

# Raw images remain editable inputs; the lossless overlay is a build artifact.
# Disable with `idf.py -D PET_PACK_RESOURCES=OFF build` for a raw A/B build.
option(PET_PACK_RESOURCES "Losslessly compress firmware image resources" ON)
if(PET_PACK_RESOURCES)
    set(PET_PACK_DIR "${CMAKE_BINARY_DIR}/generated")
    file(MAKE_DIRECTORY "${PET_PACK_DIR}")
    file(GLOB PET_RAW_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/pet_scene_*.c")
    set(PET_PACK_EXTRA_ARGS --vec-only)
    set(PET_PACK_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/../tools/pack_resources.py")
    add_custom_command(
        OUTPUT "${PET_PACK_DIR}/pet_resources.stamp"
        BYPRODUCTS "${PET_PACK_DIR}/pet_packed_assets.c" "${PET_PACK_DIR}/resource_manifest.json"
                   "${PET_PACK_DIR}/pet_resource_test_entries.h"
        COMMAND "${PYTHON}" "${PET_PACK_SCRIPT}" --source "${CMAKE_CURRENT_LIST_DIR}" --output "${PET_PACK_DIR}" ${PET_PACK_EXTRA_ARGS}
        COMMAND "${CMAKE_COMMAND}" -E touch "${PET_PACK_DIR}/pet_resources.stamp"
        DEPENDS ${PET_RAW_ASSETS} "${PET_PACK_SCRIPT}" "${CMAKE_CURRENT_LIST_DIR}/../tools/lz4_host_memory.c"
                "${CMAKE_CURRENT_LIST_DIR}/../../lvgl-simulator/lvgl/src/libs/lz4/lz4.c"
                "${CMAKE_CURRENT_LIST_DIR}/../../lvgl-simulator/lvgl/src/libs/lz4/lz4.h"
                "${CMAKE_CURRENT_LIST_DIR}/../../lvgl-simulator/lv_conf.h"
        VERBATIM)
    add_custom_target(pet_resource_pack DEPENDS "${PET_PACK_DIR}/pet_resources.stamp")
    add_dependencies(${COMPONENT_LIB} pet_resource_pack)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${PET_PACK_DIR}")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE PET_USE_PACKED_ASSETS=1)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE PET_USE_PACKED_ASSETS=0)
endif()

idf_component_get_property(LVGL_LIB lvgl__lvgl COMPONENT_LIB)
target_compile_options(${LVGL_LIB} PRIVATE -DLV_LVGL_H_INCLUDE_SIMPLE)

option(WATCH_IDLE_DIAGNOSTICS "Two read-only peripheral snapshots per boot" ON)
target_compile_definitions(${COMPONENT_LIB} PRIVATE WATCH_IDLE_DIAGNOSTICS=$<BOOL:${WATCH_IDLE_DIAGNOSTICS}>)

if(WATCH_OFFICIAL_PEDOMETER)
    target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../experiments/qmi-official/vendor/SensorLib")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE CONFIG_SENSORLIB_ESP_IDF_NEW_API=1 WATCH_OFFICIAL_PEDOMETER=1)
endif()

target_compile_definitions(${COMPONENT_LIB} PRIVATE CHICK_USE_VEC_PET=$<BOOL:${CHICK_USE_VEC_PET}>)
if(CHICK_USE_VEC_PET)
    # Embed CHIK v3 alpha pack + CBG1 scene backgrounds (flash-mapped rodata; single shared PSRAM buffer).
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/chick_alpha_assets.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/bg_coop_sleep.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/bg_coop_day.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/bg_spring_sakura.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/bg_autumn_maple.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/bg_winter_snow.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/chick_wardrobe.bin" BINARY)
    target_add_binary_data(${COMPONENT_LIB} "${CMAKE_CURRENT_LIST_DIR}/../assets_vec/battle_stage1.bin" BINARY)
endif()
