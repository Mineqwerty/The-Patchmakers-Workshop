#include <PR/ultratypes.h>

#include "sm64.h"
#include "area.h"
#include "audio/external.h"
#include "behavior_actions.h"
#include "behavior_data.h"
#include "camera.h"
#include "engine/graph_node.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "game_init.h"
#include "interaction.h"
#include "level_table.h"
#include "cutscene.h"
#include "level_update.h"
#include "main.h"
#include "mario.h"
#include "mario_actions_airborne.h"
#include "mario_actions_automatic.h"
#include "mario_actions_cutscene.h"
#include "mario_actions_moving.h"
#include "mario_actions_object.h"
#include "mario_actions_stationary.h"
#include "mario_actions_submerged.h"
#include "mario_misc.h"
#include "mario_step.h"
#include "memory.h"
#include "object_fields.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "print.h"
#include "save_file.h"
#include "sound_init.h"
#include "rumble_init.h"
#include "include/seq_ids.h"
#include "src/game/cutscene.h"
#include "audio/load.h"
#include "actors/group0.h"
#include "src/game/fb_effects.h"
#include "src/game/dma_scroll.h"
#include "levels/ssl/header.h"
#include "src/game/ingame_menu.h"


/**************************************************
 *                    ANIMATIONS                  *
 **************************************************/

u8 check_able_to_use_patch();

u32 patch_button_input(void) {
    return (gConfig.patchButtonAlternate == 1 ? R_TRIG : L_TRIG);
}

/**
 * Checks if Mario's animation has reached its end point.
 */
s32 is_anim_at_end(struct MarioState *m) {
    struct Object *marioObj = m->marioObj;

    return (marioObj->header.gfx.animInfo.animFrame + 1) == marioObj->header.gfx.animInfo.curAnim->loopEnd;
}

/**
 * Checks if Mario's animation has surpassed 2 frames before its end point.
 */
s32 is_anim_past_end(struct MarioState *m) {
    struct Object *marioObj = m->marioObj;

    return marioObj->header.gfx.animInfo.animFrame >= (marioObj->header.gfx.animInfo.curAnim->loopEnd - 2);
}

/**
 * Sets Mario's animation without any acceleration, running at its default rate.
 */
s16 set_mario_animation(struct MarioState *m, s32 targetAnimID) {
    struct Object *marioObj = m->marioObj;
    struct Animation *targetAnim = m->animList->bufTarget;

    if (load_patchable_table(m->animList, targetAnimID)) {
        targetAnim->values = (void *) VIRTUAL_TO_PHYSICAL((u8 *) targetAnim + (uintptr_t) targetAnim->values);
        targetAnim->index  = (void *) VIRTUAL_TO_PHYSICAL((u8 *) targetAnim + (uintptr_t) targetAnim->index);
    }

    if (marioObj->header.gfx.animInfo.animID != targetAnimID) {
        marioObj->header.gfx.animInfo.animID = targetAnimID;
        marioObj->header.gfx.animInfo.curAnim = targetAnim;
        marioObj->header.gfx.animInfo.animAccel = 0;
        marioObj->header.gfx.animInfo.animYTrans = m->animYTrans;

        if (targetAnim->flags & ANIM_FLAG_NO_ACCEL) {
            marioObj->header.gfx.animInfo.animFrame = targetAnim->startFrame;
        } else {
            if (targetAnim->flags & ANIM_FLAG_FORWARD) {
                marioObj->header.gfx.animInfo.animFrame = targetAnim->startFrame + 1;
            } else {
                marioObj->header.gfx.animInfo.animFrame = targetAnim->startFrame - 1;
            }
        }
    }

    return marioObj->header.gfx.animInfo.animFrame;
}

extern const struct Animation *const mario_anims[];

s16 set_custom_mario_animation(struct MarioState *m, s32 targetAnimID) {
    struct Object *o = m->marioObj;

    if (o->header.gfx.animInfo.animID != targetAnimID) {
        struct Animation **animPtrAddr = &mario_anims[targetAnimID];
        struct Animation **animSegmented = segmented_to_virtual(animPtrAddr);
        struct Animation *targetAnim = segmented_to_virtual(*animSegmented);

        o->header.gfx.animInfo.animID = targetAnimID;
        o->header.gfx.animInfo.curAnim = targetAnim;
        o->header.gfx.animInfo.animAccel = 0;
        o->header.gfx.animInfo.animYTrans = m->animYTrans;

        if (targetAnim->flags & ANIM_FLAG_NO_ACCEL) {
            o->header.gfx.animInfo.animFrame = targetAnim->startFrame;
        } else {
            if (targetAnim->flags & ANIM_FLAG_FORWARD) {
                o->header.gfx.animInfo.animFrame = targetAnim->startFrame + 1;
            } else {
                o->header.gfx.animInfo.animFrame = targetAnim->startFrame - 1;
            }
        }
    }

    return o->header.gfx.animInfo.animFrame;
}

s16 set_custom_mario_animation_with_accel(struct MarioState *m, s32 targetAnimID, s32 accel, u8 reverse) {
    struct Object *o = m->marioObj;

    if (o->header.gfx.animInfo.animID != targetAnimID) {
        struct Animation **animPtrAddr = &mario_anims[targetAnimID];
        struct Animation **animSegmented = segmented_to_virtual(animPtrAddr);
        struct Animation *targetAnim = segmented_to_virtual(*animSegmented);

        o->header.gfx.animInfo.animID = targetAnimID;
        o->header.gfx.animInfo.curAnim = targetAnim;
        o->header.gfx.animInfo.animYTrans = m->animYTrans;

        if (targetAnim->flags & ANIM_FLAG_NO_ACCEL) {
            o->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10);
        } else {
            if (reverse) {
                o->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10) + accel;
            } else {
                o->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10) - accel;
            }
        }

        o->header.gfx.animInfo.animFrame = (o->header.gfx.animInfo.animFrameAccelAssist >> 0x10);
    }

    o->header.gfx.animInfo.animAccel = accel;

    return o->header.gfx.animInfo.animFrame;
}

/**
 * Sets Mario's animation where the animation is sped up or
 * slowed down via acceleration.
 */
s16 set_mario_anim_with_accel(struct MarioState *m, s32 targetAnimID, s32 accel) {
    struct Object *marioObj = m->marioObj;
    struct Animation *targetAnim = m->animList->bufTarget;

    if (load_patchable_table(m->animList, targetAnimID)) {
        targetAnim->values = (void *) VIRTUAL_TO_PHYSICAL((u8 *) targetAnim + (uintptr_t) targetAnim->values);
        targetAnim->index = (void *) VIRTUAL_TO_PHYSICAL((u8 *) targetAnim + (uintptr_t) targetAnim->index);
    }

    if (marioObj->header.gfx.animInfo.animID != targetAnimID) {
        marioObj->header.gfx.animInfo.animID = targetAnimID;
        marioObj->header.gfx.animInfo.curAnim = targetAnim;
        marioObj->header.gfx.animInfo.animYTrans = m->animYTrans;

        if (targetAnim->flags & ANIM_FLAG_NO_ACCEL) {
            marioObj->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10);
        } else {
            if (targetAnim->flags & ANIM_FLAG_FORWARD) {
                marioObj->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10) + accel;
            } else {
                marioObj->header.gfx.animInfo.animFrameAccelAssist = (targetAnim->startFrame << 0x10) - accel;
            }
        }

        marioObj->header.gfx.animInfo.animFrame = (marioObj->header.gfx.animInfo.animFrameAccelAssist >> 0x10);
    }

    marioObj->header.gfx.animInfo.animAccel = accel;

    return marioObj->header.gfx.animInfo.animFrame;
}

/**
 * Sets the animation to a specific "next" frame from the frame given.
 */
void set_anim_to_frame(struct MarioState *m, s16 animFrame) {
    struct AnimInfo *animInfo = &m->marioObj->header.gfx.animInfo;
    struct Animation *curAnim = animInfo->curAnim;

    if (animInfo->animAccel) {
        if (curAnim->flags & ANIM_FLAG_FORWARD) {
            animInfo->animFrameAccelAssist = (animFrame << 0x10) + animInfo->animAccel;
        } else {
            animInfo->animFrameAccelAssist = (animFrame << 0x10) - animInfo->animAccel;
        }
    } else {
        if (curAnim->flags & ANIM_FLAG_FORWARD) {
            animInfo->animFrame = animFrame + 1;
        } else {
            animInfo->animFrame = animFrame - 1;
        }
    }
}

s32 is_anim_past_frame(struct MarioState *m, s16 animFrame) {
    s32 isPastFrame;
    s32 acceleratedFrame = animFrame << 0x10;
    struct AnimInfo *animInfo = &m->marioObj->header.gfx.animInfo;
    struct Animation *curAnim = animInfo->curAnim;

    if (animInfo->animAccel) {
        if (curAnim->flags & ANIM_FLAG_FORWARD) {
            isPastFrame =
                (animInfo->animFrameAccelAssist > acceleratedFrame)
                && (acceleratedFrame >= (animInfo->animFrameAccelAssist - animInfo->animAccel));
        } else {
            isPastFrame =
                (animInfo->animFrameAccelAssist < acceleratedFrame)
                && (acceleratedFrame <= (animInfo->animFrameAccelAssist + animInfo->animAccel));
        }
    } else {
        if (curAnim->flags & ANIM_FLAG_FORWARD) {
            isPastFrame = (animInfo->animFrame == (animFrame + 1));
        } else {
            isPastFrame = ((animInfo->animFrame + 1) == animFrame);
        }
    }

    return isPastFrame;
}

/**
 * Rotates the animation's translation into the global coordinate system
 * and returns the animation's flags.
 */
s16 find_mario_anim_flags_and_translation(struct Object *obj, s32 yaw, Vec3s translation) {
    f32 dx, dz;

    struct Animation *curAnim = (void *) obj->header.gfx.animInfo.curAnim;
    s16 animFrame = geo_update_animation_frame(&obj->header.gfx.animInfo, NULL);
    u16 *animIndex = segmented_to_virtual((void *) curAnim->index);
    s16 *animValues = segmented_to_virtual((void *) curAnim->values);

    f32 s = (f32) sins(yaw);
    f32 c = (f32) coss(yaw);

    dx = *(animValues + (retrieve_animation_index(animFrame, &animIndex))) / 4.0f;
    translation[1] = *(animValues + (retrieve_animation_index(animFrame, &animIndex))) / 4.0f;
    dz = *(animValues + (retrieve_animation_index(animFrame, &animIndex))) / 4.0f;

    translation[0] = ( dx * c) + (dz * s);
    translation[2] = (-dx * s) + (dz * c);

    return curAnim->flags;
}

/**
 * Updates Mario's position from his animation's translation.
 */
void update_mario_pos_for_anim(struct MarioState *m) {
    Vec3s translation;
    s16 flags;

    flags = find_mario_anim_flags_and_translation(m->marioObj, m->faceAngle[1], translation);

    if (flags & (ANIM_FLAG_HOR_TRANS | ANIM_FLAG_NO_TRANS)) {
        m->pos[0] += (f32) translation[0];
        m->pos[2] += (f32) translation[2];
    }

    if (flags & (ANIM_FLAG_VERT_TRANS | ANIM_FLAG_NO_TRANS)) {
        m->pos[1] += (f32) translation[1];
    }
}

/**
 * Finds the vertical translation from Mario's animation.
 */
s16 return_mario_anim_y_translation(struct MarioState *m) {
    Vec3s translation;
    find_mario_anim_flags_and_translation(m->marioObj, 0, translation);

    return translation[1];
}

/**************************************************
 *                      AUDIO                     *
 **************************************************/

/**
 * Plays a sound if if Mario doesn't have the flag being checked.
 */
void play_sound_if_no_flag(struct MarioState *m, u32 soundBits, u32 flags) {
    if (!(m->flags & flags)) {
        play_sound(soundBits, m->marioObj->header.gfx.cameraToObject);
        m->flags |= flags;
    }
}

/**
 * Plays a jump sound if one has not been played since the last action change.
 */
void play_mario_jump_sound(struct MarioState *m) {
    if (!(m->flags & MARIO_MARIO_SOUND_PLAYED)) {
        if (m->action == ACT_TRIPLE_JUMP) {
            play_sound(SOUND_MARIO_YAHOO_WAHA_YIPPEE + ((gAudioRandom % 5) << 16),
                       m->marioObj->header.gfx.cameraToObject);
        } else {
            play_sound(SOUND_MARIO_YAH_WAH_HOO + ((gAudioRandom % 3) << 16),
                       m->marioObj->header.gfx.cameraToObject);
        }
        m->flags |= MARIO_MARIO_SOUND_PLAYED;
    }
}

/**
 * Adjusts the volume/pitch of sounds from Mario's speed.
 */
void adjust_sound_for_speed(struct MarioState *m) {
    s32 absForwardVel = (m->forwardVel > 0.0f) ? m->forwardVel : -m->forwardVel;
    set_sound_moving_speed(SOUND_BANK_MOVING, (absForwardVel > 100) ? 100 : absForwardVel);
}

/**
 * Spawns particles if the step sound says to, then either plays a step sound or relevant other sound.
 */
void play_sound_and_spawn_particles(struct MarioState *m, u32 soundBits, u32 waveParticleType) {
    if (m->terrainSoundAddend == (SOUND_TERRAIN_WATER << 16)) {
        if (waveParticleType != 0) {
            m->particleFlags |= PARTICLE_SHALLOW_WATER_SPLASH;
        } else {
            m->particleFlags |= PARTICLE_SHALLOW_WATER_WAVE;
        }
    } else {
        if (m->terrainSoundAddend == (SOUND_TERRAIN_SAND << 16)) {
            m->particleFlags |= PARTICLE_DIRT;
        } else if (m->terrainSoundAddend == (SOUND_TERRAIN_SNOW << 16)) {
            m->particleFlags |= PARTICLE_SNOW;
        }
    }

    if ((m->flags & MARIO_METAL_CAP) || soundBits == SOUND_ACTION_UNSTUCK_FROM_GROUND
        || soundBits == SOUND_MARIO_PUNCH_HOO) {
        play_sound(soundBits, m->marioObj->header.gfx.cameraToObject);
    } else {
        play_sound(m->terrainSoundAddend + soundBits, m->marioObj->header.gfx.cameraToObject);
    }
}

/**
 * Plays an environmental sound if one has not been played since the last action change.
 */
void play_mario_action_sound(struct MarioState *m, u32 soundBits, u32 waveParticleType) {
    if (!(m->flags & MARIO_ACTION_SOUND_PLAYED)) {
        play_sound_and_spawn_particles(m, soundBits, waveParticleType);
        m->flags |= MARIO_ACTION_SOUND_PLAYED;
    }
}

/**
 * Plays a landing sound, accounting for metal cap.
 */
void play_mario_landing_sound(struct MarioState *m, u32 soundBits) {
    play_sound_and_spawn_particles(
        m, (m->flags & MARIO_METAL_CAP) ? SOUND_ACTION_METAL_LANDING : soundBits, 1);
}

