#include "stretch.hpp"
#include "doom/fixed.hpp"
#include "engine/render/renderer.hpp"
#include <cstring>

using namespace doom;

void Stretch::generateLookup(short* lookup1, short* lookup2, int size, int max, int step) {
    int frac = 0, lastfrac = 0;

    std::memset(lookup1, 0, max * sizeof(lookup1[0]));
    std::memset(lookup2, 0, max * sizeof(lookup2[0]));

    // lookup1[0] = 0;
    // for (i = 1; i < max; ++i) {
    //   lookup1[i] = (float) i * size / max;
    //   lookup2[i - 1] = lookup1[i] - 1;
    // }

    // lookup2[max - 1] = size - 1;
    // lookup1[max] = lookup2[max] = size;

    for (int i = 0; i < size; i++) {
        if (frac >> FRACBITS > lastfrac >> FRACBITS) {
            lookup1[frac >> FRACBITS] = i;
            lookup2[lastfrac >> FRACBITS] = i - 1;

            lastfrac = frac;
        }

        frac += step;
    }

    lookup2[max - 1] = size - 1;
    lookup1[max] = lookup2[max] = size;

    for (int i = 1; i < max; i++) {
        if (lookup1[i] == 0 && lookup1[i - 1] != 0) lookup1[i] = lookup1[i - 1];

        if (lookup2[i] == 0 && lookup2[i - 1] != 0) lookup2[i] = lookup2[i - 1];
    }
}

void Stretch::evaluateExTextScale() {
    // ex_text_scale_x = dsda_IntConfig(dsda_config_ex_text_scale_x) / 100.0;
    // ex_text_scale_y = dsda_IntConfig(dsda_config_ex_text_ratio_y) / 100.0;
    ex_text_scale_x = 4000 / 100.0;
    ex_text_scale_y = 200 / 100.0;

    if (!ex_text_scale_x) ex_text_scale_x = (double)m_renderer.getWideWidth() / 320;

    if (!ex_text_scale_y) ex_text_scale_y = 1.0;

    ex_text_scale_y *= ex_text_scale_x;

    ex_text_screenwidth = 320 * ex_text_scale_x;
    ex_text_screenheight = 200 * ex_text_scale_y;
    // ex_text_st_scaled_height = g_st_height * ex_text_scale_y;
    ex_text_st_scaled_height = 32 * ex_text_scale_y;
}

StretchParam* Stretch::getParams(int flags) {
    if (flags & VPT_EX_TEXT) return &stretch_params_table[patch_stretch_ex_text][flags & VPT_ALIGN_MASK];
    return &stretch_params[flags & VPT_ALIGN_MASK];
}

void Stretch::initExTextParam(StretchParam* offsets, PatchTranslation flags) {
    int offset2x, offset2y;

    auto fbi = m_renderer.getFramebuffer()->getFramebufferInfo();

    offset2x = fbi.width - ex_text_screenwidth;
    offset2y = (fbi.height - ex_text_screenheight) /*- R_PartialView()*/ * (m_scaledHeight - ex_text_st_scaled_height);

    memset(offsets, 0, sizeof(*offsets));

    offsets->video = &video_ex_text;

    if (flags == VPT_ALIGN_LEFT || flags == VPT_ALIGN_LEFT_BOTTOM || flags == VPT_ALIGN_LEFT_TOP) {
        offsets->deltax1 = 0;
        offsets->deltax2 = 0;
    }

    if (flags == VPT_ALIGN_RIGHT || flags == VPT_ALIGN_RIGHT_BOTTOM || flags == VPT_ALIGN_RIGHT_TOP) {
        offsets->deltax1 = offset2x;
        offsets->deltax2 = offset2x;
    }

    if (flags == VPT_ALIGN_BOTTOM || flags == VPT_ALIGN_LEFT_BOTTOM || flags == VPT_ALIGN_RIGHT_BOTTOM)
        offsets->deltay1 = offset2y;
}

void Stretch::resetExTextOffsets() {
    for (size_t k = 0; k < VPT_ALIGN_MAX; k++)
        initExTextParam(&stretch_params_table[patch_stretch_ex_text][k], (PatchTranslation)k);
}

void Stretch::initStretchParam(StretchParam* offsets, int stretch, PatchTranslation flags) {
    memset(offsets, 0, sizeof(*offsets));

    auto fbi = m_renderer.getFramebuffer()->getFramebufferInfo();

    switch (stretch) {
    case patch_stretch_not_adjusted:
        if (flags == VPT_ALIGN_WIDE) {
            offsets->video = &video_stretch;
            offsets->deltax1 = (fbi.width - m_renderer.getWideWidth()) / 2;
            offsets->deltax2 = (fbi.width - m_renderer.getWideWidth()) / 2;
        } else {
            offsets->video = &video;
            offsets->deltax1 = wide_offsetx;
            offsets->deltax2 = wide_offsetx;
        }
        break;
    case patch_stretch_doom_format:
        offsets->video = &video_stretch;
        offsets->deltax1 = (fbi.width - m_renderer.getWideWidth()) / 2;
        offsets->deltax2 = (fbi.width - m_renderer.getWideWidth()) / 2;
        break;
    case patch_stretch_fit_to_width:
        offsets->video = &video_full;
        offsets->deltax1 = 0;
        offsets->deltax2 = 0;
        break;
    }

    if (flags == VPT_ALIGN_LEFT || flags == VPT_ALIGN_LEFT_BOTTOM || flags == VPT_ALIGN_LEFT_TOP) {
        offsets->deltax1 = 0;
        offsets->deltax2 = 0;
    }

    if (flags == VPT_ALIGN_RIGHT || flags == VPT_ALIGN_RIGHT_BOTTOM || flags == VPT_ALIGN_RIGHT_TOP) {
        offsets->deltax1 *= 2;
        offsets->deltax2 *= 2;
    }

    offsets->deltay1 = wide_offsety;

    if (flags == VPT_ALIGN_BOTTOM || flags == VPT_ALIGN_LEFT_BOTTOM || flags == VPT_ALIGN_RIGHT_BOTTOM)
        offsets->deltay1 = wide_offset2y;

    if (flags == VPT_ALIGN_TOP || flags == VPT_ALIGN_LEFT_TOP || flags == VPT_ALIGN_RIGHT_TOP) offsets->deltay1 = 0;

    if (flags == VPT_ALIGN_WIDE && !m_renderer.isTallScreen()) offsets->deltay1 = 0;
}

