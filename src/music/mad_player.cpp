#include "mad_player.hpp"

#ifdef HAVE_MAD

#include "utils.hpp"

const char* MadPlayer::getName() {
    return "mad mp3 player";
}

int MadPlayer::init(int samplerate) {
    mad_stream_init(&m_stream);
    mad_frame_init(&m_frame);
    mad_synth_init(&m_synth);
    mad_header_init(&m_header);
    m_samplerate_target = samplerate;
    return 1;
}

void MadPlayer::shutdown(void) {
    mad_synth_finish(&m_synth);
    mad_frame_finish(&m_frame);
    mad_stream_finish(&m_stream);
    mad_header_finish(&m_header);
}

bool MadPlayer::registerSong(std::span<char> data) {
    int i;
    int maxtry;
    int success = 0;

    // the MP3 standard doesn't include any global file header.  the only way to tell filetype
    // is to start decoding stuff.  you can't be too strict however because MP3 is resilient to
    // crap in the stream.

    // this routine is a bit slower than it could be, but apparently there are lots of files out
    // there with some dodgy stuff at the beginning.

    // if the stream begins with an ID3v2 magic, search hard and long for our first valid header
    if (std::memcmp(data.data(), "ID3", 3) == 0) maxtry = 100;
    // otherwise, search for not so long
    else
        maxtry = 20;

    mad_stream_buffer(&m_stream, (const unsigned char*)data.data(), data.size());

    for (i = 0; i < maxtry; i++) {
        if (mad_header_decode(&m_header, &m_stream) != 0) {
            if (!MAD_RECOVERABLE(m_stream.error)) {
                return false;
            }
        } else {
            success++;
        }
    }

    // 80% to pass
    if (success < maxtry * 8 / 10) {
        return false;
    }

    spdlog::info("MadPlayer::registerSong succeed. bitrate {} samplerate {}", m_header.bitrate, m_header.samplerate);

    m_data = data.data();
    m_len = data.size();
    return true;
}

void MadPlayer::setVolume(float v) {
    m_volume = std::round(v);
}

void MadPlayer::pause(void) {
    m_paused = 1;
}

void MadPlayer::resume(void) {
    m_paused = 0;
}

void MadPlayer::unregisterSong() { // nothing to do
    m_data = NULL;
    m_playing = 0;
}

void MadPlayer::play(bool looping) {
    mad_stream_buffer(&m_stream, (const unsigned char*)m_data, m_len);

    m_playing = 1;
    m_looping = looping;
    m_leftoversamps = 0;
    m_leftoversamppos = 0;
}

void MadPlayer::stop() {
    m_playing = 0;
}

// convert from mad's internal fixed point representation
short MadPlayer::fixToShort(mad_fixed_t f) {
    // clip
    if (f < -MAD_F_ONE) f = -MAD_F_ONE;
    if (f > MAD_F_ONE) f = MAD_F_ONE;
    // apply volume before conversion to 16bit
    f /= 15;
    f *= m_volume;
    f >>= (MAD_F_FRACBITS - 15);

    return (short)f;
}

void MadPlayer::renderEx(void* dest, unsigned nsamp) {
    short* sout = (short*)dest;

    int localerrors = 0;

    if (!m_playing || m_paused) {
        memset(dest, 0, nsamp * 4);
        return;
    }

    while (1) {
        // write any leftover data from last MP3 frame
        while (m_leftoversamps > 0 && nsamp > 0) {
            short s = fixToShort(m_synth.pcm.samples[0][m_leftoversamppos]);
            *sout++ = s;
            if (m_synth.pcm.channels == 2) s = fixToShort(m_synth.pcm.samples[1][m_leftoversamppos]);
            // if mono, just duplicate the first channel again
            *sout++ = s;

            m_leftoversamps -= 1;
            m_leftoversamppos += 1;
            nsamp -= 1;
        }
        if (nsamp == 0) return; // done

        // decode next valid MP3 frame
        while (mad_frame_decode(&m_frame, &m_stream) != 0) {
            if (MAD_RECOVERABLE(m_stream.error)) { // unspecified problem with one frame.
                // try the next frame, but bail if we get a bunch of crap in a row;
                // likely indicates a larger problem (and if we don't bail, we could
                // spend arbitrarily long amounts of time looking for the next good
                // packet)
                localerrors++;
                if (localerrors == 10) {
                    spdlog::warn("mad_frame_decode: Lots of errors.  Most recent %s\n", mad_stream_errorstr(&m_stream));
                    m_playing = 0;
                    memset(sout, 0, nsamp * 4);
                    return;
                }
            } else if (m_stream.error == MAD_ERROR_BUFLEN) { // EOF
                // FIXME: in order to not drop the last frame, there must be at least MAD_BUFFER_GUARD
                // of extra bytes (with value 0) at the end of the file.  current implementation
                // drops last frame
                if (m_looping) { // rewind, then go again
                    mad_stream_buffer(&m_stream, (const unsigned char*)m_data, m_len);
                    continue;
                } else { // stop
                    m_playing = 0;
                    memset(sout, 0, nsamp * 4);
                    return;
                }
            } else { // oh well.
                spdlog::warn("mad_frame_decode: Unrecoverable error %s\n", mad_stream_errorstr(&m_stream));
                m_playing = 0;
                memset(sout, 0, nsamp * 4);
                return;
            }
        }

        // got a good frame, so synth it and dispatch it.
        mad_synth_frame(&m_synth, &m_frame);
        m_leftoversamps = m_synth.pcm.length;
        m_leftoversamppos = 0;
    }
    // NOT REACHED
}

void MadPlayer::render(void* dest, unsigned nsamp) {
    utils::resampleStream(
        dest,
        nsamp,
        [&](void* dest, unsigned nsamp) { renderEx(dest, nsamp); },
        m_header.samplerate,
        m_samplerate_target);
}

#endif // HAVE_MAD