/**
 * Plays a landing sound, accounting for metal cap. Unlike play_mario_landing_sound,
 * this function uses play_mario_action_sound, making sure the sound is only
 * played once per action.
 */
void play_mario_landing_sound_once(struct MarioState *m, u32 soundBits) {
    play_mario_action_sound(
        m, (m->flags & MARIO_METAL_CAP) ? SOUND_ACTION_METAL_LANDING : soundBits, 1);
}

/**
 * Plays a heavy landing (ground pound, etc.) sound, accounting for metal cap.
 */
void play_mario_heavy_landing_sound(struct MarioState *m, u32 soundBits) {
    play_sound_and_spawn_particles(
        m, (m->flags & MARIO_METAL_CAP) ? SOUND_ACTION_METAL_HEAVY_LANDING : soundBits, 1);
}

/**
 * Plays a heavy landing (ground pound, etc.) sound, accounting for metal cap.
 * Unlike play_mario_heavy_landing_sound, this function uses play_mario_action_sound,
 * making sure the sound is only played once per action.
 */
void play_mario_heavy_landing_sound_once(struct MarioState *m, u32 soundBits) {
    play_mario_action_sound(
        m, (m->flags & MARIO_METAL_CAP) ? SOUND_ACTION_METAL_HEAVY_LANDING : soundBits, 1);
}

/**
 * Plays action and Mario sounds relevant to what was passed into the function.
 */
void play_mario_sound(struct MarioState *m, s32 actionSound, s32 marioSound) {
    if (actionSound == SOUND_ACTION_TERRAIN_JUMP) {
        play_mario_action_sound(m, (m->flags & MARIO_METAL_CAP) ? (s32) SOUND_ACTION_METAL_JUMP
                                                                : (s32) SOUND_ACTION_TERRAIN_JUMP, 1);
    } else {
        play_sound_if_no_flag(m, actionSound, MARIO_ACTION_SOUND_PLAYED);
    }

    if (marioSound == 0) {
        play_mario_jump_sound(m);
    }

    if (marioSound != -1) {
        play_sound_if_no_flag(m, marioSound, MARIO_MARIO_SOUND_PLAYED);
    }
}

/**************************************************
 *                     ACTIONS                    *
 **************************************************/

/**
 * Sets Mario's other velocities from his forward speed.
 */
void mario_set_forward_vel(struct MarioState *m, f32 forwardVel) {
    m->forwardVel = forwardVel;

    m->slideVelX = sins(m->faceAngle[1]) * m->forwardVel;
    m->slideVelZ = coss(m->faceAngle[1]) * m->forwardVel;

    m->vel[0] = (f32) m->slideVelX;
    m->vel[2] = (f32) m->slideVelZ;
}

/**
 * Returns the slipperiness class of Mario's floor.
 */
s32 mario_get_floor_class(struct MarioState *m) {
    s32 floorClass;

    // The slide terrain type defaults to slide slipperiness.
    // This doesn't matter too much since normally the slide terrain
    // is checked for anyways.
    if ((m->area->terrainType & TERRAIN_MASK) == TERRAIN_SLIDE) {
        floorClass = SURFACE_CLASS_VERY_SLIPPERY;
    } else {
        floorClass = SURFACE_CLASS_DEFAULT;
    }

    if (m->floor != NULL) {
        switch (m->floor->type) {
            case SURFACE_NOT_SLIPPERY:
            case SURFACE_HARD_NOT_SLIPPERY:
            case SURFACE_SWITCH:
                floorClass = SURFACE_CLASS_NOT_SLIPPERY;
                break;

            case SURFACE_SLIPPERY:
            case SURFACE_NOISE_SLIPPERY:
            case SURFACE_HARD_SLIPPERY:
            case SURFACE_NO_CAM_COL_SLIPPERY:
                floorClass = SURFACE_CLASS_SLIPPERY;
                break;

            case SURFACE_SUPER_SLIPPERY:
            case SURFACE_VERY_SLIPPERY:
             case SURFACE_VERY_SLIPPERY_MUD:
            case SURFACE_ICE:
            case SURFACE_HARD_VERY_SLIPPERY:
            case SURFACE_NOISE_VERY_SLIPPERY_73:
            case SURFACE_NOISE_VERY_SLIPPERY_74:
            case SURFACE_NOISE_VERY_SLIPPERY:
            case SURFACE_NO_CAM_COL_VERY_SLIPPERY:
                floorClass = SURFACE_CLASS_VERY_SLIPPERY;
                break;
        }
    }

    // Crawling allows Mario to not slide on certain steeper surfaces.
    if (m->action == ACT_CRAWLING && m->floorNormal[1] > 0.5f && floorClass == SURFACE_CLASS_DEFAULT) {
        floorClass = SURFACE_CLASS_NOT_SLIPPERY;
    }

    return floorClass;
}

// clang-format off
s8 sTerrainSounds[7][6] = {
    // default,              hard,                 slippery,
    // very slippery,        noisy default,        noisy slippery
    { SOUND_TERRAIN_DEFAULT, SOUND_TERRAIN_STONE,  SOUND_TERRAIN_GRASS,
      SOUND_TERRAIN_GRASS,   SOUND_TERRAIN_GRASS,  SOUND_TERRAIN_DEFAULT }, // TERRAIN_GRASS
    { SOUND_TERRAIN_STONE,   SOUND_TERRAIN_STONE,  SOUND_TERRAIN_STONE,
      SOUND_TERRAIN_STONE,   SOUND_TERRAIN_GRASS,  SOUND_TERRAIN_GRASS }, // TERRAIN_STONE
    { SOUND_TERRAIN_SNOW,    SOUND_TERRAIN_ICE,    SOUND_TERRAIN_SNOW,
      SOUND_TERRAIN_ICE,     SOUND_TERRAIN_STONE,  SOUND_TERRAIN_STONE }, // TERRAIN_SNOW
    { SOUND_TERRAIN_SAND,    SOUND_TERRAIN_STONE,  SOUND_TERRAIN_SAND,
      SOUND_TERRAIN_SAND,    SOUND_TERRAIN_STONE,  SOUND_TERRAIN_STONE }, // TERRAIN_SAND
    { SOUND_TERRAIN_SPOOKY,  SOUND_TERRAIN_SPOOKY, SOUND_TERRAIN_SPOOKY,
      SOUND_TERRAIN_SPOOKY,  SOUND_TERRAIN_STONE,  SOUND_TERRAIN_STONE }, // TERRAIN_SPOOKY
    { SOUND_TERRAIN_DEFAULT, SOUND_TERRAIN_STONE,  SOUND_TERRAIN_GRASS,
      SOUND_TERRAIN_ICE,     SOUND_TERRAIN_STONE,  SOUND_TERRAIN_ICE }, // TERRAIN_WATER
    { SOUND_TERRAIN_STONE,   SOUND_TERRAIN_STONE,  SOUND_TERRAIN_STONE,
      SOUND_TERRAIN_STONE,   SOUND_TERRAIN_ICE,    SOUND_TERRAIN_ICE }, // TERRAIN_SLIDE
};
// clang-format on

/**
 * Computes a value that should be added to terrain sounds before playing them.
 * This depends on surfaces and terrain.
 */
u32 mario_get_terrain_sound_addend(struct MarioState *m) {
    s16 floorSoundType;
    s16 terrainType = m->area->terrainType & TERRAIN_MASK;
    s32 ret = SOUND_TERRAIN_DEFAULT << 16;
    s32 floorType;

    if (m->floor != NULL) {
        floorType = m->floor->type;

        if ((gCurrLevelNum != LEVEL_LLL) && (m->floorHeight < (m->waterLevel - 10))) {
            // Water terrain sound, excluding LLL since it uses water in the volcano.
            ret = SOUND_TERRAIN_WATER << 16;
        } else if (SURFACE_IS_QUICKSAND(floorType)) {
            ret = SOUND_TERRAIN_SAND << 16;
        } else if (m->floor->type == SURFACE_SKYBRIDGE) {
            ret = SOUND_TERRAIN_SQUISHY << 16;
        }   else if (m->floor->type == SURFACE_LEAVES) {
            ret = SOUND_TERRAIN_LEAF << 16;
        }   else if (m->floor->type == SURFACE_VERY_SLIPPERY_MUD || m->floor->type == SURFACE_MUD|| m->floor->type == SURFACE_STICKY_MUD) {
            ret = SOUND_TERRAIN_MUD << 16;
        }  else {
            switch (floorType) {
                default:
                    floorSoundType = 0;
                    break;

                case SURFACE_NOT_SLIPPERY:
                case SURFACE_HARD:
                case SURFACE_HARD_NOT_SLIPPERY:
                case SURFACE_LESS_BLIZZARD:
                case SURFACE_SWITCH:
                    floorSoundType = 1;
                    break;

                case SURFACE_SLIPPERY:
                case SURFACE_HARD_SLIPPERY:
                case SURFACE_NO_CAM_COL_SLIPPERY:
                    floorSoundType = 2;
                    break;

                case SURFACE_SUPER_SLIPPERY:
                case SURFACE_VERY_SLIPPERY:
                case SURFACE_ICE:
                case SURFACE_HARD_VERY_SLIPPERY:
                case SURFACE_NOISE_VERY_SLIPPERY_73:
                case SURFACE_NOISE_VERY_SLIPPERY_74:
                case SURFACE_NOISE_VERY_SLIPPERY:
                case SURFACE_NO_CAM_COL_VERY_SLIPPERY:
                    floorSoundType = 3;
                    break;

                case SURFACE_NOISE_DEFAULT:
                    floorSoundType = 4;
                    break;

                case SURFACE_NOISE_SLIPPERY:
                    floorSoundType = 5;
                    break;
            }

            ret = sTerrainSounds[terrainType][floorSoundType] << 16;
        }
    }

    return ret;
}

/**
 * Determines if Mario is facing "downhill."
 */
s32 mario_facing_downhill(struct MarioState *m, s32 turnYaw) {
    // Forces Mario to do a belly slide rather than a butt slide when on a super slippery floor, no matter his angle, so that the player can't jump.
    if (m->floor && m->floor->type == SURFACE_SUPER_SLIPPERY)
        return FALSE;

    s16 faceAngleYaw = m->faceAngle[1];

    // This is never used in practice, as turnYaw is
    // always passed as zero.
    if (turnYaw && m->forwardVel < 0.0f) {
        faceAngleYaw += 0x8000;
    }

    faceAngleYaw = m->floorYaw - faceAngleYaw;

    return (-0x4000 < faceAngleYaw) && (faceAngleYaw < 0x4000);
}

/**
 * Determines if a surface is slippery based on the surface class.
 */
u32 mario_floor_is_slippery(struct MarioState *m) {
    f32 normY;

    if (((m->area->terrainType & TERRAIN_MASK) == TERRAIN_SLIDE  && m->floorNormal[1] < COS1) || (m->floor->type == SURFACE_SUPER_SLIPPERY)) {
        return TRUE;
    }

    switch (mario_get_floor_class(m)) {
        case SURFACE_CLASS_VERY_SLIPPERY: normY = COS10; break;
        case SURFACE_CLASS_SLIPPERY:      normY = COS20; break;
        default:                          normY = COS38; break;
        case SURFACE_CLASS_NOT_SLIPPERY:  normY = 0.0f;  break;
    }

    return m->floorNormal[1] <= normY;
}

/**
 * Determines if a surface is a slope based on the surface class.
 */
s32 mario_floor_is_slope(struct MarioState *m) {
    f32 normY;

    if (((m->area->terrainType & TERRAIN_MASK) == TERRAIN_SLIDE
        && m->floorNormal[1] < COS1) || (m->floor->type == SURFACE_SUPER_SLIPPERY)) {
        return TRUE;
    }

    switch (mario_get_floor_class(m)) {
        case SURFACE_CLASS_VERY_SLIPPERY: normY = COS5;  break;
        case SURFACE_CLASS_SLIPPERY:      normY = COS10; break;
        default:                          normY = COS15; break;
        case SURFACE_CLASS_NOT_SLIPPERY:  normY = COS20; break;
    }

    return m->floorNormal[1] <= normY;
}

/**
 * Determines if a surface is steep based on the surface class.
 */
s32 mario_floor_is_steep(struct MarioState *m) {
    f32 normY;
    if (m->floor->type == SURFACE_SUPER_SLIPPERY)
        return TRUE;

#ifdef JUMP_KICK_FIX
    if (m->floor->type == SURFACE_NOT_SLIPPERY) {
        return FALSE;
    }
#endif

    // Interestingly, this function does not check for the
    // slide terrain type. This means that steep behavior persists for
    // non-slippery and slippery surfaces.
    // This does not matter in vanilla game practice.
    if (!mario_facing_downhill(m, FALSE)) {
        switch (mario_get_floor_class(m)) {
            case SURFACE_CLASS_VERY_SLIPPERY: normY = COS15; break;
            case SURFACE_CLASS_SLIPPERY:      normY = COS20; break;
            default:                          normY = COS30; break;
            case SURFACE_CLASS_NOT_SLIPPERY:  normY = COS30; break;
        }

        return m->floorNormal[1] <= normY;
    }

    return FALSE;
}

/**
 * Finds the floor height relative from Mario given polar displacement.
 */
f32 find_floor_height_relative_polar(struct MarioState *m, s16 angleFromMario, f32 distFromMario) {
    struct Surface *floor;

    f32 y = sins(m->faceAngle[1] + angleFromMario) * distFromMario;
    f32 x = coss(m->faceAngle[1] + angleFromMario) * distFromMario;

    return find_floor(m->pos[0] + y, m->pos[1] + 100.0f, m->pos[2] + x, &floor);
}

extern f32 get_floor_height_at_location(s32, s32, struct Surface *);

/**
 * Returns the slope of the floor based off points around Mario.
 */
s16 find_floor_slope(struct MarioState *m, s16 yawOffset) {
    struct Surface *floor = m->floor;
    f32 forwardFloorY, backwardFloorY;
    f32 forwardYDelta, backwardYDelta;
    s16 result;

    f32 x = sins(m->faceAngle[1] + yawOffset) * 5.0f;
    f32 z = coss(m->faceAngle[1] + yawOffset) * 5.0f;
#ifdef FAST_FLOOR_ALIGN
    if (absf(m->forwardVel) > FAST_FLOOR_ALIGN) {
        forwardFloorY  = get_floor_height_at_location(m->pos[0] + x, m->pos[2] + z, floor);
        backwardFloorY = get_floor_height_at_location(m->pos[0] - x, m->pos[2] - z, floor);
    } else {
        forwardFloorY  = find_floor(m->pos[0] + x, m->pos[1] + 100.0f, m->pos[2] + z, &floor);
        if (floor == NULL)  forwardFloorY = m->floorHeight; // handle OOB slopes
        backwardFloorY = find_floor(m->pos[0] - x, m->pos[1] + 100.0f, m->pos[2] - z, &floor);
        if (floor == NULL) backwardFloorY = m->floorHeight; // handle OOB slopes
    }
#else
    forwardFloorY  = find_floor(m->pos[0] + x, m->pos[1] + 100.0f, m->pos[2] + z, &floor);
    if (floor == NULL)  forwardFloorY = m->floorHeight; // handle OOB slopes
    backwardFloorY = find_floor(m->pos[0] - x, m->pos[1] + 100.0f, m->pos[2] - z, &floor);
    if (floor == NULL) backwardFloorY = m->floorHeight; // handle OOB slopes
#endif

    forwardYDelta = forwardFloorY - m->pos[1];
    backwardYDelta = m->pos[1] - backwardFloorY;

    if (sqr(forwardYDelta) < sqr(backwardYDelta)) {
        result = atan2s(5.0f, forwardYDelta);
    } else {
        result = atan2s(5.0f, backwardYDelta);
    }

    return result;
}

