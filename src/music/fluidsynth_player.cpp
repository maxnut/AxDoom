#include "fluidsynth_player.hpp"

#ifdef HAVE_FLUIDSYNTH

#include "memio.h"
#include "wad_manager.hpp"

#include <cstdlib>

extern std::array<unsigned char, 3283278> DEFAULT_SNDFONT;

#if (FLUIDSYNTH_VERSION_MAJOR < 2 || (FLUIDSYNTH_VERSION_MAJOR == 2 && FLUIDSYNTH_VERSION_MINOR < 2))
typedef int fl_sfread_count_t;
typedef long fl_sfseek_offset_t;
typedef long fl_sftell_t;
#else
typedef fluid_long_long_t fl_sfread_count_t;
typedef fluid_long_long_t fl_sfseek_offset_t;
typedef fluid_long_long_t fl_sftell_t;
#endif

const char* FluidSynthPlayer::getName() {
    return "fluidsynth midi player";
}

#ifdef _MSC_VER
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN 1
#endif
#include <windows.h>
#include <delayimp.h>
#endif

static void* fl_sfopen(const char* lumpname) {
    MEMFILE* instream;
    auto bytes = WadManager::get()->getLumpData(lumpname);
    void* data = nullptr;
    size_t size = 0;
    if (bytes.empty()) {
        data = (void*)DEFAULT_SNDFONT.data();
        size = DEFAULT_SNDFONT.size();
    } else {
        data = (void*)std::malloc(bytes.size());
        std::memcpy(data, bytes.data(), bytes.size());
        size = bytes.size();
    }

    instream = mem_fopen_read(data, size);

    return instream;
}

static int fl_sfread(void* buf, fl_sfread_count_t count, void* handle) {
    if (mem_fread(buf, sizeof(byte), count, (MEMFILE*)handle) == count) {
        return FLUID_OK;
    }
    return FLUID_FAILED;
}

static int fl_sfseek(void* handle, fl_sfseek_offset_t offset, int origin) {
    if (mem_fseek((MEMFILE*)handle, offset, (mem_rel_t)origin) < 0) {
        return FLUID_FAILED;
    }
    return FLUID_OK;
}

static int fl_sfclose(void* handle) {
    auto bytes = WadManager::get()->getLumpData("SNDFONT");
    if (!bytes.empty()) std::free(((MEMFILE*)handle)->buf);
    mem_fclose((MEMFILE*)handle);
    return FLUID_OK;
}

static fl_sftell_t fl_sftell(void* handle) {
    return mem_ftell((MEMFILE*)handle);
}

static void fl_null_logger(int level, const char* message, void* data) {
    // no op
}

