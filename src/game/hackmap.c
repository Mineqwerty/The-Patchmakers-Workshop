#include "src/game/hackmap.h"
#include "sm64.h"
#include "game_init.h"
#include "area.h"
#include "level_update.h"
#include "object_list_processor.h"
#include "save_file.h"
#include "puppyprint.h"
#include "randomizer.h"
#include "cutscene.h"
#include "course_table.h"
#include "ingame_menu.h"
#include "include/behavior_data.h"

volatile u32 gHackMapBuffer[HMAP_END] __attribute__((aligned(16)));
static const char sHackMapHeader[16] = "HACKMAP BUFFER  ";

#define REPORT_WARP_BUFFER_SIZE 20
u32 hackmapReportWarpBuffer[REPORT_WARP_BUFFER_SIZE];
u32 hackmapWarpVerificationBuffer[REPORT_WARP_BUFFER_SIZE];

const BehaviorScript *sInteractibleWarpTypes[] = {
    bhvDoorWarp,                bhvStar,                   bhvExitPodiumWarp,          bhvWarp,
    bhvWarpPipe,                bhvFadingWarp,             bhvBooCage,

    bhvClcDoorWarp,             bhvWorkshopDoorWarp,       bhvHvhBook,    bhvCorrLift
};

const SurfaceType *sWarpSurfaceTypes[] = {
    SURFACE_WARP, SURFACE_VERTICAL_WIND, SURFACE_LOOK_UP_WARP, SURFACE_INSTANT_WARP_1B, 
    SURFACE_INSTANT_WARP_1C, SURFACE_INSTANT_WARP_1D, SURFACE_INSTANT_WARP_1E,

    SURFACE_GSS_CLOUD_WARP, SURFACE_TTC_WARP, SURFACE_RDR_WARP, SURFACE_STC_WARP, SURFACE_GSS_WARP,
    SURFACE_SS_WARP, SURFACE_CLC_WARP, SURFACE_TFP_WARP, SURFACE_EA_WARP
};

void hackmap_set_mario_level_data(void) {
    u32 levelWord;
    SET_BPARAM1(levelWord, gCurrLevelNum);
    SET_BPARAM2(levelWord, gCurrAreaIndex);
    gHackMapBuffer[HMAP_MARIO_LEVEL_DATA] = levelWord;
}

void hackmap_update_mario_level(u32 track_warp) {
    u32 levelWord;
    SET_BPARAM1(levelWord, GET_BPARAM1(gHackMapBuffer[HMAP_MARIO_LEVEL_DATA]));
    SET_BPARAM2(levelWord, GET_BPARAM2(gHackMapBuffer[HMAP_MARIO_LEVEL_DATA]));
    SET_BPARAM3(levelWord, track_warp != 0 ? 1 : 0);
    gHackMapBuffer[HMAP_MARIO_PREVIOUS_LEVEL_DATA] = levelWord;
    hackmap_set_mario_level_data();
}

void append_warp_to_report_buffer(u32 warp) {
    for (int i = 0; i < REPORT_WARP_BUFFER_SIZE; i++) {
        if (hackmapReportWarpBuffer[i] == 0) {
            hackmapReportWarpBuffer[i] = warp;
            break;
        }
    }
}

void hackmap_report_warp(struct ObjectWarpNode *objWarp) {
    u32 warpReport;
    SET_BPARAM1(warpReport, objWarp->node.id);
    SET_BPARAM2(warpReport, objWarp->node.destLevel);
    SET_BPARAM3(warpReport, objWarp->node.destArea);
    SET_BPARAM4(warpReport, objWarp->node.destNode);
    append_warp_to_report_buffer(warpReport);
}

void update_and_report_warps(void) {
    if (gHackMapBuffer[HMAP_REPORTED_WARP] == 0) {
        for (int i = 0; i < REPORT_WARP_BUFFER_SIZE; i++) {
            if (hackmapReportWarpBuffer[i] != 0) {
                gHackMapBuffer[HMAP_REPORTED_WARP] = hackmapReportWarpBuffer[i];
                hackmapReportWarpBuffer[i] = 0;
                break;
            }
        }
    }
}

void hackmap_init(void) {
    volatile char *hmap_header = (volatile char *) gHackMapBuffer;
    for (s32 i = 0; i < HMAP_END; i++) {
        gHackMapBuffer[i] = 0;
    }
    for (s32 i = 0; i < 16; i++) {
        hmap_header[i] = sHackMapHeader[i];
    }
}

void hackmap_loop(void) {
    update_and_report_warps();
}
