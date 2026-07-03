//
// Copyright(C) 2022 by Ryan Krafnick
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	DSDA Stretch
//

#pragma once

#include "doom/fixed.hpp"

namespace doom {

constexpr int VPT_ALIGN_MASK = 0xf;
constexpr int VPT_STRETCH_MASK = 0x1f;

enum PatchTranslation {
    VPT_ALIGN_LEFT = 1,
    VPT_ALIGN_RIGHT = 2,
    VPT_ALIGN_TOP = 3,
    VPT_ALIGN_LEFT_TOP = 4,
    VPT_ALIGN_RIGHT_TOP = 5,
    VPT_ALIGN_BOTTOM = 6,
    VPT_ALIGN_WIDE = 7,
    VPT_ALIGN_LEFT_BOTTOM = 8,
    VPT_ALIGN_RIGHT_BOTTOM = 9,
    VPT_ALIGN_MAX = 10,
    VPT_STRETCH = 16, // Stretch to compensate for high-res
    VPT_EX_TEXT = 32,

    VPT_NONE = 128, // Normal
    VPT_FLIP = 256, // Flip image horizontally
    VPT_TRANS = 512, // Translate image via a translation table
    VPT_NOOFFSET = 1024,
    VPT_STRETCH_REAL =
        2048, // [XA] VPT_STRETCH in gld_fillRect means "tile", rather than "stretch"... these flags probably need a rename.
};

#define BOTTOM_ALIGNMENT(x) ((x) == VPT_ALIGN_BOTTOM || (x) == VPT_ALIGN_LEFT_BOTTOM || (x) == VPT_ALIGN_RIGHT_BOTTOM)

#define TOP_ALIGNMENT(x) ((x) == VPT_ALIGN_TOP || (x) == VPT_ALIGN_LEFT_TOP || (x) == VPT_ALIGN_RIGHT_TOP)


typedef struct {
    Fixed xstep;
    Fixed ystep;
    int width, height;
    short x1lookup[321];
    short y1lookup[201];
    short x2lookup[321];
    short y2lookup[201];
} cb_video_t;

typedef struct stretch_param_s {
    cb_video_t* video;
    int deltax1;
    int deltay1;
    int deltax2;
    int deltay2;
} stretch_param_t;

typedef enum {
    patch_stretch_not_adjusted,
    patch_stretch_doom_format,
    patch_stretch_fit_to_width,

    patch_stretch_max_config,

    patch_stretch_ex_text = patch_stretch_max_config,

    patch_stretch_max
} patch_stretch_t;

// Raven HUD breaks in "patch_stretch_not_adjusted",
// so let's use "patch_stretch_doom_format" settings
#define stretch_hud(a) ((raven && (a) == patch_stretch_not_adjusted) ? patch_stretch_doom_format : (a))

extern int wide_offsetx;
extern int wide_offset2x;
extern int wide_offsety;
extern int wide_offset2y;

extern int render_stretch_hud;

extern int patches_scalex;
extern int patches_scaley;

extern int ST_SCALED_HEIGHT;
extern int ST_SCALED_WIDTH;
extern int ST_SCALED_OFFSETX;

stretch_param_t* dsda_StretchParams(int flags);
void dsda_SetupStretchParams(void);
void dsda_EvaluatePatchScale(void);

}