int FluidSynthPlayer::init(int samplerate) {
    int mus_fluidsynth_chorus;
    int mus_fluidsynth_reverb;
    int mus_fluidsynth_gain;
    int mus_fluidsynth_chorus_depth;
    int mus_fluidsynth_chorus_level;
    int mus_fluidsynth_reverb_damp;
    int mus_fluidsynth_reverb_level;
    int mus_fluidsynth_reverb_width;
    int mus_fluidsynth_reverb_room_size;
    const char* filename;

    // if (!dsda_Flag(dsda_arg_verbose) || dsda_Flag(dsda_arg_quiet))
    fluid_set_log_function(FLUID_WARN, fl_null_logger, NULL);
    fluid_set_log_function(FLUID_DBG, fl_null_logger, NULL);

    // mus_fluidsynth_chorus = dsda_IntConfig(dsda_config_mus_fluidsynth_chorus);
    // mus_fluidsynth_reverb = dsda_IntConfig(dsda_config_mus_fluidsynth_reverb);
    // mus_fluidsynth_gain = dsda_IntConfig(dsda_config_mus_fluidsynth_gain);
    // mus_fluidsynth_chorus_depth = dsda_IntConfig(dsda_config_mus_fluidsynth_chorus_depth);
    // mus_fluidsynth_chorus_level = dsda_IntConfig(dsda_config_mus_fluidsynth_chorus_level);
    // mus_fluidsynth_reverb_damp = dsda_IntConfig(dsda_config_mus_fluidsynth_reverb_damp);
    // mus_fluidsynth_reverb_level = dsda_IntConfig(dsda_config_mus_fluidsynth_reverb_level);
    // mus_fluidsynth_reverb_width = dsda_IntConfig(dsda_config_mus_fluidsynth_reverb_width);
    // mus_fluidsynth_reverb_room_size = dsda_IntConfig(dsda_config_mus_fluidsynth_reverb_room_size);
    mus_fluidsynth_chorus = 0;
    mus_fluidsynth_reverb = 0;
    mus_fluidsynth_gain = 50;
    mus_fluidsynth_chorus_depth = 500;
    mus_fluidsynth_chorus_level = 35;
    mus_fluidsynth_reverb_damp = 40;
    mus_fluidsynth_reverb_level = 15;
    mus_fluidsynth_reverb_width = 400;
    mus_fluidsynth_reverb_room_size = 60;

    m_soundrate = samplerate;
    // fluidsynth 1.1.4 supports sample rates as low as 8000hz.  earlier versions only go down to 22050hz
    // since the versions are ABI compatible, detect at runtime, not compile time
    {
        int sratemin;
        int major;
        int minor;
        int micro;
        fluid_version(&major, &minor, &micro);
        // lprintf(LO_DEBUG, "Fluidplayer: Fluidsynth version %i.%i.%i\n", major, minor, micro);
        if (major >= 2 || (minor >= 1 && micro >= 4))
            sratemin = 8000;
        else
            sratemin = 22050;
        if (m_soundrate < sratemin) {
            spdlog::warn("Fluidplayer: samplerates under {} are not supported", sratemin);
            return 0;
        }
    }

    m_settings = new_fluid_settings();

// #if FLUIDSYNTH_VERSION_MAJOR == 1
// #define FSET(a, b, c)                                                                                                  \
//     if (!fluid_settings_set##a(f_set, b, c))                                                                           \
//     lprintf(LO_WARN, "fl_init: Couldn't set " b "\n")
// #else
// #define FSET(a, b, c)                                                                                                  \
//     if (fluid_settings_set##a(f_set, b, c) == FLUID_FAILED)                                                            \
//     lprintf(LO_WARN, "fl_init: Couldn't set " b "\n")
// #endif
#define FSET(a, b, c) fluid_settings_set##a(m_settings, b, c)

    FSET(num, "synth.sample-rate", m_soundrate);

    FSET(int, "synth.chorus.active", mus_fluidsynth_chorus);
    FSET(int, "synth.reverb.active", mus_fluidsynth_reverb);

    if (mus_fluidsynth_chorus) {
        FSET(num, "synth.chorus.depth", mus_fluidsynth_chorus_depth / 100.0);
        FSET(num, "synth.chorus.level", mus_fluidsynth_chorus_level / 100.0);
    }

    if (mus_fluidsynth_reverb) {
        FSET(num, "synth.reverb.damp", mus_fluidsynth_reverb_damp / 100.0);
        FSET(num, "synth.reverb.level", mus_fluidsynth_reverb_level / 100.0);
        FSET(num, "synth.reverb.width", mus_fluidsynth_reverb_width / 100.0);
        FSET(num, "synth.reverb.room-size", mus_fluidsynth_reverb_room_size / 100.0);
    }

    // gain control
    FSET(num, "synth.gain", mus_fluidsynth_gain / 100.0); // 0.0 - 0.2 - 10.0
    // behavior wrt bank select messages
    FSET(str, "synth.midi-bank-select", "gs"); // fluidsynth default
    // general midi spec says 24 voices, but modern midi songs use more
    FSET(int, "synth.polyphony", 256); // fluidsynth default

    // we're not using the builtin shell or builtin midiplayer,
    // and our own access to the synth is protected by mutex in i_sound.c
    FSET(int, "synth.threadsafe-api", 0);
#if FLUIDSYNTH_VERSION_MAJOR == 1
    FSET(int, "synth.parallel-render", 0);
#endif

    // prints debugging information to STDOUT
    //FSET (int, "synth.verbose", 1);

#undef FSET

    m_synth = new_fluid_synth(m_settings);
    if (!m_synth) {
        spdlog::warn("FluidSynthPlayer::init: error creating fluidsynth object\n");
        delete_fluid_settings(m_settings);
        return 0;
    }

    {
        // int lumpnum;
        int checked_file = false;
        bool replaced_soundfont = false;
        const char* checked_f_font = nullptr;
        const char* snd_soundfont;

        // lumpnum = W_CheckNumForName("SNDFONT");

        // if (lumpnum != LUMP_NOT_FOUND) {
        //     replaced_soundfont = !W_LumpNumInPortWad(lumpnum);
        // }

        // snd_soundfont = dsda_StringConfig(dsda_config_snd_soundfont);

        // if (!replaced_soundfont && snd_soundfont && snd_soundfont[0]) {
        //     checked_file = true;
        //     checked_f_font = snd_soundfont;
        //     filename = I_FindFile2(snd_soundfont, ".sf2");
        //     f_font = fluid_synth_sfload(f_syn, filename, 1);
        // }

        if ((!checked_file || m_font == FLUID_FAILED) /* && lumpnum >= 0*/) {
            fluid_sfloader_t* sfloader;

            checked_f_font = "SNDFONT";
            sfloader = new_fluid_defsfloader(m_settings);
            fluid_sfloader_set_callbacks(sfloader, fl_sfopen, fl_sfread, fl_sfseek, fl_sftell, fl_sfclose);
            fluid_synth_add_sfloader(m_synth, sfloader);
            m_font = fluid_synth_sfload(m_synth, "SNDFONT", 1);
        }

        if (!checked_f_font) {
            spdlog::warn("FluidSynthPlayer::init: no soundfont detected!");
            delete_fluid_synth(m_synth);
            delete_fluid_settings(m_settings);
            return 0;
        }

        if (m_font == FLUID_FAILED) {
            spdlog::warn("FluidSynthPlayer::init: error loading soundfont {}", checked_f_font);
            delete_fluid_synth(m_synth);
            delete_fluid_settings(m_settings);
            return 0;
        }
    }

    return 1;
}