Bool32 set_mario_wall(struct MarioState *m, struct Surface *wall) {
    if (m->wall != wall) {
        m->wall = wall;
        if (m->wall != NULL) m->wallYaw = SURFACE_YAW(wall);
    }
    return (m->wall != NULL);
}

Bool32 set_mario_ceil(struct MarioState *m, struct Surface *ceil, f32 ceilHeight) {
    if (m->ceil != ceil) {
        m->ceil = ceil;
        if (m->ceil != NULL) m->ceilYaw = SURFACE_YAW(ceil);
    }
    m->ceilHeight = ceilHeight;
    return (m->ceil != NULL);
}

Bool32 set_mario_floor(struct MarioState *m, struct Surface *floor, f32 floorHeight) {

    if (m->floor != &gWaterSurfacePseudoFloor && m->floorHeight < m->waterLevel && m->equippedPatch == PATCH_CHILLSTEP && !((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED)) {
        m->floor = &gWaterSurfacePseudoFloor;
        if (m->floor != NULL) m->floorYaw = SURFACE_YAW(floor);
        get_surface_normal(m->floorNormal, m->floor);
        m->floorHeight = m->waterLevel;
        //m->floor->originOffset = -m->waterLevel;
    }
    else {

    if (m->floor != floor) {
        m->floor = floor;
        if (m->floor != NULL) m->floorYaw = SURFACE_YAW(floor);
    }
    get_surface_normal(m->floorNormal, floor);
    m->floorHeight = floorHeight;
    }
    return (m->floor != NULL);
}

/**
 * Adjusts Mario's camera and sound based on his action status.
 */
void update_mario_sound_and_camera(struct MarioState *m) {
    u32 action = m->action;
    s32 camPreset = m->area->camera->mode;

    if (action == ACT_FIRST_PERSON) {
        raise_background_noise(2);
        gCameraMovementFlags &= ~CAM_MOVE_C_UP_MODE;
        // Go back to the last camera mode
        set_camera_mode(m->area->camera, -1, 1);
    } else if (action == ACT_SLEEPING) {
        raise_background_noise(2);
    }

    if (!(action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER)) && (camPreset == DEEP_WATER_CAMERA_MODE || camPreset == WATER_SURFACE_CAMERA_MODE)) {
        set_camera_mode(m->area->camera, m->area->camera->defMode, 1);
    }
}

/**
 * Transitions Mario to a steep jump action.
 */
void set_steep_jump_action(struct MarioState *m) {
    m->marioObj->oMarioSteepJumpYaw = m->faceAngle[1];

    if (m->forwardVel > 0.0f) {
        //! ((s16)0x8000) has undefined behavior. Therefore, this downcast has
        // undefined behavior if m->floorYaw >= 0.
        s16 angleTemp = m->floorYaw + 0x8000;
        s16 faceAngleTemp = m->faceAngle[1] - angleTemp;

        f32 y = sins(faceAngleTemp) * m->forwardVel;
        f32 x = coss(faceAngleTemp) * m->forwardVel * 0.75f;

        m->forwardVel = sqrtf(sqr(y) + sqr(x));
        m->faceAngle[1] = atan2s(x, y) + angleTemp;
    }

    drop_and_set_mario_action(m, ACT_STEEP_JUMP, 0);
}

/**
 * Sets Mario's vertical speed from his forward speed.
 */
void set_mario_y_vel_based_on_fspeed(struct MarioState *m, f32 initialVelY, f32 multiplier) {
    // get_additive_y_vel_for_jumps is always 0 and a stubbed function.
    // It was likely trampoline related based on code location.
    m->vel[1] = initialVelY + get_additive_y_vel_for_jumps() + m->forwardVel * multiplier;

    if (m->squishTimer != 0 || m->quicksandDepth > 1.0f) {
        m->vel[1] *= 0.5f;
    }
}

/**
 * Transitions for a variety of airborne actions.
 */
u32 set_mario_action_airborne(struct MarioState *m, u32 action, u32 actionArg) {
    f32 forwardVel;

    if ((m->squishTimer != 0 || m->quicksandDepth >= 1.0f)
        && (action == ACT_DOUBLE_JUMP || action == ACT_TWIRLING)) {
        action = ACT_JUMP;
    }

    if (action == ACT_TWIRLING) {
        m->actionArg = actionArg;
    }

    u8 jumpStart = 1;

    switch (action) {
        case ACT_DOUBLE_JUMP:
            set_mario_y_vel_based_on_fspeed(m, 52.0f, 0.25f);
            m->forwardVel *= 0.8f;
            break;

        case ACT_BACKFLIP:
            m->marioObj->header.gfx.animInfo.animID = -1;
            m->forwardVel = -16.0f;
            set_mario_y_vel_based_on_fspeed(m, 62.0f, 0.0f);
            break;

        case ACT_TRIPLE_JUMP:
            set_mario_y_vel_based_on_fspeed(m, 69.0f, 0.0f);
            m->forwardVel *= 0.8f;
            break;

        case ACT_FLYING_TRIPLE_JUMP:
            set_mario_y_vel_based_on_fspeed(m, 82.0f, 0.0f);
            break;

        case ACT_WATER_JUMP:
        case ACT_HOLD_WATER_JUMP:
            if (actionArg == 0) {
                set_mario_y_vel_based_on_fspeed(m, 42.0f, 0.0f);
            }
            break;
        case ACT_MARINE_PATCH_SPIN:
            set_mario_y_vel_based_on_fspeed(m, 60.0f, 0.0f);
        break;

        case ACT_BURNING_JUMP:
            m->vel[1] = 31.5f;
            m->forwardVel = 8.0f;
            break;

        case ACT_RIDING_SHELL_JUMP:
            set_mario_y_vel_based_on_fspeed(m, 42.0f, 0.25f);
            break;

        case ACT_JUMP:
        case ACT_HOLD_JUMP:
            m->marioObj->header.gfx.animInfo.animID = -1;
            set_mario_y_vel_based_on_fspeed(m, 42.0f, 0.25f);
            m->forwardVel *= 0.8f;
            break;

        case ACT_WALL_KICK_AIR:
        case ACT_TOP_OF_POLE_JUMP:
            set_mario_y_vel_based_on_fspeed(m, 62.0f, 0.0f);
            if (m->forwardVel < 24.0f) {
                m->forwardVel = 24.0f;
            }
            m->wallKickTimer = 0;
            break;

        case ACT_SIDE_FLIP:
            set_mario_y_vel_based_on_fspeed(m, 62.0f, 0.0f);
            m->forwardVel = 8.0f;
            m->faceAngle[1] = m->intendedYaw;
            break;

        case ACT_STEEP_JUMP:
            m->marioObj->header.gfx.animInfo.animID = -1;
            set_mario_y_vel_based_on_fspeed(m, 42.0f, 0.25f);
            m->faceAngle[0] = -0x2000;
            break;

        case ACT_LAVA_BOOST:
            m->vel[1] = 84.0f;
            if (actionArg == 0) {
                m->forwardVel = 0.0f;
            }
            break;

        case ACT_DIVE:
            if ((forwardVel = m->forwardVel + 15.0f) > 48.0f) {
                forwardVel = 48.0f;
            }
            mario_set_forward_vel(m, forwardVel);
            break;

        case ACT_LONG_JUMP:
            m->marioObj->header.gfx.animInfo.animID = -1;
            set_mario_y_vel_based_on_fspeed(m, 30.0f, 0.0f);
            m->marioObj->oMarioLongJumpIsSlow = m->forwardVel > 16.0f ? FALSE : TRUE;

            //! (BLJ's) This properly handles long jumps from getting forward speed with
            //  too much velocity, but misses backwards longs allowing high negative speeds.
            if ((m->forwardVel *= 1.5f) > 48.0f) {
                m->forwardVel = 48.0f;
            }
            break;

        case ACT_SLIDE_KICK:
            m->vel[1] = 12.0f;
            if (m->forwardVel < 32.0f) {
                m->forwardVel = 32.0f;
            }
            break;

        case ACT_JUMP_KICK:
            m->vel[1] = 20.0f;
            break;

        case ACT_BREEZE_PATCH_BOUNCING:
            if (m->actionArg == 3) {
                m->vel[1] = 45.0f;
            }
            else {
                m->vel[1] = 30.0f;
            }
            
            break;

            case ACT_MARINE_PATCH_AIRBORNE:
            if (m->action == ACT_TURNING_AROUND || m->action == ACT_FINISH_TURNING_AROUND) {
                m->forwardVel = 40.0f;
            }
            break;

        default:
            jumpStart = 0;
        break;
    }

    if (m->curPatch == PATCH_SHADOWCHOMP 
        && jumpStart
        && action != ACT_DIVE
        && action != ACT_SLIDE_KICK
        && action != ACT_JUMP_KICK) {
        m->vel[1] *= 2;
        m->curPatch = 0;
        m->patchTimer = 0;

        if (gCurrLevelNum == LEVEL_BBH && gCurrAreaIndex == 1) {
            m->overrideGravity = 1;
        }

        if (m->patchChildObj && obj_has_behavior(m->patchChildObj, bhvShadowChompHead)) {
            m->patchChildObj->oAction = 2;
        }
        play_sound(SOUND_OBJ_PIRANHA_PLANT_APPEAR, m->pos);
        
        for (int i = 0; i < 10; i++) {
                struct Object *shadowSmoke = spawn_object_relative(0, random_u16()%200 - 100, random_u16()%10 + 10, random_u16()%200 - 100, 
                    m->marioObj, MODEL_FIRE_SMOKE, bhvShadowchompParticle);
                
                SET_BPARAM1(shadowSmoke->oBehParams, 2);
                shadowSmoke->oVelY = ((random_u16() % 8) - 3 + gMarioState->vel[1]);
                shadowSmoke->oMoveAngleYaw = gMarioState->faceAngle[1] + (random_u16() % 200 - 100);
                shadowSmoke->oForwardVel = (random_u16() % 8) - 3 + gMarioState->forwardVel;
            }
    }

    if (m->equippedPatch == PATCH_MARINE && gCurrLevelNum == LEVEL_SL && jumpStart) {
        //marine patch has secret jump and speed bonuses in EA
        m->vel[1] *= 1.3f;
        m->forwardVel *= 1.3f;
    }

    m->peakHeight = m->pos[1];
    m->flags |= MARIO_JUMPING;

    return action;
}

/**
 * Transitions for a variety of moving actions.
 */
u32 set_mario_action_moving(struct MarioState *m, u32 action, UNUSED u32 actionArg) {
    s16 floorClass = mario_get_floor_class(m);
    f32 forwardVel = m->forwardVel;
    f32 mag = MIN(m->intendedMag, 8.0f);

    switch (action) {
        case ACT_WALKING:
            if (floorClass != SURFACE_CLASS_VERY_SLIPPERY) {
                if (0.0f <= forwardVel && forwardVel < mag) {
                    m->forwardVel = mag;
                }
            }

            m->marioObj->oMarioWalkingPitch = 0;
            break;

        case ACT_HOLD_WALKING:
            if (0.0f <= forwardVel && forwardVel < mag / 2.0f) {
                m->forwardVel = mag / 2.0f;
            }
            break;

        case ACT_BEGIN_SLIDING:
            if (mario_facing_downhill(m, FALSE)) {
                action = ACT_BUTT_SLIDE;
            } else {
                action = ACT_STOMACH_SLIDE;
            }
            break;

        case ACT_HOLD_BEGIN_SLIDING:
            if (mario_facing_downhill(m, FALSE)) {
                action = ACT_HOLD_BUTT_SLIDE;
            } else {
                action = ACT_HOLD_STOMACH_SLIDE;
            }
            break;
    }

    return action;
}

/**
 * Transition for certain submerged actions, which is actually just the metal jump actions.
 */
u32 set_mario_action_submerged(struct MarioState *m, u32 action, UNUSED u32 actionArg) {
    if (action == ACT_METAL_WATER_JUMP || action == ACT_HOLD_METAL_WATER_JUMP) {
        m->vel[1] = 32.0f;
    }

    return action;
}

/**
 * Transitions for a variety of cutscene actions.
 */
u32 set_mario_action_cutscene(struct MarioState *m, u32 action, UNUSED u32 actionArg) {
    switch (action) {
        case ACT_EMERGE_FROM_PIPE:
            m->vel[1] = 52.0f;
            break;

        case ACT_FALL_AFTER_STAR_GRAB:
            mario_set_forward_vel(m, 0.0f);
            break;

        case ACT_SPAWN_SPIN_AIRBORNE:
            mario_set_forward_vel(m, 2.0f);
            break;

        case ACT_SPECIAL_EXIT_AIRBORNE:
        case ACT_SPECIAL_DEATH_EXIT:
            m->vel[1] = 64.0f;
            break;
    }

    return action;
}

/**
 * Puts Mario into a given action, putting Mario through the appropriate
 * specific function if needed.
 */
u32 set_mario_action(struct MarioState *m, u32 action, u32 actionArg) {
    switch (action & ACT_GROUP_MASK) {
        case ACT_GROUP_MOVING:    action = set_mario_action_moving(   m, action, actionArg); break;
        case ACT_GROUP_AIRBORNE:  action = set_mario_action_airborne( m, action, actionArg); break;
        case ACT_GROUP_SUBMERGED: action = set_mario_action_submerged(m, action, actionArg); break;
        case ACT_GROUP_CUTSCENE:  action = set_mario_action_cutscene( m, action, actionArg); break;
    }

    // Resets the sound played flags, meaning Mario can play those sound types again.
    m->flags &= ~(MARIO_ACTION_SOUND_PLAYED | MARIO_MARIO_SOUND_PLAYED);

    if (!(m->action & ACT_FLAG_AIR)) {
        m->flags &= ~MARIO_FALL_SOUND_PLAYED;
    }

    // Initialize the action information.
    m->prevAction = m->action;
    m->action = action;
    m->actionArg = actionArg;
    m->actionState = 0;
    m->actionTimer = 0;

    return TRUE;
}

