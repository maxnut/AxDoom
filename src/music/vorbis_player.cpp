#include "vorbis_player.hpp"

#ifdef HAVE_VORBIS

#include "utils.hpp"

#include <vorbis/codec.h>

// io callbacks

static size_t vread(void* dst, size_t s, size_t n, void* src) {
    auto* io = static_cast<VorbIO*>(src);

    size_t size = s * n;

    if (io->pos + size > io->len) size = io->len - io->pos;

    memcpy(dst, io->data + io->pos, size);
    io->pos += size;

    return size;
}

static int vseek(void* src, ogg_int64_t offset, int whence) {
    auto* io = static_cast<VorbIO*>(src);

    ogg_int64_t desired_pos;

    switch (whence) {
    case SEEK_SET:
        desired_pos = offset;
        break;

    case SEEK_CUR:
        desired_pos = static_cast<ogg_int64_t>(io->pos) + offset;
        break;

    case SEEK_END:
        desired_pos = static_cast<ogg_int64_t>(io->len) + offset;
        break;

    default:
        return -1;
    }

    if (desired_pos < 0 || desired_pos > static_cast<ogg_int64_t>(io->len)) return -1;

    io->pos = static_cast<size_t>(desired_pos);
    return 0;
}

static long vtell(void* src) {
    auto* io = static_cast<VorbIO*>(src);
    return static_cast<long>(io->pos);
}

ov_callbacks vcallback = {vread, vseek, NULL, vtell};

const char* VorbisPlayer::getName() {
    return "vorbis player";
}

// http://zdoom.org/wiki/Audio_loop
// it's hard to accurately implement a grammar with "etc" in the spec,
// so weird edge cases are likely not the same
#ifdef ZDOOM_AUDIO_LOOP
static unsigned parsetag(const char* str, int samplerate) {
    int ret = 0;
    int seendot = 0; // number of dots seen so far
    int mult = 1; // place value of next digit out
    int seencolon = 0; // number of colons seen so far
    int digincol = 0; // number of digits in current group
    // (needed to track switch between colon)

    const char* pos = str + strlen(str) - 1;

    for (; pos >= str; pos--) {
        if (*pos >= '0' && *pos <= '9') {
            ret += (*pos - '0') * mult;
            mult *= 10;
            digincol++;
        } else if (*pos == '.') {
            if (seencolon || seendot) return 0;
            seendot = 1;
            // convert decimal to samplerate and move on
            ret *= samplerate;
            ret /= mult;
            mult = samplerate;
            digincol = 0;
        } else if (*pos == ':') {
            if (seencolon == 2) // no mention of anything past hours in spec
                return 0;
            seencolon++;
            mult *= 6;

            // the spec is kind of vague and says lots of things can be left out,
            // so constructs like mmm:ss and hh::ss are allowed
            while (digincol > 1) {
                digincol--;
                mult /= 10;
            }
            while (digincol < 1) {
                digincol++;
                mult *= 10;
            }
            digincol = 0;
        } else
            return 0;
    }
    if (seencolon && !seendot) { // HH:MM:SS, but we never converted to samples
        return ret * samplerate;
    }
    // either flat pcm or :. in which case everything was converted already
    return ret;
}
#endif // ZDOOM_AUDIO_LOOP

#ifdef _MSC_VER
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <delayimp.h>
#endif

int VorbisPlayer::init(int samplerate) {
    m_samplerate_target = samplerate;
    return 1;
}

void VorbisPlayer::shutdown() {
    // nothing to do
}

bool VorbisPlayer::registerSong(std::span<char> data) {
    int i;
    vorbis_info* vinfo;
#ifdef ZDOOM_AUDIO_LOOP
    vorbis_comment* vcom;
#endif // ZDOOM_AUDIO_LOOP

    m_io.data = (const char*)data.data();
    m_io.len = data.size();
    m_io.pos = 0;

// This is required to interface with vorbis (I guess)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-qual"
    i = ov_test_callbacks((void*)&m_io, &vf, NULL, 0, vcallback);
#pragma GCC diagnostic pop

    if (i != 0) {
        return false;
    }
    i = ov_test_open(&vf);

    if (i != 0) {
        ov_clear(&vf);
        return false;
    }

    vinfo = ov_info(&vf, -1);
    m_samplerate_in = vinfo->rate;

#ifdef ZDOOM_AUDIO_LOOP
    // parse LOOP_START LOOP_END tags
    m_loop_from = 0;
    m_loop_to = 0;

    vcom = ov_comment(&vf, -1);
    for (i = 0; i < vcom->comments; i++) {
        if (strncmp("LOOP_START=", vcom->user_comments[i], 11) == 0)
            m_loop_to = parsetag(vcom->user_comments[i] + 11, m_samplerate_in);
        else if (strncmp("LOOP_END=", vcom->user_comments[i], 9) == 0)
            m_loop_from = parsetag(vcom->user_comments[i] + 9, m_samplerate_in);
    }
    if (m_loop_from == 0)
        m_loop_from = 0xffffffff;
    else if (m_loop_to >= m_loop_from)
        m_loop_to = 0;
#endif // ZDOOM_AUDIO_LOOP

    // handle not used
    return true;
}