void FluidSynthPlayer::shutdown() {
    if (m_synth) {
        delete_fluid_synth(m_synth);
        m_synth = nullptr;
        m_font = 0;
    }

    if (m_settings) {
        delete_fluid_settings(m_settings);
        m_settings = nullptr;
    }
}

bool FluidSynthPlayer::registerSong(std::span<char> data) {
    midimem_t mf;

    mf.len = data.size();
    mf.pos = 0;
    mf.data = (const byte*)data.data();

    m_midifile = MIDI_LoadFile(&mf);

    if (!m_midifile) {
        return false;
    }

    m_events = MIDI_GenerateFlatList(m_midifile);
    if (!m_events) {
        MIDI_FreeFile(m_midifile);
        return false;
    }
    m_eventpos = 0;

    // implicit 120BPM (this is correct to spec)
    //spmc = compute_spmc (MIDI_GetFileTimeDivision (midifile), 500000, f_soundrate);
    m_spmc = MIDI_spmc(m_midifile, NULL, m_soundrate);
    return true;
}

void FluidSynthPlayer::unregisterSong() {
    if (m_events) {
        MIDI_DestroyFlatList(m_events);
        m_events = nullptr;
    }
    if (m_midifile) {
        MIDI_FreeFile(m_midifile);
        m_midifile = nullptr;
    }
}

void FluidSynthPlayer::pause() {
    //int i;
    m_paused = true;
    // instead of cutting notes, pause the synth so they can resume seamlessly
    //for (i = 0; i < 16; i++)
    //  fluid_synth_cc (f_syn, i, 123, 0); // ALL NOTES OFF
}
void FluidSynthPlayer::resume() {
    m_paused = false;
}
void FluidSynthPlayer::play(bool looping) {
    m_eventpos = 0;
    m_looping = looping;
    m_playing = true;
    //f_paused = 0;
    m_delta = 0.0;
    fluid_synth_program_reset(m_synth);
    fluid_synth_system_reset(m_synth);
}

void FluidSynthPlayer::stop() {
    int i;
    m_playing = false;

    for (i = 0; i < 16; i++) {
        fluid_synth_cc(m_synth, i, 123, 0); // ALL NOTES OFF
        fluid_synth_cc(m_synth, i, 121, 0); // RESET ALL CONTROLLERS
    }
}

void FluidSynthPlayer::setVolume(float v) {
    m_volume = v;
}