/**
 * Puts Mario into a specific jumping action from a landing action.
 */
s32 set_jump_from_landing(struct MarioState *m) {
    if (m->quicksandDepth >= 11.0f) {
        if (m->heldObj == NULL) {
            return set_mario_action(m, ACT_QUICKSAND_JUMP_LAND, 0);
        } else {
            return set_mario_action(m, ACT_HOLD_QUICKSAND_JUMP_LAND, 0);
        }
    }

    if (mario_floor_is_steep(m)) {
        set_steep_jump_action(m);
    } else {
        if ((m->doubleJumpTimer == 0) || (m->squishTimer != 0)) {
            set_mario_action(m, ACT_JUMP, 0);
        } else {
            switch (m->prevAction) {
                case ACT_JUMP_LAND:
                    set_mario_action(m, ACT_DOUBLE_JUMP, 0);
                    break;

                case ACT_FREEFALL_LAND:
                    set_mario_action(m, ACT_DOUBLE_JUMP, 0);
                    break;

                case ACT_SIDE_FLIP_LAND_STOP:
                    set_mario_action(m, ACT_DOUBLE_JUMP, 0);
                    break;

                case ACT_DOUBLE_JUMP_LAND:
                    // If Mario has a wing cap, he ignores the typical speed
                    // requirement for a triple jump.
                    if (m->flags & MARIO_WING_CAP) {
                        set_mario_action(m, ACT_FLYING_TRIPLE_JUMP, 0);
                    } else if (m->forwardVel > 20.0f) {
                        set_mario_action(m, ACT_TRIPLE_JUMP, 0);
                    } else {
                        set_mario_action(m, ACT_JUMP, 0);
                    }
                    break;

                default:
                    set_mario_action(m, ACT_JUMP, 0);
                    break;
            }
        }
    }

    m->doubleJumpTimer = 0;

    return TRUE;
}

/**
 * Puts Mario in a given action, as long as it is not overruled by
 * either a quicksand or steep jump.
 */
s32 set_jumping_action(struct MarioState *m, u32 action, u32 actionArg) {
    if (m->quicksandDepth >= 11.0f) {
        // Checks whether Mario is holding an object or not.
        if (m->heldObj == NULL) {
            return set_mario_action(m, ACT_QUICKSAND_JUMP_LAND, 0);
        } else {
            return set_mario_action(m, ACT_HOLD_QUICKSAND_JUMP_LAND, 0);
        }
    }

    if (mario_floor_is_steep(m)) {
        set_steep_jump_action(m);
    } else {
        set_mario_action(m, action, actionArg);
    }

    return TRUE;
}

/**
 * Drop anything Mario is holding and set a new action.
 */
s32 drop_and_set_mario_action(struct MarioState *m, u32 action, u32 actionArg) {
    mario_stop_riding_and_holding(m);

    return set_mario_action(m, action, actionArg);
}

/**
 * Increment Mario's hurt counter and set a new action.
 */
s32 hurt_and_set_mario_action(struct MarioState *m, u32 action, u32 actionArg, s16 hurtCounter) {
    m->hurtCounter = hurtCounter;

    return set_mario_action(m, action, actionArg);
}

/**
 * Checks a variety of inputs for common transitions between many different
 * actions. A common variant of the below function.
 */
s32 check_common_action_exits(struct MarioState *m) {
    if (m->input & INPUT_A_PRESSED) {
        return set_mario_action(m, ACT_JUMP, 0);
    }
    if (m->input & INPUT_OFF_FLOOR) {
        return set_mario_action(m, ACT_FREEFALL, 0);
    }
    if (m->input & INPUT_NONZERO_ANALOG) {
        return set_mario_action(m, ACT_WALKING, 0);
    }
    if (m->input & INPUT_ABOVE_SLIDE) {
        return set_mario_action(m, ACT_BEGIN_SLIDING, 0);
    }

    return FALSE;
}

/**
 * Checks a variety of inputs for common transitions between many different
 * object holding actions. A holding variant of the above function.
 */
s32 check_common_hold_action_exits(struct MarioState *m) {
    if (m->input & INPUT_A_PRESSED     ) return set_mario_action(m, ACT_HOLD_JUMP,          0);
    if (m->input & INPUT_OFF_FLOOR     ) return set_mario_action(m, ACT_HOLD_FREEFALL,      0);
    if (m->input & INPUT_NONZERO_ANALOG) return set_mario_action(m, ACT_HOLD_WALKING,       0);
    if (m->input & INPUT_ABOVE_SLIDE   ) return set_mario_action(m, ACT_HOLD_BEGIN_SLIDING, 0);
    return FALSE;
}

/**
 * Transitions Mario from a submerged action to a walking action.
 */
s32 transition_submerged_to_walking(struct MarioState *m) {
    set_camera_mode(m->area->camera, m->area->camera->defMode, 1);

    vec3_zero(m->angleVel);

    if (m->heldObj == NULL) {
        return set_mario_action(m, ACT_WALKING, 0);
    } else {
        return set_mario_action(m, ACT_HOLD_WALKING, 0);
    }
}

/**
 * Transitions Mario from a submerged action to an airborne action.
 * You may want to change these actions to fit your hack
 */
s32 transition_submerged_to_airborne(struct MarioState *m) {
    set_camera_mode(m->area->camera, m->area->camera->defMode, 1);

    vec3_zero(m->angleVel);

    if (m->heldObj == NULL) {
        if (m->input & INPUT_A_DOWN) return set_mario_action(m, ACT_DIVE, 0);
        else return set_mario_action(m, ACT_FREEFALL, 0);
    } else {
        if (m->input & INPUT_A_DOWN) return set_mario_action(m, ACT_HOLD_JUMP, 0);
        else return set_mario_action(m, ACT_HOLD_FREEFALL, 0);
    }
}

/**
 * This is the transition function typically for entering a submerged action for a
 * non-submerged action. This also applies the water surface camera preset.
 */
s32 set_water_plunge_action(struct MarioState *m) {
    m->forwardVel = m->forwardVel / 4.0f;
    m->vel[1] = m->vel[1] / 2.0f;

#ifdef WATER_PLUNGE_UPWARP
    m->pos[1] = m->waterLevel - 100;
#endif

    

    vec3_zero(m->angleVel);

    if (!(m->action & ACT_FLAG_DIVING) && m->action != ACT_MARINE_PATCH_AIRBORNE) {
        m->faceAngle[0] = 0;
    }

    if (m->area->camera->mode != WATER_SURFACE_CAMERA_MODE) {
        set_camera_mode(m->area->camera, WATER_SURFACE_CAMERA_MODE, 1);
    }
    if (m->action == ACT_MARINE_PATCH_AIRBORNE) {
        m->faceAngle[0] = -0x4000;
        m->vel[1] *= 0.75f;
        play_sound(SOUND_ACTION_WATER_PLUNGE, m->marioObj->header.gfx.cameraToObject);

        m->particleFlags |= PARTICLE_WATER_SPLASH;
        m->particleFlags |= PARTICLE_PLUNGE_BUBBLE;
        return set_mario_action(m, ACT_MARINE_PATCH_SPIN, 0);
    }
    else {
        m->faceAngle[2] = 0;
        return set_mario_action(m, ACT_WATER_PLUNGE, 0);
    }

    
    
}

/**
 * These are the scaling values for the x and z axis for Mario
 * when he is close to unsquishing.
 */
u8 sSquishScaleOverTime[16] = { 0x46, 0x32, 0x32, 0x3C, 0x46, 0x50, 0x50, 0x3C,
                                0x28, 0x14, 0x14, 0x1E, 0x32, 0x3C, 0x3C, 0x28 };

/**
 * Applies the squish to Mario's model via scaling.
 */
void squish_mario_model(struct MarioState *m) {
    if (m->squishTimer != 0xFF) {
        // If no longer squished, scale back to default.
        if (m->squishTimer == 0) {
            vec3f_set(m->marioObj->header.gfx.scale, 1.0f, 1.0f, 1.0f);
        }
        // If timer is less than 16, rubber-band Mario's size scale up and down.
        else if (m->squishTimer <= 16) {
            m->squishTimer -= 1;

            m->marioObj->header.gfx.scale[1] =
                1.0f - ((sSquishScaleOverTime[15 - m->squishTimer] * 0.6f) / 100.0f);
            m->marioObj->header.gfx.scale[0] =
                ((sSquishScaleOverTime[15 - m->squishTimer] * 0.4f) / 100.0f) + 1.0f;

            m->marioObj->header.gfx.scale[2] = m->marioObj->header.gfx.scale[0];
        } else {
            m->squishTimer -= 1;

            vec3f_set(m->marioObj->header.gfx.scale, 1.4f, 0.4f, 1.4f);
        }
    }
}

#ifdef VANILLA_DEBUG
/**
 * Debug function that prints floor normal, velocity, and action information.
 */
void debug_print_speed_action_normal(struct MarioState *m) {
    f32 steepness;
    f32 floor_nY;

    if (gShowDebugText) {
        steepness = sqrtf(sqr(m->floorNormal[0]) + sqr(m->floorNormal[2]));
        floor_nY = m->floorNormal[1];

        print_text_fmt_int(210, 88, "ANG %d", (atan2s(floor_nY, steepness) * 180.0f) / 32768.0f);

        print_text_fmt_int(210, 72, "SPD %d", m->forwardVel);

        // STA short for "status," the official action name via SMS map.
        print_text_fmt_int(210, 56, "STA %x", (m->action & ACT_ID_MASK));
    }
}
#endif

/**
 * Update the button inputs for Mario.
 */
void update_mario_button_inputs(struct MarioState *m) {
    if (m->controller->buttonPressed & A_BUTTON) m->input |= INPUT_A_PRESSED;
    if (m->controller->buttonDown    & A_BUTTON) m->input |= INPUT_A_DOWN;

    // Don't update for these buttons if squished.
    if (m->squishTimer == 0) {
        if (m->controller->buttonDown    & B_BUTTON) m->input |= INPUT_B_DOWN;
        if (m->controller->buttonPressed & B_BUTTON) m->input |= INPUT_B_PRESSED;
        if (m->controller->buttonDown    & Z_TRIG  ) m->input |= INPUT_Z_DOWN;
        if (m->controller->buttonPressed & Z_TRIG  ) m->input |= INPUT_Z_PRESSED;
    }

    if (m->input & INPUT_A_PRESSED) {
        m->framesSinceA = 0;
    } else if (m->framesSinceA < 0xFF) {
        m->framesSinceA++;
    }

    if (m->input & INPUT_B_PRESSED) {
        m->framesSinceB = 0;
    } else if (m->framesSinceB < 0xFF) {
        m->framesSinceB++;
    }
}

/**
 * Updates the joystick intended magnitude.
 */
void update_mario_joystick_inputs(struct MarioState *m) {

    if (gCurrLevelNum == LEVEL_PSS) {
        m->area->camera->yaw = 0;
    }

    struct Controller *controller = m->controller;
    f32 mag = ((controller->stickMag / 64.0f) * (controller->stickMag / 64.0f)) * 64.0f;

    if (m->squishTimer == 0) {
        m->intendedMag = mag / 2.0f;
    } else {
        m->intendedMag = mag / 8.0f;
    }

    if (m->intendedMag > 0.0f) {
        if (sFOVState.fov > 180) {
            m->intendedYaw = atan2s(controller->stickY, -controller->stickX) + m->area->camera->yaw;
        }
        else {
           m->intendedYaw = atan2s(-controller->stickY, controller->stickX) + m->area->camera->yaw; 
        }
        //m->intendedYaw = atan2s(-controller->stickY, controller->stickX) + m->area->camera->yaw;
        m->input |= INPUT_NONZERO_ANALOG;
    } else {
        m->intendedYaw = m->faceAngle[1];
    }
}

/**
 * Resolves wall collisions, and updates a variety of inputs.
 */
