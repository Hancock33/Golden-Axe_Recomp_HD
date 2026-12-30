/* ga_audio.c — dispositivo SDL2 + buffer circular (see ga_audio.h). */
#include "ga_audio.h"

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void audio_callback(void *user, Uint8 *stream, int len)
{
    GaAudio *a = (GaAudio *)user;

    a->cb_calls++;
    a->last_len = (unsigned)len;
    /* always S16 stereo (see ga_audio_open): 1 frame = 2 shorts = 4 bytes */
    ga_audio_mix(a, (short *)stream, (unsigned)(len / (2 * (int)sizeof(short))));
}

/* Opens the device in the format the game produces: S16, stereo, sample_rate. No change is
 * allowed (last argument 0), so SDL converts to whatever the hardware uses. The old
 * SDL_OpenAudio(&want, &have) let the device impose its own rate and channel count, which
 * the callback ignored: wrong speed at 48 kHz and garbage on 5.1/7.1 devices. */
int ga_audio_open(GaAudio *a, unsigned sample_rate)
{
    SDL_AudioSpec want, have;

    memset(a, 0, sizeof *a);
    a->sample_rate = sample_rate ? sample_rate : 44100;
    a->gain_q8 = GA_AUDIO_GAIN_PADRAO;
    a->target = GA_AUDIO_TARGET;
    a->fill_avg = GA_AUDIO_TARGET;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "[audio] SDL_InitSubSystem(AUDIO) falhou: %s\n",
                SDL_GetError());
        return 0;
    }

    memset(&want, 0, sizeof want);
    want.freq = (int)a->sample_rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audio_callback;
    want.userdata = a;
    memset(&have, 0, sizeof have);
    a->device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!a->device) {
        fprintf(stderr, "[audio] SDL_OpenAudioDevice falhou: %s\n", SDL_GetError());
        return 0;
    }
    a->have_freq = (unsigned)have.freq;
    a->have_samples = (unsigned)have.samples;
    a->have_channels = (unsigned)have.channels;
    a->have_format = (unsigned)have.format;
    a->want_format = (unsigned)want.format;
    a->driver = SDL_GetCurrentAudioDriver();
    a->opened = 1;
    SDL_PauseAudioDevice(a->device, 0);
    printf("[audio] dispositivo aberto: driver %s, %u Hz, %u canal(is), "
           "formato %04X, buffer %u amostras\n",
           a->driver ? a->driver : "?", a->have_freq, a->have_channels,
           a->have_format, a->have_samples);
    return 1;
}

void ga_audio_close(GaAudio *a)
{
    if (!a->opened)
        return;
    SDL_CloseAudioDevice(a->device);
    a->opened = 0;
}

void ga_audio_test_tone(GaAudio *a, int on)
{
    a->test_tone = on ? 1 : 0;
}

void ga_audio_set_gain(GaAudio *a, int q8)
{
    a->gain_q8 = q8 > 0 ? q8 : GA_AUDIO_GAIN_PADRAO;
}

void ga_audio_ym2612(GaAudio *a, unsigned char addr, unsigned char data)
{
    a->ym_writes++;
    a->last_ym_addr = addr;
    a->last_ym_data = data;
}

void ga_audio_psg(GaAudio *a, unsigned char data)
{
    a->psg_writes++;
    a->last_psg = data;
}

static int ring_put(GaAudio *a, double sample)
{
    unsigned next = (a->wr + 1u) % GA_AUDIO_RING;
    int v = (int)sample * a->gain_q8 / 256;  /* ganho mestre (Q8) */
    short s;
    if (next == a->rd)
        return 0;                            /* cheio: descarta o resto */
    if (v > 32767) v = 32767;
    if (v < -32768) v = -32768;
    s = (short)v;
    a->ring[a->wr] = s;
    a->wr = next;
    v = s < 0 ? -s : s;
    if (v > a->peak_push)
        a->peak_push = v;
    a->sum2_push += (double)s * (double)s;
    a->win_push++;
    a->produced++;
    return 1;
}