void FluidSynthPlayer::writeSamples(short* dest, int nsamp) { // does volume conversion and then writes samples
    int i;
    float multiplier = 16384.0f / 15.0f * m_volume;

    static float* fbuff = nullptr;
    static int fbuff_siz = 0;

    if (nsamp * 2 > fbuff_siz) {
        float* newfbuff = (float*)std::realloc(fbuff, nsamp * 2 * sizeof(float));
        if (!newfbuff) return;
        fbuff = newfbuff;
        fbuff_siz = nsamp * 2;
    }

    fluid_synth_write_float(m_synth, nsamp, fbuff, 0, 2, fbuff, 1, 2);

    for (i = 0; i < nsamp * 2; i++) {
        // data is NOT already clipped
        float f = fbuff[i];
        if (f > 1.0f) f = 1.0f;
        if (f < -1.0f) f = -1.0f;
        dest[i] = (short)(f * multiplier);
    }
}

void FluidSynthPlayer::render(void* vdest, unsigned length) {
    short* dest = (short*)vdest;

    unsigned sampleswritten = 0;
    unsigned samples;

    midi_event_t* currevent;

    if (!m_playing || m_paused) {
        // save CPU time and allow for seamless resume after pause
        memset(vdest, 0, length * 4);
        //writeSamples(vdest, length);
        return;
    }

    while (1) {
        double eventdelta;
        currevent = m_events[m_eventpos];

        // how many samples away event is
        eventdelta = currevent->delta_time * m_spmc;

        // how many we will render (rounding down); include delta offset
        samples = (unsigned)(eventdelta + m_delta);

        if (samples + sampleswritten > length) { // overshoot; render some samples without processing an event
            break;
        }

        if (samples) {
            writeSamples(dest, samples);
            sampleswritten += samples;
            m_delta -= samples;
            dest += samples * 2;
        }

        // process event
        switch (currevent->event_type) {
        case MIDI_EVENT_NOTE_OFF:
            fluid_synth_noteoff(m_synth, currevent->data.channel.channel, currevent->data.channel.param1);
            break;
        case MIDI_EVENT_NOTE_ON:
            fluid_synth_noteon(
                m_synth, currevent->data.channel.channel, currevent->data.channel.param1, currevent->data.channel.param2);
            break;
        case MIDI_EVENT_AFTERTOUCH:
            // not suipported?
            break;
        case MIDI_EVENT_CONTROLLER:
            fluid_synth_cc(
                m_synth, currevent->data.channel.channel, currevent->data.channel.param1, currevent->data.channel.param2);
            break;
        case MIDI_EVENT_PROGRAM_CHANGE:
            fluid_synth_program_change(m_synth, currevent->data.channel.channel, currevent->data.channel.param1);
            break;
        case MIDI_EVENT_CHAN_AFTERTOUCH:
            fluid_synth_channel_pressure(m_synth, currevent->data.channel.channel, currevent->data.channel.param1);
            break;
        case MIDI_EVENT_PITCH_BEND:
            fluid_synth_pitch_bend(m_synth,
                                   currevent->data.channel.channel,
                                   currevent->data.channel.param1 | currevent->data.channel.param2 << 7);
            break;
        case MIDI_EVENT_META:
            if (currevent->data.meta.type == MIDI_META_SET_TEMPO)
                m_spmc = MIDI_spmc(m_midifile, currevent, m_soundrate);
            else if (currevent->data.meta.type == MIDI_META_END_OF_TRACK) {
                if (m_looping) {
                    int i;
                    m_eventpos = 0;
                    m_delta += eventdelta;
                    // fix buggy songs that forget to terminate notes held over loop point
                    // sdl_mixer does this as well
                    for (i = 0; i < 16; i++) {
                        fluid_synth_cc(m_synth, i, 123, 0); // ALL NOTES OFF
                        fluid_synth_cc(m_synth, i, 121, 0); // RESET ALL CONTROLLERS
                        fluid_synth_cc(m_synth, i, 7, 100); // reset volume
                    }
                    continue;
                }
                // stop, write leadout
                stop();
                samples = length - sampleswritten;
                if (samples) {
                    writeSamples(dest, samples);
                    sampleswritten += samples;
                    // timecodes no longer relevant
                    dest += samples * 2;
                }
                return;
            }
            break; // not interested in most metas
        default: //uhh
            break;
        }
        // event processed so advance midiclock
        m_delta += eventdelta;
        m_eventpos++;
    }

    if (samples + sampleswritten > length) { // broke due to next event being past the end of current render buffer
        // finish buffer, return
        samples = length - sampleswritten;
        if (samples) {
            writeSamples(dest, samples);
            sampleswritten += samples;
            m_delta -= samples; // save offset
            dest += samples * 2;
        }
    } else { // huh?
        return;
    }
}

#endif // HAVE_FLUIDSYNTH