void update_mario_geometry_inputs(struct MarioState *m) {
    f32 gasLevel;
    f32 ceilToFloorDist;
    struct Surface *waterFloor;

    f32_find_wall_collision(&m->pos[0], &m->pos[1], &m->pos[2], 60.0f, 50.0f);
    f32_find_wall_collision(&m->pos[0], &m->pos[1], &m->pos[2], 30.0f, 24.0f);

    m->floorHeight = find_floor(m->pos[0], m->pos[1], m->pos[2], &m->floor);
    m->waterLevel = find_water_level_and_floor(m->pos[0], m->pos[1], m->pos[2], &waterFloor);
    m->waterFloor = waterFloor;

    if ((m->equippedPatch == PATCH_CHILLSTEP) && m->floorHeight < m->waterLevel && waterFloor && !((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED)) {
        m->floorHeight = m->waterLevel;
        m->floor = waterFloor;
        get_surface_normal(m->floorNormal, m->floor);
        m->floor->type = SURFACE_NOT_SLIPPERY;
        gMarioWaterwalk = TRUE;
    }
    else {
        gMarioWaterwalk = FALSE;
    }



    // If Mario is OOB, move his position to his graphical position (which was not updated)
    // and check for the floor there.
    // This can cause errant behavior when combined with astral projection,
    // since the graphical position was not Mario's previous location.
    if (m->floor == NULL) {
        vec3f_copy(m->pos, m->marioObj->header.gfx.pos);
        m->floorHeight = find_floor(m->pos[0], m->pos[1], m->pos[2], &m->floor);
/*
        if ((m->equippedPatch == 2) && m->floorHeight < m->waterLevel && waterFloor) {
        m->floorHeight = m->waterLevel;
        m->floor = waterFloor;
    }
    */
    }

    m->ceilHeight = find_mario_ceil(m->pos, m->floorHeight, &m->ceil);
    gasLevel = find_poison_gas_level(m->pos[0], m->pos[2]);
    //m->waterLevel = find_water_level(m->pos[0], m->pos[2]);

    if (m->floor != NULL) {
        m->floorYaw = atan2s(m->floorNormal[2], m->floorNormal[0]);
        m->terrainSoundAddend = mario_get_terrain_sound_addend(m);

        if ((m->pos[1] > m->waterLevel - 40) && mario_floor_is_slippery(m)) {
            m->input |= INPUT_ABOVE_SLIDE;
        }

        if ((m->floor->flags & SURFACE_FLAG_DYNAMIC)
            || (m->ceil && m->ceil->flags & SURFACE_FLAG_DYNAMIC)) {
            ceilToFloorDist = m->ceilHeight - m->floorHeight;

            if ((0.0f <= ceilToFloorDist) && (ceilToFloorDist <= 150.0f)) {
                m->input |= INPUT_SQUISHED;
            }
        }

        if (m->pos[1] > m->floorHeight + 100.0f) {
            m->input |= INPUT_OFF_FLOOR;
        }

        if (m->pos[1] < (m->waterLevel - 10)) {
            m->input |= INPUT_IN_WATER;
        }

        if (m->pos[1] < (gasLevel - 100.0f)) {
            m->input |= INPUT_IN_POISON_GAS;
        }

    } else {
        level_trigger_warp(m, WARP_OP_DEATH);
    }
}

/**
 * Handles Mario's input flags as well as a couple timers.
 */
void update_mario_inputs(struct MarioState *m) {
    m->particleFlags = PARTICLE_NONE;
    m->input = INPUT_NONE;
    m->collidedObjInteractTypes = m->marioObj->collidedObjInteractTypes;
    m->flags &= 0xFFFFFF;

#ifdef PUPPYCAM
    if (gPuppyCam.mode3Flags & PUPPYCAM_MODE3_ENTER_FIRST_PERSON || (gPuppyCam.flags & PUPPYCAM_BEHAVIOUR_FREE && gPuppyCam.debugFlags & PUPPYDEBUG_LOCK_CONTROLS)) {
        m->input = INPUT_FIRST_PERSON;
        return;
    }
#endif

    
    if (gMenuMode != MENU_MODE_PLACING_PORTAL) {
        update_mario_button_inputs(m);
        update_mario_joystick_inputs(m);
    }
    else {
        m->input = 0;
        m->intendedMag = 0;
    }
    update_mario_geometry_inputs(m);
#ifdef VANILLA_DEBUG
    debug_print_speed_action_normal(m);
#endif
    if (gCameraMovementFlags & CAM_MOVE_C_UP_MODE) {
        if (m->action & ACT_FLAG_ALLOW_FIRST_PERSON) {
            m->input |= INPUT_FIRST_PERSON;
        } else {
            gCameraMovementFlags &= ~CAM_MOVE_C_UP_MODE;
        }
    }

    if (!(m->input & (INPUT_NONZERO_ANALOG | INPUT_A_PRESSED))) {
        m->input |= INPUT_IDLE;
    }

    // These 3 flags are defined by Bowser stomping attacks
    if (m->marioObj->oInteractStatus
        & (INT_STATUS_MARIO_STUNNED | INT_STATUS_MARIO_KNOCKBACK_DMG | INT_STATUS_MARIO_SHOCKWAVE)) {
        m->input |= INPUT_STOMPED;
    }

    // This function is located near other unused trampoline functions,
    // perhaps logically grouped here with the timers.
    stub_mario_step_1(m);

    if (m->wallKickTimer > 0) {
        m->wallKickTimer--;
    }

    if (m->doubleJumpTimer > 0) {
        m->doubleJumpTimer--;
    }
}

/**
 * Set's the camera preset for submerged action behaviors.
 */
void set_submerged_cam_preset_and_spawn_bubbles(struct MarioState *m) {
    f32 heightBelowWater;
    s16 camPreset;
#ifdef REONUCAM
    // skip if not submerged
    if ((m->action & ACT_GROUP_MASK) != ACT_GROUP_SUBMERGED) return;

    // R Trigger toggles camera mode override
    if ((gPlayer1Controller->buttonPressed & camera_button_input()) && (m->action & ACT_FLAG_SWIMMING)) {
        gReonucamState.waterCamOverride ^= 1;
    }

    // If override, set mode to 8 dir. Otherwise, use normal water processing
    if (gReonucamState.waterCamOverride) {
        if (m->area->camera->mode != CAMERA_MODE_8_DIRECTIONS) set_camera_mode(m->area->camera, CAMERA_MODE_8_DIRECTIONS, 1);
    } else {
#else
    if ((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED) {
#endif
        heightBelowWater = (f32)(m->waterLevel - 80) - m->pos[1];
        camPreset = m->area->camera->mode;

        if (m->action & ACT_FLAG_METAL_WATER) {
#ifdef USE_COURSE_DEFAULT_MODE
            // Being metal and in the water uses the default camera mode
            if (camPreset != m->area->camera->defMode) {
                set_camera_mode(m->area->camera, m->area->camera->defMode, 1);
            }
#else
            if (camPreset != CAMERA_MODE_CLOSE) {
                set_camera_mode(m->area->camera, CAMERA_MODE_CLOSE, 1);
            }
#endif
        } else {
            if ((heightBelowWater > 800.0f) && (camPreset != DEEP_WATER_CAMERA_MODE)) {
                set_camera_mode(m->area->camera, DEEP_WATER_CAMERA_MODE, 1);
            }

            if ((heightBelowWater < 400.0f) && (camPreset != WATER_SURFACE_CAMERA_MODE)) {
                set_camera_mode(m->area->camera, WATER_SURFACE_CAMERA_MODE, 1);
            }

            // As long as Mario isn't drowning or at the top
            // of the water with his head out, spawn bubbles.
            if (!(m->action & ACT_FLAG_INTANGIBLE)) {
                if ((m->pos[1] < (f32)(m->waterLevel - 160)) || (m->faceAngle[0] < -0x800)) {
                    m->particleFlags |= PARTICLE_BUBBLE;
                }
            }
        }
    }
}

/**
 * Both increments and decrements Mario's HP.
 */
void update_mario_health(struct MarioState *m) {
    s32 terrainIsSnow;

    if (m->health >= 0x100) {
        // When already healing or hurting Mario, Mario's HP is not changed any more here.
        if (((u32) m->healCounter | (u32) m->hurtCounter) == 0) {
            if ((m->input & INPUT_IN_POISON_GAS) && !(m->action & ACT_FLAG_INTANGIBLE)) {
                if (!(m->flags & MARIO_METAL_CAP) && !gDebugLevelSelect) {
                    m->health -= 4;
                }
            } else {
                if ((m->action & ACT_FLAG_SWIMMING) && !(m->action & ACT_FLAG_INTANGIBLE)) {
                    terrainIsSnow = (m->area->terrainType & TERRAIN_MASK) == TERRAIN_SNOW;
#ifdef BREATH_METER
                    // when in snow terrains lose 3 health.
                    if ((m->pos[1] < (m->waterLevel - 140)) && terrainIsSnow) {
                        m->health -= 3;
                    }
#else
                    // When Mario is near the water surface, recover health (unless in snow),
                    // when in snow terrains lose 3 health.
                    // If using the debug level select, do not lose any HP to water.
                    if ((m->pos[1] >= (m->waterLevel - 140)) && !terrainIsSnow) {
                        m->health += 0x1A;
                    } else if (!gDebugLevelSelect && m->equippedPatch != PATCH_MARINE) {
                        m->health -= (terrainIsSnow ? 3 : 1);
                    }
#endif
                }
            }
        }

        if (m->healCounter > 0) {
            m->health += 0x40;
            m->healCounter--;
        }
        while (m->hurtCounter > 0) {
            m->health -= 0x40;
            m->hurtCounter--;
        }

        if (m->health > 0x880) m->health = 0x880;
        if (m->health < 0x100) m->health = 0xFF;

#ifndef BREATH_METER
        // Play a noise to alert the player when Mario is close to drowning.
        if (((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED) && (m->health < 0x300)) {
            play_sound(SOUND_MOVING_ALMOST_DROWNING, gGlobalSoundSource);
#if ENABLE_RUMBLE
            if (gRumblePakTimer == 0) {
                gRumblePakTimer = 36;
                if (is_rumble_finished_and_queue_empty()) {
                    queue_rumble_data(3, 30);
                }
            }
        } else {
            gRumblePakTimer = 0;
#endif
        }
#endif
    }
}

#ifdef BREATH_METER
void update_mario_breath(struct MarioState *m) {
    if (m->breath >= 0x100 && m->health >= 0x100) {
        if (m->pos[1] < (m->waterLevel - 140) && !(m->flags & MARIO_METAL_CAP) && !(m->action & ACT_FLAG_INTANGIBLE)) {
            m->breath--;
            if (m->breath < 0x300) {
                // Play a noise to alert the player when Mario is close to drowning.
                play_sound(SOUND_MOVING_ALMOST_DROWNING, gGlobalSoundSource);
#if ENABLE_RUMBLE
                if (gRumblePakTimer == 0) {
                    gRumblePakTimer = 36;
                    if (is_rumble_finished_and_queue_empty()) {
                        queue_rumble_data(3, 30);
                    }
                }
            } else {
                gRumblePakTimer = 0;
#endif
            }
        } else if (!(m->input & INPUT_IN_POISON_GAS)) {
            m->breath += 0x1A;
        }
        if (m->breathCounter > 0) {
            m->breath += 0x40;
            m->breathCounter--;
        }
        if (m->breath > 0x880) m->breath = 0x880;
        if (m->breath < 0x100) {
            // If breath is "zero", set health to "zero"
            m->breath =  0xFF;
            m->health =  0xFF;
        }
    }
}
#endif

/**
 * Updates some basic info for camera usage.
 */
void update_mario_info_for_cam(struct MarioState *m) {
    m->marioBodyState->action = m->action;
    m->statusForCamera->action = m->action;

    vec3s_copy(m->statusForCamera->faceAngle, m->faceAngle);

    if (!(m->flags & MARIO_LEDGE_CLIMB_CAMERA)) {
        vec3f_copy(m->statusForCamera->pos, m->pos);
    }
}

/**
 * Resets Mario's model, done every time an action is executed.
 */
void mario_reset_bodystate(struct MarioState *m) {
    struct MarioBodyState *bodyState = m->marioBodyState;

    bodyState->capState = MARIO_HAS_DEFAULT_CAP_OFF;
    bodyState->eyeState = MARIO_EYES_BLINK;
    bodyState->handState = MARIO_HAND_FISTS;
    bodyState->modelState = 0;
    bodyState->wingFlutter = FALSE;

    m->flags &= ~MARIO_METAL_SHOCK;
}

/**
 * Adjusts Mario's graphical height for quicksand.
 */
void sink_mario_in_quicksand(struct MarioState *m) {
    struct Object *marioObj = m->marioObj;

    if (marioObj->header.gfx.throwMatrix) {
        (*marioObj->header.gfx.throwMatrix)[3][1] -= m->quicksandDepth;
    }

    marioObj->header.gfx.pos[1] -= m->quicksandDepth;
}

/**
 * Is a binary representation of the frames to flicker Mario's cap when the timer
 * is running out.
 * 0x4444449249255555
 *
 * Equals [1000]^5 . [100]^8 . [10]^9 . [1] in binary, which is
 * 100010001000100010001001001001001001001001001010101010101010101.
 */
u64 sCapFlickerFrames = 0b100010001000100010001001001001001001001001001010101010101010101;

/**
 * Updates the cap flags mainly based on the cap timer.
 */
u32 update_and_return_cap_flags(struct MarioState *m) {
    u32 flags = m->flags;
    u32 action;

    if (m->capTimer > 0) {
        action = m->action;

        if ((m->capTimer <= 60)
            || ((action != ACT_READING_AUTOMATIC_DIALOG) && (action != ACT_READING_NPC_DIALOG)
                && (action != ACT_READING_SIGN) && (action != ACT_IN_CANNON))) {
            m->capTimer -= 1;
        }

        if (m->capTimer == 0) {
            stop_cap_music();

            m->flags &= ~MARIO_SPECIAL_CAPS;
            if (!(m->flags & MARIO_CAPS)) {
                m->flags &= ~MARIO_CAP_ON_HEAD;
            }
        }

        if (m->capTimer == 60) {
            fadeout_cap_music();
        }

        // This code flickers the cap through a long binary string, increasing in how
        // common it flickers near the end.
        if ((m->capTimer < 64) && ((1ULL << m->capTimer) & sCapFlickerFrames)) {
            flags &= ~MARIO_SPECIAL_CAPS;
            if (!(flags & MARIO_CAPS)) {
                flags &= ~MARIO_CAP_ON_HEAD;
            }
        }
    }

    return flags;
}

/**
 * Updates the Mario's cap, rendering, and hitbox.
 */
void mario_update_hitbox_and_cap_model(struct MarioState *m) {
    struct MarioBodyState *bodyState = m->marioBodyState;
    s32 flags = update_and_return_cap_flags(m);

    if (flags & (MARIO_VANISH_CAP | MARIO_TRANSPARENT)) {
        bodyState->modelState = MODEL_STATE_NOISE_ALPHA;
    }

    if (flags & (MARIO_METAL_CAP | MARIO_METAL_SHOCK)) {
        bodyState->modelState |= MODEL_STATE_METAL;
    }

    //! (Pause buffered hitstun) Since the global timer increments while paused,
    //  this can be paused through to give continual invisibility. This leads to
    //  no interaction with objects.
    if ((m->invincTimer >= 3) && (gGlobalTimer & 1)) {
        m->marioObj->header.gfx.node.flags |= GRAPH_RENDER_INVISIBLE;
    }

    if (flags & MARIO_CAP_IN_HAND) {
        if (flags & MARIO_WING_CAP) {
            bodyState->handState = MARIO_HAND_HOLDING_WING_CAP;
        } else {
            bodyState->handState = MARIO_HAND_HOLDING_CAP;
        }
    }

    if (flags & MARIO_CAP_ON_HEAD) {
        if (flags & MARIO_WING_CAP) {
            bodyState->capState = MARIO_HAS_WING_CAP_ON;
        } else {
            bodyState->capState = MARIO_HAS_DEFAULT_CAP_ON;
        }
    }

    // Short hitbox for crouching/crawling/etc.
    if (m->action & ACT_FLAG_SHORT_HITBOX) {
        m->marioObj->hitboxHeight = 100.0f;
    } else {
        m->marioObj->hitboxHeight = 160.0f;
    }

    if (((m->flags & MARIO_TELEPORTING) && (m->fadeWarpOpacity != MODEL_STATE_MASK)) || m->flags & MARIO_TRANSPARENT) {
        bodyState->modelState &= ~MODEL_STATE_MASK;
        bodyState->modelState |= (MODEL_STATE_ALPHA | m->fadeWarpOpacity);
    }
}

/**
 * An unused and possibly a debug function. Z + another button input
 * sets Mario with a different cap.
 */
UNUSED static void debug_update_mario_cap(u16 button, s32 flags, u16 capTimer, u16 capMusic) {
    // This checks for Z_TRIG instead of Z_DOWN flag
    // (which is also what other debug functions do),
    // so likely debug behavior rather than unused behavior.
    if ((gPlayer1Controller->buttonDown & Z_TRIG) && (gPlayer1Controller->buttonPressed & button)
        && !(gMarioState->flags & flags)) {
        gMarioState->flags |= (flags + MARIO_CAP_ON_HEAD);

        if (capTimer > gMarioState->capTimer) {
            gMarioState->capTimer = capTimer;
        }

        play_cap_music(capMusic);
    }
}

#if ENABLE_RUMBLE
void queue_rumble_particles(struct MarioState *m) {
    if (m->particleFlags & PARTICLE_HORIZONTAL_STAR) {
        queue_rumble_data(5, 80);
    } else if (m->particleFlags & PARTICLE_VERTICAL_STAR) {
        queue_rumble_data(5, 80);
    } else if (m->particleFlags & PARTICLE_TRIANGLE) {
        queue_rumble_data(5, 80);
    }
    if (m->heldObj && m->heldObj->behavior == segmented_to_virtual(bhvBobomb)) {
        reset_rumble_timers_slip();
    }
}
#endif

void check_special_warp_operation(u8 op) {
    if (op == 1) {
        play_transition(WARP_TRANSITION_GSS_CLOUDS, sDelayedWarpTimer, 0x00, 0x00, 0x00);
    }
}

s16 check_no_portal_area(void) {
    return ((gCurrLevelNum == LEVEL_BITDW)
        || (gCurrLevelNum == LEVEL_BITFS)
        || (gCurrLevelNum == LEVEL_BITS)
        || (gCurrLevelNum == LEVEL_BOWSER_1)
        || (gCurrLevelNum == LEVEL_BOWSER_2)
        || (gCurrLevelNum == LEVEL_BOWSER_3)
        || (gCurrLevelNum == LEVEL_CCM && gCurrAreaIndex == 4)
        || (gCurrLevelNum == LEVEL_DDD && gCurrAreaIndex == 5)
        || (gCurrLevelNum == LEVEL_SL && gCurrAreaIndex == 5));
}

struct SpawnParticlesInfo StoneBreak = {
    0, 30, MODEL_PEBBLE, 0, 40, 0, 20, 40, 252, 30, 5.0f, 0.0f
};
struct SpawnParticlesInfo StoneForm = {
    2, 25, MODEL_MIST, 20.0f, -20, 0, 20, 40, 252, 30, 15.0f, 0.0f
};

void perform_patch_action(struct MarioState *m) {
    switch (m->equippedPatch) {
            case PATCH_STONE:
            if (m->usedStonePatch == 0) {
        if (m->curPatch != PATCH_STONE) {
            o->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_PATCH_MARIO_STONE];
        m->curPatch = PATCH_STONE;
        cur_obj_spawn_particles(&StoneForm);
        play_sound(SOUND_STONE_PATCH_BREAK, m->marioObj->header.gfx.cameraToObject);
            set_mario_action(m, ACT_STONE_PATCH_AIRBORNE, 0);
        }
        else {
            m->usedStonePatch = 1;
            set_mario_action(m, ACT_FORWARD_ROLLOUT, 0);
            m->vel[1] += 5.0f;
            m->curPatch = PATCH_NONE;
            o->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_MARIO];
            cur_obj_spawn_particles(&StoneBreak);
            play_sound(SOUND_STONE_PATCH_DEFORM, m->marioObj->header.gfx.cameraToObject);
        }
            }
        break;

        case PATCH_GRAPPLE:
            if (!m->patchChildObj && m->action != ACT_DIVE && m->grappleCooldownTimer == 0 && !(gMarioState->action & ACT_FLAG_WATER_OR_TEXT)) {
                u8 flipHook = m->action == ACT_SIDE_FLIP;
                m->vel[1] = 20.0f;
                m->forwardVel -= 20.0f;
                drop_and_set_mario_action(m, ACT_SHOOT_GRAPPLE_HOOK, 0);
                play_sound(SOUND_GRAPPLE_HOOK_1, gGlobalSoundSource);
                m->curPatch = PATCH_GRAPPLE;
                m->grappleCooldownTimer = 40;
                m->patchChildObj = spawn_object_relative(0, 0, 60, 0, gMarioObject, MODEL_GRAPPLE_HOOK, bhvGrappleHook);
                if (flipHook) {
                    m->patchChildObj->oFaceAngleYaw += 0x8000;
                    m->patchChildObj->oMoveAngleYaw += 0x8000;
                }

                if (gCurrLevelNum == LEVEL_PSS) {
                    gMarioState->patchChildObj->oMoveAngleYaw = (gMarioState->patchChildObj->oMoveAngleYaw > 0 ? 0x4000 : -0x4000);
                    gMarioState->patchChildObj->oFaceAngleYaw = gMarioState->patchChildObj->oMoveAngleYaw;
                }
            }
        break;
        //halo is handled in its own object

        case PATCH_TRANSMUTATION:
            if (!m->patchChildObj && !(gMarioState->action & ACT_FLAG_WATER_OR_TEXT) && !(gMarioState->action & ACT_FLAG_AIR)) {
                m->curPatch = PATCH_TRANSMUTATION;
                drop_and_set_mario_action(m, ACT_TRANSMUTING, 0);
                m->patchChildObj = spawn_object_relative(0, 0, 60, 0, gMarioObject, MODEL_TRANSMUTATION_CONE, bhvTransmutationCone);
                if (gCurrLevelNum == LEVEL_PSS) {
                    gMarioState->patchChildObj->oMoveAngleYaw = (gMarioState->patchChildObj->oMoveAngleYaw > 0 ? 0x4000 : -0x4000);
                    gMarioState->patchChildObj->oFaceAngleYaw = gMarioState->patchChildObj->oMoveAngleYaw;
                }
            }
        break;

        case PATCH_BREEZE:
            if ((m->action & ACT_FLAG_MOVING || m->action & ACT_FLAG_STATIONARY) 
            && !(gMarioState->action & ACT_FLAG_WATER_OR_TEXT) 
            && gMarioState->health > 255) {
                drop_and_set_mario_action(m, ACT_BREEZE_PATCH_BOUNCING, 2);
                m->curPatch = PATCH_BREEZE;
                for (u8 i = 0; i < 6; i++) {
                    spawn_object_relative(0, 0, random_u16()%20, 0, m->marioObj, MODEL_FLOATING_PETAL, bhvFloatingPetal);
                }
                for (u8 j = 0; j < 6; j++) {
                    spawn_object_relative(1, 0, random_u16()%20, 0, m->marioObj, MODEL_FLOATING_PETAL, bhvFloatingPetal);
                }

                cur_obj_play_sound_1(SOUND_AIR_HOWLING_WIND);
            }
            else if (m->action == ACT_BREEZE_PATCH_BOUNCING) {
                drop_and_set_mario_action(m, ACT_FREEFALL, 2);
                m->curPatch = PATCH_NONE;

            }

        break;

        case PATCH_PORTAL:
            m->curPatch = PATCH_PORTAL;
            m->patchTimer = 0;
        break;

        case PATCH_MIASMA:

        if (gMarioState->miasmaSoulCount > 0) {
            if (gMarioState->miasmaSoulCount < 5) {
                if (gMarioState->miasmaArmorTimer == 0) {
                    gMarioState->miasmaArmorTimer = 300;
                    gMarioState->miasmaSoulCount--;
                }
            }
            else {
                for (u8 i = 0; i < 10; i++) {
                    struct Object *ribbon = spawn_object_relative(i, 0, 100, 0, gMarioObject, MODEL_MIASMA_RIBBON, bhvMiasmaRibbon);
                    ribbon->oFaceAngleRoll = random_u16();
                    ribbon->oFaceAnglePitch += (random_u16() % 512) - 256;
                    cur_obj_play_sound_1(SOUND_NEW_MIASMA_STORM_L);
                    cur_obj_play_sound_2(SOUND_NEW_2_MIASMA_STORM_R);
                    
                    if (i == 0) {
                        SET_BPARAM3(ribbon->oBehParams, 1);   
                    }

                    SET_BPARAM1(ribbon->oBehParams, 1);
                }
            }
        }
        
            
        break;

        case PATCH_EXTENSION:;
            struct Surface *extendWall;
            Vec3f originPos;
            Vec3f hitpos;
            Vec3f raydir;

            raydir[0] = -sins(gMarioState->faceAngle[1]) * (600.0f);
            raydir[1] = 0.0f;
            raydir[2] = -(coss(gMarioState->faceAngle[1])) * (600.0f);

            vec3f_set(hitpos, 0.0f, 0.0f, 0.0f);

            vec3f_set(originPos, gMarioState->pos[0] + (sins(gMarioState->faceAngle[1]) * 500.0f), gMarioState->pos[1] - 100,
                      gMarioState->pos[2] + (coss(gMarioState->faceAngle[1]) * 500.0f));

            find_surface_on_ray(originPos, raydir, &extendWall, hitpos, 2U, 1);
            if (extendWall != NULL && extendWall->object == NULL
            && !((gMarioState->action & ACT_GROUP_MASK) >= ACT_GROUP_AIRBORNE 
                && (gMarioState->action & ACT_GROUP_MASK) < (ACT_HOLD_JUMP & ACT_ID_MASK))) {
                if (extendWall->type == SURFACE_INVISIBLE_WALL) {
                    return;
                }
                gMarioState->patchChildObj = spawn_object_abs_with_rot(m->marioObj, 0, MODEL_EXTENSION_BLOCK_SIDE, bhvExtensionBlock, hitpos[0], hitpos[1] - 10, hitpos[2], 0, m->faceAngle[1], 0);
                gMarioState->patchChildObj->oBehParams2ndByte = 1;
                SET_BPARAM2(gMarioState->patchChildObj->oBehParams, 1);
                gMarioState->patchChildObj->oMaterialIndex = extendWall->matPointer;
                gMarioState->patchChildObj->oRevertIndex = extendWall->matRevertPointer;
                gMarioState->patchChildObj->oMaterialLayer = extendWall->materialIndex;

                if (gCurrLevelNum == LEVEL_PSS) {
                    gMarioState->patchChildObj->oMoveAngleYaw = (gMarioState->patchChildObj->oMoveAngleYaw > 0 ? 0x4000 : -0x4000);
                    gMarioState->patchChildObj->oFaceAngleYaw = gMarioState->patchChildObj->oMoveAngleYaw;
                }
            }
        break;

        case PATCH_SKYBRIDGE:
            m->hidSkybridge = !(m->hidSkybridge);
            switch (m->hidSkybridge) {
                case 0:
                    cur_obj_play_sound_1(SOUND_SKYBRIDGE_ON);
                break;
                case 1:
                    cur_obj_play_sound_1(SOUND_SKYBRIDGE_OFF);
                break;
            }
        break;
        }
}

void common_patch_cancel(struct MarioState *m) {
    switch (m->curPatch) {
        case PATCH_STONE:
            m->curPatch = PATCH_NONE;
            m->marioObj->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_MARIO];
            obj_spawn_particles(&StoneBreak, m->marioObj);
            play_sound(SOUND_STONE_PATCH_DEFORM, m->marioObj->header.gfx.cameraToObject);

            if (gMarioState->action == ACT_STONE_PATCH_AIRBORNE || ACT_STONE_PATCH_AIR_LAND) {
                m->usedStonePatch = 1;
                drop_and_set_mario_action(m, ACT_FORWARD_ROLLOUT, 0);
            }
        break;
        case PATCH_CHILLSTEP:
        case PATCH_GRAPPLE:
            //m->curPatch = 0;
            //gMarioState->patchChildObj = NULL;
        break;
        case PATCH_HALO:
            m->curPatch = PATCH_NONE;
            //gMarioState->patchChildObj = NULL;
        break;
        case PATCH_PORTAL:
            if (gMenuMode == MENU_MODE_PLACING_PORTAL) {
                gMenuMode = MENU_MODE_NONE;
                gSlowdownCount = 0;
            }
            m->curPatch = PATCH_NONE;
        break;
        case PATCH_SKYBRIDGE:
            m->curPatch = PATCH_NONE;
        break;
    }

    m->patchTimer = 0;
}

void patch_update(struct MarioState *m ) {

    if (m->grappleCooldownTimer > 0) {
        m->grappleCooldownTimer--;
    }

    switch (m->curPatch) {
        case PATCH_STONE: 
            if (gMarioState->action & ACT_FLAG_INTANGIBLE) {
                m->curPatch = PATCH_NONE;
                o->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_MARIO];
                cur_obj_spawn_particles(&StoneBreak);
                play_sound(SOUND_STONE_PATCH_DEFORM, m->marioObj->header.gfx.cameraToObject);
            }
        break;

        case PATCH_SHADOWCHOMP:
            if (gGlobalTimer % 3 == 0) {
                struct Object *shadowSmoke = spawn_object_relative(0, random_u16()%200 - 100, -10, random_u16()%200 - 100, 
                    m->marioObj, MODEL_FIRE_SMOKE, bhvShadowchompParticle);
                
                SET_BPARAM1(shadowSmoke->oBehParams, 2);
                shadowSmoke->oVelY = ((random_u16() % 8) + 5) / 2.9f;
                shadowSmoke->oMoveAngleYaw = random_u16();
                shadowSmoke->oForwardVel = (random_u16() % 4) / 1.5f;
            }
        break;

        case PATCH_PORTAL:

            if (check_no_portal_area()) {
                if (gPlayer1Controller->buttonPressed & patch_button_input()) {
                    f32 dist;
                    struct Object *lightningSentry = cur_obj_find_nearest_object_with_behavior(bhvLightningSentry, &dist);
                    if (lightningSentry) obj_mark_for_deletion(lightningSentry);
                    spawn_object_relative(0, 0, 120, 0, gMarioObject, MODEL_PORTAL, bhvLightningSentry);
                    m->curPatch = PATCH_NONE;
                }
            }
            else if ((gPlayer1Controller->buttonDown & patch_button_input()) && check_able_to_use_patch() && gMenuMode == MENU_MODE_NONE) {
                gMenuMode = MENU_MODE_PLACING_PORTAL;
            }
            else if (!(gPlayer1Controller->buttonDown & patch_button_input()) && gMenuMode == MENU_MODE_PLACING_PORTAL) {
                gMenuMode = MENU_MODE_NONE;
                gSlowdownCount = 0;

                if (portalSelectorSide == -1) {
                    if (m->patchChildSecondaryObj) obj_mark_for_deletion(m->patchChildSecondaryObj);
                    m->patchChildSecondaryObj = spawn_object_relative(1, 0, 120, 0, gMarioObject, MODEL_PORTAL, bhvPortal);
                    m->patchChildSecondaryObj->oPortalSpawnType = 1;
                    m->curPatch = PATCH_NONE;
                }
                else if (portalSelectorSide == 1) {
                    if (m->patchChildPortalObj) obj_mark_for_deletion(m->patchChildPortalObj);
                    m->patchChildPortalObj = spawn_object_relative(0, 0, 120, 0, gMarioObject, MODEL_PORTAL, bhvPortal);
                    m->patchChildPortalObj->oPortalSpawnType = 1;
                    m->curPatch = PATCH_NONE;
                }
            }

            /*
            if ((gPlayer1Controller->buttonDown & L_TRIG) && gMarioState->action != ACT_SPAWN_SPIN_AIRBORNE) {
                if (gMarioState->patchTimer >= 7) {
                    if (m->patchChildSecondaryObj) obj_mark_for_deletion(m->patchChildSecondaryObj);
                    m->patchChildSecondaryObj = spawn_object_relative(1, 0, 120, 0, gMarioObject, MODEL_PORTAL, bhvPortal);
                    m->patchChildSecondaryObj->oPortalSpawnType = 1;
                    m->curPatch = PATCH_NONE;
                }
            }
            else if (gMarioState->patchTimer < 7 && gMarioState->action != ACT_SPAWN_SPIN_AIRBORNE) {
                if (m->patchChildPortalObj) obj_mark_for_deletion(m->patchChildPortalObj);
                m->patchChildPortalObj = spawn_object_relative(0, 0, 120, 0, gMarioObject, MODEL_PORTAL, bhvPortal);
                m->patchChildPortalObj->oPortalSpawnType = 1;
                m->curPatch = PATCH_NONE;
            }
            */
        break;
        case PATCH_BREEZE:
            if (gMarioState->action != ACT_BREEZE_PATCH_BOUNCING) {
                gMarioState->curPatch = PATCH_NONE;
            }
        break;
        case PATCH_SKYBRIDGE:
            
        break;
    }
}