/* Rate control: the game clock and the sound card clock are never exactly equal, so the
 * ring would slowly empty or fill up. The samples are stretched or squeezed (at most 1.5%,
 * linear interpolation) to keep it around `target`. At exactly 1.0 they pass
 * unchanged. The level is averaged so the pitch does not wobble with each callback. */
void ga_audio_push(GaAudio *a, const short *mono, unsigned n)
{
    unsigned i;
    double fill = (double)((a->wr - a->rd) % GA_AUDIO_RING), step;

    a->fill_avg += (fill - a->fill_avg) / 32.0;
    step = (a->fill_avg - a->target) / a->target * 0.03;
    if (step > 0.015) step = 0.015;
    if (step < -0.015) step = -0.015;
    step += 1.0;
    for (i = 0; i < n; i++) {
        for (; a->rs_pos < 1.0; a->rs_pos += step)
            if (!ring_put(a, a->rs_prev + (mono[i] - a->rs_prev) * a->rs_pos))
                return;
        a->rs_pos -= 1.0;
        a->rs_prev = mono[i];
    }
}

void ga_audio_mix(GaAudio *a, short *dst, unsigned frames)
{
    unsigned i;

    if (a->test_tone) {
        /* 440 Hz tone: phase at 16.16 (advance = 440 * 65536 / rate). */
        unsigned step = (unsigned)((440u * 65536u) / a->sample_rate);
        for (i = 0; i < frames; i++) {
            short s = (a->phase & 0x8000u) ? 6000 : (short)-6000;
            dst[2 * i] = s;
            dst[2 * i + 1] = s;
            a->phase += step;
        }
    } else {
        /* (Re)start only with a reserve in the ring: one longer pause is less audible than
         * a click in every callback. */
        if (!a->playing && (a->wr - a->rd) % GA_AUDIO_RING >= a->target)
            a->playing = 1;
        for (i = 0; i < frames; i++) {
            short s;
            if (a->playing && a->rd != a->wr) {
                s = a->ring[a->rd];
                a->rd = (a->rd + 1u) % GA_AUDIO_RING;
            } else {
                if (a->playing && a->target < GA_AUDIO_TARGET_MAX)
                    a->target += 1024;       /* the game delivers in bursts: more reserve */
                a->playing = 0;
                a->underruns++;
                s = (short)(a->last_out * 63 / 64);   /* fades out: no click */
            }
            a->last_out = s;
            dst[2 * i] = s;
            dst[2 * i + 1] = s;
            if (s) {
                int v = s < 0 ? -(int)s : (int)s;
                if (v > a->peak_mix)
                    a->peak_mix = v;
                a->sum2_mix += (double)s * (double)s;
            }
            a->win_mix++;
            a->consumed++;
        }
    }
    a->frames += frames;
}

void ga_audio_report(GaAudio *a, const char *tag, int reset)
{
    double rms_p = a->win_push ? sqrt(a->sum2_push / (double)a->win_push) : 0.0;
    double rms_m = a->win_mix ? sqrt(a->sum2_mix / (double)a->win_mix) : 0.0;

    printf("[audio] %s: produzido %llu amostras (pico %d, rms %.0f) | "
           "consumido %llu (pico %d, rms %.0f, subruns %llu, %llu cb, "
           "ultimo len %u B)%s\n",
           tag ? tag : "", a->win_push, a->peak_push, rms_p,
           a->win_mix, a->peak_mix, rms_m, a->underruns, a->cb_calls,
           a->last_len, a->opened ? "" : " [dispositivo NAO aberto]");
    if (reset) {
        a->win_push = a->win_mix = 0;
        a->peak_push = a->peak_mix = 0;
        a->sum2_push = a->sum2_mix = 0.0;
        a->underruns = 0;
        a->cb_calls = 0;
    }
}