void Stretch::setupParams() {
    evaluateExTextScale();

    for (size_t k = 0; k < VPT_ALIGN_MAX; k++) {
        for (size_t i = 0; i < patch_stretch_max_config; i++) {
            initStretchParam(&stretch_params_table[i][k], i, (PatchTranslation)k);
        }
    }

    resetExTextOffsets();

    auto fbi = m_renderer.getFramebuffer()->getFramebufferInfo();

    stretch_params = stretch_params_table[render_stretch_hud];

    video.xstep = ((320 << FRACBITS) / 320 / patches_scalex) + 1;
    video.ystep = ((200 << FRACBITS) / 200 / patches_scaley) + 1;
    video_stretch.xstep = ((320 << FRACBITS) / m_renderer.getWideWidth()) + 1;
    video_stretch.ystep = ((200 << FRACBITS) / m_renderer.getWideHeight()) + 1;
    video_full.xstep = ((320 << FRACBITS) / fbi.width) + 1;
    video_full.ystep = ((200 << FRACBITS) / fbi.height) + 1;
    video_ex_text.xstep = ((320 << FRACBITS) / ex_text_screenwidth) + 1;
    video_ex_text.ystep = ((200 << FRACBITS) / ex_text_screenheight) + 1;

    video.width = 320 * patches_scalex;
    video.height = 200 * patches_scaley;
    generateLookup(video.x1lookup, video.x2lookup, video.width, 320, video.xstep);
    generateLookup(video.y1lookup, video.y2lookup, video.height, 200, video.ystep);

    video_stretch.width = m_renderer.getWideWidth();
    video_stretch.height = m_renderer.getWideHeight();
    generateLookup(video_stretch.x1lookup, video_stretch.x2lookup, video_stretch.width, 320, video_stretch.xstep);
    generateLookup(video_stretch.y1lookup, video_stretch.y2lookup, video_stretch.height, 200, video_stretch.ystep);

    video_full.width = fbi.width;
    video_full.height = fbi.height;
    generateLookup(video_full.x1lookup, video_full.x2lookup, video_full.width, 320, video_full.xstep);
    generateLookup(video_full.y1lookup, video_full.y2lookup, video_full.height, 200, video_full.ystep);

    video_ex_text.width = ex_text_screenwidth;
    video_ex_text.height = ex_text_screenheight;
    generateLookup(video_ex_text.x1lookup, video_ex_text.x2lookup, video_ex_text.width, 320, video_ex_text.xstep);
    generateLookup(video_ex_text.y1lookup, video_ex_text.y2lookup, video_ex_text.height, 200, video_ex_text.ystep);
}

void Stretch::evaluatePatchScale() {
    int render_patches_scalex = 1;
    int render_patches_scaley = 1;

    auto fbi = m_renderer.getFramebuffer()->getFramebufferInfo();

    // render_patches_scalex = dsda_IntConfig(dsda_config_render_patches_scalex);
    // render_patches_scaley = dsda_IntConfig(dsda_config_render_patches_scaley);

    patches_scalex = std::min(fbi.width / 320, fbi.height / 200);
    patches_scalex = std::max(1, patches_scalex);
    patches_scaley = patches_scalex;

    if (render_patches_scalex > 0) patches_scalex = std::min(render_patches_scalex, patches_scalex);

    if (render_patches_scaley > 0) patches_scaley = std::min(render_patches_scaley, patches_scaley);

    // ST_SCALED_HEIGHT = g_st_height * patches_scaley;
    m_scaledHeight = 32 * patches_scaley;

    if (fbi.width < 320 || m_renderer.getWideWidth() < 320 || fbi.height < 200 || m_renderer.getWideHeight() < 200)
        render_stretch_hud = patch_stretch_fit_to_width;
    else
        render_stretch_hud = patch_stretch_doom_format;

    switch (render_stretch_hud) {
    case patch_stretch_not_adjusted:
        wide_offset2x = fbi.width - patches_scalex * 320;
        wide_offset2y = fbi.height - patches_scaley * 200;
        break;
    case patch_stretch_doom_format:
        // ST_SCALED_HEIGHT = g_st_height * r->getWideHeight() / 200;
        m_scaledHeight = 32 * m_renderer.getWideHeight() / 200;

        wide_offset2x = fbi.width - m_renderer.getWideWidth();
        wide_offset2y = fbi.height - m_renderer.getWideHeight();
        break;
    case patch_stretch_fit_to_width:
        // ST_SCALED_HEIGHT = g_st_height * fbi.height / 200;
        m_scaledHeight = 32 * fbi.height / 200;

        wide_offset2x = 0;
        wide_offset2y = 0;
        break;
    }

    wide_offsetx = wide_offset2x / 2;
    wide_offsety = wide_offset2y / 2;
}