void late_patch_update(struct MarioState *m ) {
    switch (m->curPatch) {
        case PATCH_STONE:
            //GOODBYE FOREVER STONE PATCH WALKING!!!
            if (gMarioState->action != ACT_BOUNCED_ON_ROSEDRIFT 
                && gMarioState->action != ACT_STONE_PATCH_AIR_LAND 
                && gMarioState->action != ACT_STONE_PATCH_GROUNDED 
                && gMarioState->action != ACT_STONE_PATCH_AIRBORNE
            && (gMarioState->action & ACT_GROUP_MASK) != ACT_GROUP_SUBMERGED) {
                m->curPatch = PATCH_NONE;
                o->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_MARIO];
                cur_obj_spawn_particles(&StoneBreak);
                play_sound(SOUND_STONE_PATCH_DEFORM, m->marioObj->header.gfx.cameraToObject);
            }
        break;
        case PATCH_HALO:
        if (m->patchChildObj && m->patchChildObj->oAction == 0) {
            m->patchChildObj->oPosX = m->pos[0];
            m->patchChildObj->oPosY = m->pos[1] + 170 + (5 * sins(0x400 * gGlobalTimer));
            m->patchChildObj->oPosZ = m->pos[2];
        }
        if (m->patchChildObj && m->patchChildObj->oHaloCapturedObject) {
                m->patchChildObj->oHaloCapturedObject->oPosX = m->patchChildObj->oPosX;
                m->patchChildObj->oHaloCapturedObject->oPosY = m->patchChildObj->oPosY + 40.0f;
                m->patchChildObj->oHaloCapturedObject->oPosZ = m->patchChildObj->oPosZ;
            }
        break;
        case PATCH_BREEZE:
            if (gMarioState->action != ACT_BREEZE_PATCH_BOUNCING) {
                gMarioState->curPatch = PATCH_NONE;
            }
        break;
        
        break;
    }

    switch (m->equippedPatch) {
        case PATCH_SHADOWCHOMP:
            if (m->overrideGravity && gCurrLevelNum == LEVEL_BBH) {
                if (m->patchTimer == 60) {
                    set_mario_action(m, ACT_FREEFALL, 0);
                    if (m->vel[1] < 25.0f) {
                        m->vel[1] = 25.0f;
                    }
                    play_sound(SOUND_MARIO_WAAAOOOW, gMarioState->pos);
                    
                }
                if (m->patchTimer == 90) {
                    sFOVState.fovFunc = CAM_FOV_APP_170;
                }
                if (m->patchTimer == 120) {
                    // Shadowchomp Secret: warp node 0x0E (bbh/5), a regular warp so the warp randomizer can remap it.
                    // Its 20 frame fade ends at the same time the old area change happened.
                    level_trigger_warp_node(m, 0x0E);
                }
                if (m->patchTimer == 140) {
                    sFOVState.fovFunc = CAM_FOV_SET_45;
                    m->overrideGravity = 0;
                }
            }
        break;
        case PATCH_SKYBRIDGE:
            if (m->patchChildObj && obj_has_behavior(m->patchChildObj, bhvSkybridge)) {
                m->patchChildObj->oPosX = m->pos[0];
                m->patchChildObj->oPosZ = m->pos[2];
            }
        break;
    }
}

