/** Vector alpha chick runtime entry point (layered morning_meadow + chick_vec/). */
#include "pet_platform.h"
#include "pet.h"
#include "watch_power.h"

#if PET_USE_PACKED_ASSETS
#include "pet_packed_assets.c"
#endif
#ifndef PET_USE_PACKED_ASSETS
#define PET_USE_PACKED_ASSETS 0
#endif

#include <string.h>
#include "pet_resource_cache.h"
#include "pet_scene.h"
#include "chick_vec/chick_scene.h"

void pet_create(lv_obj_t *parent, lv_coord_t w, lv_coord_t h)
{
    lv_obj_set_scrollable(parent, false);
    scene_create_background(parent, w, h);   /* meadow base + drifting clouds */
    chick_scene_create(parent);              /* coop/season backgrounds + alpha chick + touch layer */
    scene_create_foreground(parent);         /* grass/flowers above the chick */
    lv_obj_t *clouds[2] = {pet_scene.clouds[0], pet_scene.clouds[1]};
    lv_obj_t *plants[4] = {pet_scene.grass[0], pet_scene.grass[1], pet_scene.flowers[0], pet_scene.flowers[1]};
    chick_scene_bind_foreground(clouds, 2, plants, 4, scene_set_paused);
}

void pet_set_paused(bool paused)
{
    chick_scene_set_paused(paused);
}

void pet_enter_sleep(void) { chick_scene_force_sleep(); }   /* USB PET_SLEEP -> sit_sleep */
void pet_exit_sleep(void)  { chick_scene_force_wake(); }    /* USB PET_WAKE  -> surprise_wake */
pet_sleep_phase_t pet_get_sleep_phase(void) { return chick_scene_sleep_phase(); }

void pet_set_state(pet_state_t state)
{
    if (state == PET_STATE_SLEEP) chick_scene_force_sleep();
    else if (state == PET_STATE_IDLE) chick_scene_force_wake();
}

bool pet_play_happy_once(void) { return false; }