void VorbisPlayer::setVolume(float v) {
    m_volume = std::round(v);
}

void VorbisPlayer::pause() {
    m_paused = true;
}

void VorbisPlayer::resume() {
    m_paused = false;
}

void VorbisPlayer::unregisterSong() {
    m_io.data = NULL;
    ov_clear(&vf);
    m_playing = false;
}

void VorbisPlayer::play(bool looping) {
    ov_raw_seek_lap(&vf, 0);

    m_playing = true;
    m_looping = looping;
#ifdef ZDOOM_AUDIO_LOOP
    m_total_pos = 0;
#endif // ZDOOM_AUDIO_LOOP
}

void VorbisPlayer::stop() {
    m_playing = false;
}

void VorbisPlayer::renderEx(void* dest, unsigned nsamp) {
    // no workie on files that dynamically change sampling rate

    short* sout = (short*)dest;

    int bitstreamnum; // not used

    float** pcmdata;

    float multiplier;

    int localerrors = 0;

    //int nchannel;
    //int freq;
    int numread;

    int i;

    // this call needs to be moved if support for changed number
    // of channels in middle of file is wanted
    vorbis_info* vinfo = ov_info(&vf, -1);

    if (!m_playing || m_paused) {
        memset(dest, 0, nsamp * 4);
        return;
    }

    while (nsamp > 0) {
#ifdef ZDOOM_AUDIO_LOOP
        // don't use custom loop end point when not in looping mode
        if (m_looping && m_total_pos + nsamp > m_loop_from)
            numread = ov_read_float(&vf, &pcmdata, m_loop_from - m_total_pos, &bitstreamnum);
        else
#endif // ZDOOM_AUDIO_LOOP
            numread = ov_read_float(&vf, &pcmdata, nsamp, &bitstreamnum);
        if (numread == OV_HOLE) { // recoverable error, but discontinue if we get too many
            localerrors++;
            if (localerrors == 10) {
                spdlog::warn("VorbisPlayer::render: many errors.  aborting");
                m_playing = false;
                memset(sout, 0, nsamp * 4);
                return;
            }
            continue;
        } else if (numread == 0) { // EOF
            if (m_looping) {
#ifdef ZDOOM_AUDIO_LOOP
                ov_pcm_seek_lap(&vf, m_loop_to);
                m_total_pos = m_loop_to;
#else // ZDOOM_AUDIO_LOOP
                ov_raw_seek_lap(&vf, 0);
#endif // ZDOOM_AUDIO_LOOP
                continue;
            } else {
                m_playing = false;
                memset(sout, 0, nsamp * 4);
                return;
            }
        } else if (numread < 0) { // unrecoverable errror
            spdlog::error("VorbisPlayer::render: unrecoverable error");
            m_playing = false;
            memset(sout, 0, nsamp * 4);
            return;
        }

        multiplier = 16384.0f / 15.0f * m_volume;
        // volume and downmix
        if (vinfo->channels == 2) {
            for (i = 0; i < numread; i++, sout += 2) { // data is preclipped?
                sout[0] = (short)(pcmdata[0][i] * multiplier);
                sout[1] = (short)(pcmdata[1][i] * multiplier);
            }
        } else // mono
        {
            for (i = 0; i < numread; i++, sout += 2) {
                sout[0] = sout[1] = (short)(pcmdata[0][i] * multiplier);
            }
        }
        nsamp -= numread;
#ifdef ZDOOM_AUDIO_LOOP
        m_total_pos += numread;
#endif // ZDOOM_AUDIO_LOOP
    }
}

void VorbisPlayer::render(void* dest, unsigned nsamp) {
    utils::resampleStream(
        dest, nsamp, [&](void* d, unsigned n) { renderEx(d, n); }, m_samplerate_in, m_samplerate_target);
}

#endif // HAVE_VORBIS