void spawn_initial_patch_object(struct MarioState *m ) {

    switch (m->equippedPatch) {

        case PATCH_GRAPPLE:
            m->patchChildObj = NULL;
        break;

        case PATCH_HALO:
            if (m->patchChildObj) {
                if (m->patchChildObj->oHaloCapturedObject && obj_has_behavior(m->patchChildObj, bhvHalo)) {
                    obj_mark_for_deletion(m->patchChildObj->oHaloCapturedObject);
                }
                if (!obj_has_behavior(m->patchChildObj, bhvExtensionBlock)) {
                    obj_mark_for_deletion(m->patchChildObj);
                }
                m->patchChildObj = NULL;
            }
            m->curPatch = PATCH_HALO;
            m->patchChildObj = spawn_object_relative(0, 0, 200, 0, gMarioObject, MODEL_HALO, bhvHalo);
        break;

        case PATCH_SHADOWCHOMP:
            if (m->patchChildObj && !obj_has_behavior(m->patchChildObj, bhvShadowChompHead)) {
                if (m->patchChildObj->oHaloCapturedObject && obj_has_behavior(m->patchChildObj, bhvHalo)) {
                    obj_mark_for_deletion(m->patchChildObj->oHaloCapturedObject);
                }
                if (!obj_has_behavior(m->patchChildObj, bhvExtensionBlock)) {
                    obj_mark_for_deletion(m->patchChildObj);
                }
                m->patchChildObj = NULL;
            }
            if (!m->patchChildObj) {
                m->patchChildObj = spawn_object_relative(0, 0, 0, 0, o, MODEL_SHADOW_CHOMP_HEAD, bhvShadowChompHead);
            }
        break;

        case PATCH_SKYBRIDGE:;
            u8 renewTimer = 1;
            if (m->patchChildObj) {
                if (m->patchChildObj->oHaloCapturedObject && obj_has_behavior(m->patchChildObj, bhvHalo)) {
                    obj_mark_for_deletion(m->patchChildObj->oHaloCapturedObject);
                }
                if (obj_has_behavior(m->patchChildObj, bhvSkybridge)) {
                    renewTimer = 0;
                }
                if (!obj_has_behavior(m->patchChildObj, bhvExtensionBlock)) {
                    obj_mark_for_deletion(m->patchChildObj);
                }
                m->patchChildObj = NULL;
            }

            
            m->patchChildObj = spawn_object_relative(0, 0, 0, 0, gMarioObject, MODEL_SKYBRIDGE, bhvSkybridge);
            if (!renewTimer) {
                gMarioState->curPatch = PATCH_NONE;
                gMarioState->lastStoodOnFloorHeight = -11000;
                m->patchChildObj->oAction = 2;
            }
            m->hidSkybridge = 0;
        break;

    }
}

void update_mario_equipped_patch(void) {
    if (gMarioState->updatePatch == 1) {
    //dma patches
    extern const u8 patch_textures_dma[];
    extern u8 mario_mario_cap_rgba16[];
    u8 *patchTexture = segmented_to_virtual(&mario_mario_cap_rgba16);

    dma_read(patchTexture, (gMarioState->equippedPatch*2048) + patch_textures_dma, (gMarioState->equippedPatch*2048) + patch_textures_dma + 2048);
    
    
    spawn_initial_patch_object(gMarioState);
    gMarioState->updatePatch = 0;

    }
}

u8 check_able_to_use_patch() {
    if (!(gMarioState->action & ACT_FLAG_INTANGIBLE)
    && gMarioState->action != ACT_FIRST_PERSON 
    && !(gMarioState->flags & MARIO_TELEPORTING)
    && gMarioState->action != ACT_BOUNCED_ON_ROSEDRIFT
    && gMarioState->action != ACT_CAUGHT_BY_STRING
    && gCurCutscene == -1
    ) {
        return TRUE;
    }

    return FALSE;
}

void check_and_change_patch_dpad(u32 dir) {
    if ((gCurrLevelNum != LEVEL_PSS) && (gPlayer1Controller->buttonPressed & (dir))) {

        u8 mapID = 0;
        switch (dir) {
            case U_JPAD: mapID = 0; break;
            case R_JPAD: mapID = 1; break;
            case D_JPAD: mapID = 2; break;
            case L_JPAD: mapID = 3; break;
        }


        
        s8 dpadMap[4]; 
        save_file_get_dpad_map(gCurrSaveFileNum - 1, dpadMap);

        if (dpadMap[mapID] == -1) {
            return;
        }

        common_patch_cancel(gMarioState);
        gMarioState->equippedPatch = dpadMap[mapID];
        gMarioState->updatePatch = 1;
        play_sound(SOUND_MENU_CLICK_CHANGE_VIEW, gGlobalSoundSource);
    }
}

/**
 * Main function for executing Mario's behavior. Returns particleFlags.
 */
s32 execute_mario_action(UNUSED struct Object *obj) {
    s32 inLoop = TRUE;

    if ((gPlayer1Controller->buttonPressed & patch_button_input()) && check_able_to_use_patch()) {
        perform_patch_action(gMarioState);
    }

    //obj_attack_in_radius(gMarioObject, 500.0f, 2, 2);

    patch_update(gMarioState);
    gMarioState->patchTimer++;

    gMarioState->levelInitTimer++;

    

    //print_text_fmt_int(100, 100, "TATUMS %d", gTatumCount);
    //print_text_fmt_int(100, 80, "BEATS %d", gTatumCount / 41);

    if (check_able_to_use_patch()) {
        check_and_change_patch_dpad(U_JPAD);
        check_and_change_patch_dpad(R_JPAD);
        check_and_change_patch_dpad(D_JPAD);
        check_and_change_patch_dpad(L_JPAD);
    }

    update_mario_equipped_patch();

    check_special_warp_operation(gMarioState->specialWarpTransitionOperation);
    
    if (gMarioState->boostTimer > 0) {
        gMarioState->boostTimer--;
    }

    if (gMarioState->miasmaArmorTimer > 0) {
        gMarioState->miasmaArmorTimer--;
    }

    if (gCurrLevelNum == LEVEL_SL) {
        if (random_u16()%12 == 0) {
            spawn_object(o, MODEL_WHITE_PARTICLE_SMALL, bhvSmallParticleBubbles);
            if (gMarioState->equippedPatch == PATCH_MARINE) {
                spawn_object(o, MODEL_SPARKLES, bhvCoinSparklesSpawner);
            }
        }

        gMarioState->particleFlags |= PARTICLE_PLUNGE_BUBBLE;
    }

    // Updates once per frame:
    vec3f_get_dist_and_lateral_dist_and_angle(gMarioState->prevPos, gMarioState->pos, &gMarioState->moveSpeed, &gMarioState->lateralSpeed, &gMarioState->movePitch, &gMarioState->moveYaw);
    vec3f_copy(gMarioState->prevPos, gMarioState->pos);

    if (gMarioState->action) {
#ifdef ENABLE_DEBUG_FREE_MOVE
        if (
            (gMarioState->controller->buttonDown & U_JPAD) &&
            !(gMarioState->controller->buttonDown & L_TRIG)
        ) {
            set_camera_mode(gMarioState->area->camera, CAMERA_MODE_8_DIRECTIONS, 1);
            set_mario_action(gMarioState, ACT_DEBUG_FREE_MOVE, 0);
        }
#endif
#ifdef ENABLE_CREDITS_BENCHMARK
        static s32 startedBenchmark = FALSE;
        if (!startedBenchmark) {
            set_mario_action(gMarioState, ACT_IDLE, 0);
            level_trigger_warp(gMarioState, WARP_OP_CREDITS_START);
            startedBenchmark = TRUE;
        }
#endif

        gMarioState->marioObj->header.gfx.node.flags &= ~GRAPH_RENDER_INVISIBLE;
        mario_reset_bodystate(gMarioState);
        update_mario_inputs(gMarioState);

#ifdef PUPPYCAM
        if (!(gPuppyCam.flags & PUPPYCAM_BEHAVIOUR_FREE)) {
#endif
        mario_handle_special_floors(gMarioState);
#ifdef PUPPYCAM
        }
#endif
        mario_process_interactions(gMarioState);

        // If Mario is OOB, stop executing actions.
        if (gMarioState->floor == NULL) {
            return ACTIVE_PARTICLE_NONE;
        }
        
        if ((gMarioState->equippedPatch == PATCH_CHILLSTEP) && gMarioState->floorHeight < gMarioState->waterLevel) {
        //gMarioState->floorHeight = gMarioState->waterLevel;
        //gMarioState->floor = &gWaterSurfacePseudoFloor;
        //gMarioState->floor->originOffset = -gMarioState->waterLevel;
        
    }

    if (gMarioWaterwalk && (((gMarioState->action & ACT_GROUP_MASK) == ACT_GROUP_MOVING) || ((gMarioState->action & ACT_GROUP_MASK) == ACT_GROUP_STATIONARY))) {
        float dist;
        if (!gMarioState->patchChildObj && !(gMarioState->actionTimer == 0 && gMarioState->action == ACT_GROUND_POUND_LAND)) {
            gMarioState->patchChildObj = spawn_object_relative(0, 0, 10, 0, gMarioState->marioObj, MODEL_ICE_FLOOR, bhvIceFloor);
            gMarioState->patchChildObj->oIceSurface = gMarioState->floor;
        }
        if (gMarioState->patchChildObj) {
            vec3f_get_dist(&gMarioState->patchChildObj->oPosX, gMarioState->pos, &dist);
                if (dist > 130.0f) {
                    gMarioState->patchChildObj = spawn_object_relative(0, 0, 10, 0, gMarioState->marioObj, MODEL_ICE_FLOOR, bhvIceFloor);
                    gMarioState->patchChildObj->oIceSurface = gMarioState->floor;
                }
        }
    }

        // The function can loop through many action shifts in one frame,
        // which can lead to unexpected sub-frame behavior. Could potentially hang
        // if a loop of actions were found, but there has not been a situation found.
        while (inLoop) {
            switch (gMarioState->action & ACT_GROUP_MASK) {
                case ACT_GROUP_STATIONARY: inLoop = mario_execute_stationary_action(gMarioState); break;
                case ACT_GROUP_MOVING:     inLoop = mario_execute_moving_action(gMarioState);     break;
                case ACT_GROUP_AIRBORNE:   inLoop = mario_execute_airborne_action(gMarioState);   break;
                case ACT_GROUP_SUBMERGED:  inLoop = mario_execute_submerged_action(gMarioState);  break;
                case ACT_GROUP_CUTSCENE:   inLoop = mario_execute_cutscene_action(gMarioState);   break;
                case ACT_GROUP_AUTOMATIC:  inLoop = mario_execute_automatic_action(gMarioState);  break;
                case ACT_GROUP_OBJECT:     inLoop = mario_execute_object_action(gMarioState);     break;
            }
        }

        late_patch_update(gMarioState);

        sink_mario_in_quicksand(gMarioState);
        squish_mario_model(gMarioState);
        set_submerged_cam_preset_and_spawn_bubbles(gMarioState);
        update_mario_health(gMarioState);
#ifdef BREATH_METER
        update_mario_breath(gMarioState);
#endif
        update_mario_info_for_cam(gMarioState);
        mario_update_hitbox_and_cap_model(gMarioState);

        // Both of the wind handling portions play wind audio only in
        // non-Japanese releases.
        if (gMarioState->floor->type == SURFACE_HORIZONTAL_WIND) {
            spawn_wind_particles(0, (gMarioState->floor->force << 8));
            play_sound(SOUND_ENV_WIND2, gMarioState->marioObj->header.gfx.cameraToObject);
        }

        if (gMarioState->floor->type == SURFACE_VERTICAL_WIND) {
            spawn_wind_particles(1, 0);
            play_sound(SOUND_ENV_WIND2, gMarioState->marioObj->header.gfx.cameraToObject);
        }

        //VTW Windy Areas
        if (gMarioState->floor->type == SURFACE_HURT_FLOOR && gMarioState->action == ACT_BREEZE_PATCH_BOUNCING && (gCurrLevelNum == LEVEL_SSL || gCurrLevelNum == LEVEL_HMC )  && gCurrAreaIndex == 1) {
            spawn_wind_particles(1, 0);
            play_sound(SOUND_ENV_WIND1, gMarioState->marioObj->header.gfx.cameraToObject);
        }

        play_infinite_stairs_music();
        gMarioState->marioObj->oInteractStatus = INT_STATUS_NONE;
#if ENABLE_RUMBLE
        queue_rumble_particles(gMarioState);
#endif

        return gMarioState->particleFlags;
    }

    return ACTIVE_PARTICLE_NONE;
}

