#pragma once

class Renderer;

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

struct CbVideo {
    // doom::Fixed xstep;
    // doom::Fixed ystep;
    int xstep;
    int ystep;
    int width, height;
    short x1lookup[321];
    short y1lookup[201];
    short x2lookup[321];
    short y2lookup[201];
};

struct StretchParam {
    CbVideo* video;
    int deltax1;
    int deltay1;
    int deltax2;
    int deltay2;
};

enum PatchStretchType {
    patch_stretch_not_adjusted,
    patch_stretch_doom_format,
    patch_stretch_fit_to_width,

    patch_stretch_max_config,

    patch_stretch_ex_text = patch_stretch_max_config,

    patch_stretch_max
};

class Stretch {
public:
    Stretch(Renderer& renderer) : m_renderer(renderer) {}

    StretchParam* getParams(int flags);
    void setupParams();
    void evaluatePatchScale();

    static bool isBottomAlignment(PatchTranslation x) {
        return x == VPT_ALIGN_BOTTOM || x == VPT_ALIGN_LEFT_BOTTOM || x == VPT_ALIGN_RIGHT_BOTTOM;
    }

    static bool isTopAlignment(PatchTranslation x) {
        return x == VPT_ALIGN_TOP || x == VPT_ALIGN_LEFT_TOP || x == VPT_ALIGN_RIGHT_TOP;
    }

private:
    void generateLookup(short* lookup1, short* lookup2, int size, int max, int step);
    void evaluateExTextScale();
    void initExTextParam(StretchParam* offsets, PatchTranslation flags);
    void resetExTextOffsets();
    void initStretchParam(StretchParam* offsets, int stretch, PatchTranslation flags);

public:
    int wide_offsetx;
    int wide_offset2x;
    int wide_offsety;
    int wide_offset2y;

    int render_stretch_hud = patch_stretch_doom_format;

    int patches_scalex;
    int patches_scaley;
    int m_scaledHeight = 0;

private:
    CbVideo video;
    CbVideo video_stretch;
    CbVideo video_full;
    CbVideo video_ex_text;

    StretchParam* stretch_params;
    StretchParam stretch_params_table[patch_stretch_max][VPT_ALIGN_MAX];

    int ex_text_screenwidth;
    int ex_text_screenheight;
    int ex_text_st_scaled_height;
    double ex_text_scale_x;
    double ex_text_scale_y;

    Renderer& m_renderer;
};