void vec3f_center(Vec3f dest, Vec3s vtx1, Vec3s vtx2, Vec3s vtx3) {
    dest[0] = ((f32)(vtx1[0] + vtx2[0] + vtx3[0])) * 0.33333333f;
    dest[1] = ((f32)(vtx1[1] + vtx2[1] + vtx3[1])) * 0.33333333f;
    dest[2] = ((f32)(vtx1[2] + vtx2[2] + vtx3[2])) * 0.33333333f;
}

void check_mario_floor_checkpoint_breeze(struct MarioState *m) {
    struct Surface *breezeFloor;
    find_floor(gMarioState->pos[0], gMarioState->pos[1] + 10, gMarioState->pos[2], &breezeFloor);
    if (
        breezeFloor &&
        breezeFloor->force == FLOOR_CHECKPOINT_FORCE &&
        breezeFloor != m->floorCheckpoint.floor
    ) {
        vec3f_center(m->floorCheckpoint.pos, breezeFloor->vertex1, breezeFloor->vertex2, breezeFloor->vertex3);
        m->floorCheckpoint.yaw = m->faceAngle[1];
        m->floorCheckpoint.level = gCurrLevelNum;
        m->floorCheckpoint.area = gCurrAreaIndex;
        m->floorCheckpoint.floor = breezeFloor;
    }
}

void check_mario_floor_checkpoint(struct MarioState *m) {
    if (
        m->floor->force == FLOOR_CHECKPOINT_FORCE &&
        m->floor != m->floorCheckpoint.floor &&
        !mario_floor_is_slippery(m)
    ) {
        vec3f_center(m->floorCheckpoint.pos, m->floor->vertex1, m->floor->vertex2, m->floor->vertex3);
        m->floorCheckpoint.yaw = m->faceAngle[1];
        m->floorCheckpoint.level = gCurrLevelNum;
        m->floorCheckpoint.area = gCurrAreaIndex;
        m->floorCheckpoint.floor = m->floor;
    }
}

s32 get_checkpoint_action(struct MarioState *m) {
    if (m->waterLevel > m->pos[1] - 80.0f) return 0;
    else if (m->floorCheckpoint.floor) return 1;
    return 2;
}

s32 warp_to_checkpoint(struct MarioState *m, s32 damage) {

    // A checkpoint from another level or area (left behind by a warp) falls back to this area's 0x0A spawn,
    // whatever kind of spawn object it is, or failing that to where Mario spawned. It never sends Mario to another
    // area, since change_area below would skip the warp randomizer (and could be another level's area index).
    if (m->floorCheckpoint.level != gCurrLevelNum
        || m->floorCheckpoint.area != gCurrAreaIndex) {
            struct ObjectWarpNode *spawnNode = area_get_warp_node(0x0A);
            struct Object *startWarp = spawnNode != NULL ? spawnNode->object : NULL;
            if (startWarp == NULL) {
                startWarp = cur_obj_find_object_with_bparam_2nd_byte(bhvSpinAirborneWarp, 0x0A);
            }
            if (startWarp) {
                m->floorCheckpoint.pos[0] = startWarp->oPosX;
                m->floorCheckpoint.pos[1] = startWarp->oPosY;
                m->floorCheckpoint.pos[2] = startWarp->oPosZ;
            } else {
                vec3s_to_vec3f(m->floorCheckpoint.pos, gPlayerSpawnInfos[0].startPos);
            }
            m->floorCheckpoint.area = gCurrAreaIndex;
            m->floorCheckpoint.level = gCurrLevelNum;
            m->floorCheckpoint.floor = NULL;
    }

    Vec3f displacement;
    vec3_diff(displacement, m->pos, m->floorCheckpoint.pos);

    vec3f_copy(m->pos, m->floorCheckpoint.pos);
    vec3s_set(m->faceAngle, 0, m->floorCheckpoint.yaw, 0);
    vec3_zero(m->vel);

    vec3f_copy(m->marioObj->header.gfx.pos, m->pos);
    vec3s_copy(m->marioObj->header.gfx.angle, m->faceAngle);

    m->flags |= MARIO_TELEPORTING;
    m->fadeWarpOpacity = 0;

    if (gMarioState->floorCheckpoint.area != gCurrAreaIndex) {
        s16 cameraAngle = gMarioState->area->camera->yaw;
        change_area(gMarioState->floorCheckpoint.area);
        gMarioState->area = gCurrentArea;
        warp_camera(displacement[0], displacement[1], displacement[2]);
        gMarioState->area->camera->yaw = cameraAngle;
    } else {
        reset_camera(gCurrentArea->camera);
    }

    switch(get_checkpoint_action(m)) {
        case 0:
            set_mario_animation(m, MARIO_ANIM_WAKE_FROM_LYING);
            break;
        case 1:
            set_mario_animation(m, MARIO_ANIM_WAKE_FROM_LYING);
            break;
        case 2:
        default:
            set_mario_animation(m, MARIO_ANIM_WAKE_FROM_LYING);
            break;
    }

    m->health -= damage;
    if (m->health < 0x100) {
        m->health = 0xFF;
    }

    play_transition(WARP_TRANSITION_FADE_FROM_COLOR, 20, 0, 0, 0);
    return set_mario_action(m, ACT_FLOOR_CHECKPOINT_WARP_IN, 0);
}

/**************************************************
 *                  INITIALIZATION                *
 **************************************************/

void init_mario(void) {
    gMarioState->actionTimer = 0;
    gMarioState->framesSinceA = 0xFF;
    gMarioState->framesSinceB = 0xFF;

    if (gCurrLevelNum != LEVEL_DDD)  {
        gMarioState->hvhRedsFlags = 0;
    }

    if (gCurrLevelNum != LEVEL_BBH || gCurrAreaIndex != 3) {
        gReonucamState.overhead = 0;
    }
    else if (gReonucamState.overhead == 2) {
        gReonucamState.overhead = 0;
    }
    
    if (gMarioState->portal1Info[0] == gCurrLevelNum && gMarioState->portal1Info[1] == gCurrAreaIndex && !gMarioState->patchChildPortalObj) {
            gMarioState->patchChildPortalObj = spawn_object_abs_with_rot(gMarioObject, 0, MODEL_PORTAL, bhvPortal, gMarioState->portal1Position[0], gMarioState->portal1Position[1], gMarioState->portal1Position[2], 0, 0, 0);
            gMarioState->patchChildPortalObj->oBehParams2ndByte = 0;
            
        }

        if (gMarioState->portal2Info[0] == gCurrLevelNum && gMarioState->portal2Info[1] == gCurrAreaIndex && !gMarioState->patchChildSecondaryObj) {
            gMarioState->patchChildSecondaryObj = spawn_object_abs_with_rot(gMarioObject, 0, MODEL_PORTAL, bhvPortal, gMarioState->portal2Position[0], gMarioState->portal2Position[1], gMarioState->portal2Position[2], 0, 0, 0);
            gMarioState->patchChildSecondaryObj->oBehParams2ndByte = 1;
        }
        
    #ifdef UNLOCK_ALL

    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 0));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 1));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 2));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 3));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 4));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 5));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 6));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 7));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 8));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 9));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 10));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 11));
    save_file_set_patch_flags(gCurrSaveFileNum - 1, (1 << 12));

    #endif
    
    // A custom FOV from the warp that brought Mario here (like the Far Plane's portal zoom) or a cutscene ends here.
    // Star select used to be the only thing that cleared it, so warps that skip it (into a sub-area, or a return)
    // kept the zoom.
    gCutsceneFOV = -1;
    gCutsceneApproachFOV = -1;

    gMarioState->curPatch = PATCH_NONE;
    gMarioObject->header.gfx.sharedChild = gLoadedGraphNodes[MODEL_MARIO];
    //gMarioState->patchChildObj = NULL;
    gMarioState->invincTimer = 0;
    gMarioState->miasmaSoulCount = 0;
    gMarioWaterwalk = FALSE;
    gMarioState->overrideGravity = FALSE;
    
    update_dl_dpad_patches();

    spawn_initial_patch_object(gMarioState);

    if (gCurrLevelNum == LEVEL_CASTLE) {
        gMarioState->lastHubArea = gCurrAreaIndex;
        reset_return_on_hub_arrival();
    }

    gDialogBoxState = 0;
                gMenuMode = MENU_MODE_NONE;
                gCourseDoneMenuTimer = 0;
            
                gHudFlash = HUD_FLASH_NONE;
                gBossMaxHealth = 0;
                gBossHealth = 0;
                gBossDrainHealthDisplay = 0;
                gBossHealthDisplay = 0;
                gRenderFinalNeedlePrompts = 0;

    

    if (save_file_get_flags()
        & (SAVE_FLAG_CAP_ON_KLEPTO | SAVE_FLAG_CAP_ON_UKIKI
           | SAVE_FLAG_CAP_ON_MR_BLIZZARD)) {
        gMarioState->flags = 0;
    } else {
        gMarioState->flags = (MARIO_NORMAL_CAP | MARIO_CAP_ON_HEAD);
    }

    gMarioState->forwardVel = 0.0f;
    gMarioState->squishTimer = 0;

    gMarioState->hurtCounter = 0;
    gMarioState->healCounter = 0;

    gMarioState->levelInitTimer = 0;

    gMarioState->capTimer = 0;
    gMarioState->quicksandDepth = 0.0f;

    if (gCurrLevelNum != LEVEL_BOWSER_1
        && gCurrLevelNum != LEVEL_BOWSER_2
        && gCurrLevelNum != LEVEL_BOWSER_3
        && gCurrLevelNum != LEVEL_BITDW
        && gCurrLevelNum != LEVEL_BITFS
        && gCurrLevelNum != LEVEL_BITS) {
            gInMemoryStage = 0;
        }
    
    //if (gMarioState->action != ACT_SPAWN_HOLDING_OBJECT) {
        gMarioState->heldObj = NULL;
    //}
    gMarioState->riddenObj = NULL;
    gMarioState->usedObj = NULL;

    gMarioState->waterLevel = find_water_level(gMarioSpawnInfo->startPos[0], gMarioSpawnInfo->startPos[2]);

    gMarioState->area = gCurrentArea;
    gMarioState->marioObj = gMarioObject;
    gMarioState->marioObj->header.gfx.animInfo.animID = -1;
    vec3s_copy(gMarioState->faceAngle, gMarioSpawnInfo->startAngle);
    vec3_zero(gMarioState->angleVel);
    vec3s_to_vec3f(gMarioState->pos, gMarioSpawnInfo->startPos);
    vec3f_copy(gMarioState->prevPos, gMarioState->pos);
    vec3_zero(gMarioState->vel);
    gMarioState->floorHeight =
        find_floor(gMarioState->pos[0], gMarioState->pos[1], gMarioState->pos[2], &gMarioState->floor);

    if (gMarioState->pos[1] < gMarioState->floorHeight) {
        gMarioState->pos[1] = gMarioState->floorHeight;
    }

    gMarioState->marioObj->header.gfx.pos[1] = gMarioState->pos[1];

    gMarioState->action =
        (gMarioState->pos[1] <= (gMarioState->waterLevel - 100)) ? ACT_WATER_IDLE : ACT_IDLE;

    mario_reset_bodystate(gMarioState);
    update_mario_info_for_cam(gMarioState);
    gMarioState->marioBodyState->punchState = 0;

    vec3f_copy(&gMarioState->marioObj->oPosVec, gMarioState->pos);
    vec3s_to_vec3i(&gMarioState->marioObj->oMoveAngleVec, gMarioState->faceAngle);

    vec3f_copy(gMarioState->marioObj->header.gfx.pos, gMarioState->pos);
    vec3s_set(gMarioState->marioObj->header.gfx.angle, 0, gMarioState->faceAngle[1], 0);

    Vec3s capPos;
}

void init_mario_from_save_file(void) {
    gMarioState->playerID = 0;
    gMarioState->flags = MARIO_NONE;
    gMarioState->action = ACT_UNINITIALIZED;
    gMarioState->spawnInfo = &gPlayerSpawnInfos[0];
    gMarioState->statusForCamera = &gPlayerCameraState[0];
    gMarioState->marioBodyState = &gBodyStates[0];
    gMarioState->controller = &gControllers[0];
    gMarioState->animList = &gMarioAnimsBuf;

    gMarioState->portal1Position[0] = 0;
    gMarioState->portal1Position[1] = 0;
    gMarioState->portal1Position[2] = 0;

    gMarioState->portal2Position[0] = 0;
    gMarioState->portal2Position[1] = 0;
    gMarioState->portal2Position[2] = 0;

    gMarioState->portal1Info[2] = 0;
    gMarioState->portal2Info[2] = 0;

    gMarioState->numCoins = 0;
    gMarioState->numStars = save_file_get_total_star_count(gCurrSaveFileNum - 1, COURSE_MIN - 1, COURSE_MAX - 1);
    gMarioState->numKeys = 0;
#ifdef ENABLE_LIVES
    gMarioState->numLives = ENABLE_LIVES;
#else
    gMarioState->numLives = 0;
#endif
    gMarioState->health = 0x880;
#ifdef BREATH_METER
    gMarioState->breath = 0x880;
    gHudDisplay.breath = 8;
#endif
    gMarioState->prevNumStarsForDialog = gMarioState->numStars;
    gMarioState->animYTrans = 0xBD;

    gHudDisplay.coins = 0;
    gHudDisplay.wedges = 8;
}
