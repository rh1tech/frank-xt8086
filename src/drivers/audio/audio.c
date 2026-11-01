/*
 * frank-xt8086 — an RP2350B acting as the whole chipset for a real 8086
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-xt8086
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "audio.h"

#include <stdio.h>
#include <string.h>

#include <hardware/clocks.h>
#include <hardware/dma.h>
#include <hardware/gpio.h>
#include <hardware/pwm.h>
#include <pico/time.h>

#include "adlib.h"
#include "xt8086.h"   // AUDIO_L_PIN, AUDIO_R_PIN

// 8-bit duty resolution: wrap 255 at clkdiv 1 puts the carrier at
// sys_clk/256, about 1.97 MHz at 504 MHz. Far enough above the audio band
// that the transducer and the HDMI encoder both average it away, and
// still eight full bits of level.
#define PWM_WRAP         255u
#define PWM_MID          128u

// Master volume on the final mix, both sources and both pins: 80 %.
// Applied before the clip, so it also buys back headroom rather than
// just scaling down a signal that already clipped.
#define MASTER_GAIN_NUM  4
#define MASTER_GAIN_DEN  5

// The PIT's input clock, as the 8253 model uses it.
#define PIT_HZ           1193182u

#ifdef AUDIO_R_PIN
#define AUDIO_PINS 2u
static const uint pins[AUDIO_PINS] = { AUDIO_L_PIN, AUDIO_R_PIN };
#else
#define AUDIO_PINS 1u
static const uint pins[AUDIO_PINS] = { AUDIO_L_PIN };
#endif

// One ping-pong pair of DMA channels per pin, both pairs reading the same
// two buffers off the same pacing timer. dma[p][0] plays buf[0].
static int      dma[AUDIO_PINS][2];
static uint     pacer;

// Two buffers of PWM levels, ping-ponged by the two DMA channels.
static uint16_t buf[2][AUDIO_BLOCK];

// Which buffer the DMA is *not* playing, and so is ours to refill.
static volatile int  refill = -1;
static volatile bool running;
static volatile bool enabled = true;

// Scratch for the OPL. 32-bit: EMU8950_LINEAR renders at that width.
static int32_t opl_samples[AUDIO_BLOCK];

// Where a fixed gain topped out (2.25x, measured peak ~14000): a small
// margin under the 8-bit duty cycle's 127, leaving headroom for the
// speaker's own contribution and the final hard clip's safety net.
#define OPL_TARGET_PEAK  110

// Floor under the compressor's envelope estimate: without one, silence
// between notes drives the estimate toward zero and the resulting gain
// toward infinity, turning the noise floor into audible hiss. 512 (the
// original value here) let the gain reach ~55x at the floor, which is
// not "quiet notes made audible", it is the noise floor and any faint
// crosstalk between voices amplified into audible grain -- raised to
// bound the floor gain to a much more conservative ~7x.
#define OPL_ENVELOPE_FLOOR 4096

// Running loudness estimate the compressor gains against. Persists
// across blocks, same as the speaker's phase does, so gain does not
// reset to maximum at the start of every 256-sample block.
static int32_t opl_envelope = OPL_ENVELOPE_FLOOR;

// --- speaker state, written from the bus interrupt -------------------------
static volatile uint16_t spk_reload = 0;
static volatile bool     spk_on     = false;
// Square-wave mode until the guest says otherwise: that is what every
// BIOS programs before its beep, and what audio_beep() needs.
static volatile uint8_t  spk_mode   = 3;

// Square-wave phase, advanced per sample on core 0.
static uint32_t spk_phase;

void audio_set_enabled(const bool on) { enabled = on; }

void audio_speaker_divisor(const uint16_t reload) { spk_reload = reload; }
void audio_speaker_gate(const bool on)            { spk_on = on; }
void audio_speaker_mode(const uint8_t mode)       { spk_mode = mode; }

// ---------------------------------------------------------------------------
// DMA
// ---------------------------------------------------------------------------

/*
 * DMA_IRQ_1, not _0.
 *
 * The VGA driver installs an *exclusive* handler on DMA_IRQ_0 for its
 * scanline chain. Adding a shared handler there first makes its
 * irq_set_exclusive_handler() panic -- and with PICO_PANIC_FUNCTION=0 a
 * panic is a silent hang, so the symptom is simply that the boot stops
 * after the audio line with nothing to say why.
 *
 * The two IRQs are equivalent for our purposes, so audio takes the one
 * video does not.
 */
static void dma_isr(void) {
    // Whichever channel just finished, rearm it for next time. Every
    // channel needs that, but only the left pair says a buffer is ours:
    // the right pair runs off the same DREQ and lags it by a few bus
    // cycles at most, so it has finished the buffer too by the time a
    // refill gets anywhere near it.
    for (uint p = 0; p < AUDIO_PINS; p++) {
        for (int i = 0; i < 2; i++) {
            const uint32_t bit = 1u << dma[p][i];
            if (!(dma_hw->ints1 & bit)) continue;
            dma_hw->ints1 = bit;
            dma_channel_set_read_addr(dma[p][i], buf[i], false);
            if (p == 0) refill = i;
        }
    }
}

void audio_init(void) {
    // GP44 and GP46 are on different slices (10 and 11), so each pin gets
    // its own slice setup and, below, its own DMA pair.
    for (uint p = 0; p < AUDIO_PINS; p++) {
        const uint slice = pwm_gpio_to_slice_num(pins[p]);
        gpio_set_function(pins[p], GPIO_FUNC_PWM);
        pwm_config c = pwm_get_default_config();
        pwm_config_set_clkdiv_int(&c, 1);
        pwm_config_set_wrap(&c, PWM_WRAP);
        pwm_init(slice, &c, true);
        pwm_set_chan_level(slice, pwm_gpio_to_channel(pins[p]), PWM_MID);
    }

    for (int i = 0; i < 2; i++)
        for (uint32_t s = 0; s < AUDIO_BLOCK; s++) buf[i][s] = PWM_MID;

    /*
     * Pacing.
     *
     * The DMA's fractional timer produces DREQs at sys_clk * num/den, and
     * both fields are 16 bits — so 44100/504000000 cannot be expressed
     * directly: reduced it is 7/80000, and 80000 does not fit. 1/11429
     * gives 44098.3 Hz on this clock, which is 0.004 % low and inaudible.
     *
     * Derived from the live clock rather than the compile-time constant so
     * a CPU_SPEED change does not silently retune every sound the machine
     * makes.
     */
    pacer = dma_claim_unused_timer(true);
    const uint32_t den = (clock_get_hz(clk_sys) + AUDIO_RATE_HZ / 2) / AUDIO_RATE_HZ;
    dma_timer_set_fraction(pacer, 1, (uint16_t)(den > 0xFFFFu ? 0xFFFFu : den));

    // Each channel plays one buffer into its pin's PWM compare register,
    // then chains to the other of its pair. The pairs free-run; the
    // interrupt only says which buffer became ours, it does not restart
    // anything.
    uint32_t start = 0;
    for (uint p = 0; p < AUDIO_PINS; p++) {
        const uint slice = pwm_gpio_to_slice_num(pins[p]);
        volatile void *cc = &((uint16_t *)&pwm_hw->slice[slice].cc)[pwm_gpio_to_channel(pins[p])];

        dma[p][0] = dma_claim_unused_channel(true);
        dma[p][1] = dma_claim_unused_channel(true);

        for (int i = 0; i < 2; i++) {
            const int ch = dma[p][i];
            dma_channel_config cfg = dma_channel_get_default_config(ch);
            channel_config_set_transfer_data_size(&cfg, DMA_SIZE_16);
            channel_config_set_read_increment(&cfg, true);
            channel_config_set_write_increment(&cfg, false);
            channel_config_set_dreq(&cfg, dma_get_timer_dreq(pacer));
            channel_config_set_chain_to(&cfg, dma[p][i ^ 1]);
            dma_channel_configure(ch, &cfg, cc, buf[i], AUDIO_BLOCK, false);
            dma_channel_set_irq1_enabled(ch, true);
        }
        start |= 1u << dma[p][0];
    }

    irq_set_exclusive_handler(DMA_IRQ_1, dma_isr);
    irq_set_enabled(DMA_IRQ_1, true);

    // Together, so the two pins start on the same sample.
    running = true;
    dma_start_channel_mask(start);

#ifdef AUDIO_R_PIN
    printf("[audio] PWM DAC on GP%d/GP%d (L/R), %lu Hz, %u-sample blocks\n",
           AUDIO_L_PIN, AUDIO_R_PIN,
#else
    printf("[audio] PWM DAC on GP%d (mono), %lu Hz, %u-sample blocks\n",
           AUDIO_L_PIN,
#endif
           (unsigned long)(clock_get_hz(clk_sys) / den), (unsigned)AUDIO_BLOCK);
}

// ---------------------------------------------------------------------------
// Mixing
// ---------------------------------------------------------------------------

// Render one block into buf[which].
static void fill(const int which) {
    if (!enabled) {
        // Idle level, not silence-by-stopping: see audio_set_enabled().
        for (uint32_t i = 0; i < AUDIO_BLOCK; i++) buf[which][i] = PWM_MID;
        return;
    }

    const bool have_opl = adlib_render(opl_samples, AUDIO_BLOCK);

    // The speaker's half-period in samples. A reload of 0 means 65536 on a
    // real 8253, and anything below a handful is ultrasonic anyway; both
    // end up silent rather than as a divide-by-zero.
    const uint32_t reload = spk_reload ? spk_reload : 65536u;
    const uint32_t rate   = clock_get_hz(clk_sys) / ((clock_get_hz(clk_sys) + AUDIO_RATE_HZ / 2) / AUDIO_RATE_HZ);
    const uint32_t half   = (uint32_t)(((uint64_t)reload * rate) / (PIT_HZ * 2u));
    // Mode 3 or its alias 7; see audio_speaker_mode() for the rest.
    const bool     beep   = spk_on && (spk_mode & 3u) == 3u && half > 0;

    for (uint32_t i = 0; i < AUDIO_BLOCK; i++) {
        int32_t s = 0;

        /*
         * A fixed gain tuned to the loudest measured moment (x2.25, peak
         * ~123/127) still read as quiet, because OPL music is mostly
         * quieter than its own peaks -- a few loud transients and a lot
         * of sustain well under them, the same reason a fixed-gain
         * recording can look "loud enough" on a meter and still sound
         * thin. What was missing was not headroom, it was raising the
         * quiet parts to meet the ceiling a linear multiply already had
         * to leave under 127 for the loud ones.
         *
         * This is an envelope-following compressor: a running estimate
         * of how loud the signal has *been*, attacking fast (a few
         * samples) so a sudden loud note does not sail through
         * unclamped before the estimate catches up, releasing slowly
         * (order ~100 ms) so it does not pump gain up and down inside a
         * single note's decay. Each sample's gain is set from that
         * estimate to land OPL_TARGET_PEAK at the top of its dynamic
         * range, whatever that range currently is -- loud passages get
         * roughly the old fixed gain, quiet ones get considerably more.
         *
         * OPL_ENVELOPE_FLOOR bounds the gain from above: without it,
         * near silence between notes would drive the estimate toward
         * zero and the resulting gain toward infinity, turning the
         * noise floor into audible hiss between every note.
         */
        if (have_opl) {
            const int32_t raw = opl_samples[i];
            const int32_t mag = raw < 0 ? -raw : raw;

            /*
             * Attack was >>2 (~6 samples, ~136us) -- inside the period
             * of every note the OPL2 can produce (even its highest
             * output frequencies are under a few kHz), so the gain was
             * being pulled up and down *within* single waveform cycles
             * instead of just at note onsets. That does not read as
             * pumping between notes, it reads as distortion on every
             * note, which is what got reported. >>7 (~128 samples,
             * ~2.9ms) still catches a note's onset before more than a
             * couple of cycles clip, but no longer chases the waveform
             * itself.
             */
            if (mag > opl_envelope) opl_envelope += (mag - opl_envelope) >> 7;  // attack, ~2.9 ms
            else                    opl_envelope += (mag - opl_envelope) >> 13; // release, ~186 ms

            if (opl_envelope < OPL_ENVELOPE_FLOOR) opl_envelope = OPL_ENVELOPE_FLOOR;

            // Pre-shifted by the same 8 bits the combined mix loses just
            // below, so this lands at OPL_TARGET_PEAK after that shift
            // rather than at OPL_TARGET_PEAK/256 of it.
            s += (raw * (OPL_TARGET_PEAK << 8)) / opl_envelope;
        }

        if (beep) {
            // A quarter of full scale. The speaker was always the loudest
            // thing on a PC and drowning the OPL under it would be
            // faithful but unpleasant.
            s += (spk_phase < half) ? 8192 : -8192;
            if (++spk_phase >= half * 2u) spk_phase = 0;
        }

        // Signed 16-bit to an 8-bit unsigned duty, clipped rather than
        // wrapped: a wrap turns a loud passage into a burst of noise, and
        // clipping at least sounds like the thing that was too loud.
        s = s * MASTER_GAIN_NUM / MASTER_GAIN_DEN;
        s >>= 8;
        if (s >  127) s =  127;
        if (s < -128) s = -128;
        buf[which][i] = (uint16_t)(s + PWM_MID);
    }
}

void audio_task(void) {
    const int which = refill;
    if (which < 0) return;
    refill = -1;
    fill(which);
}

void audio_beep(const uint32_t freq_hz, const uint32_t ms) {
    if (!running || !freq_hz || !enabled) return;

    // Drive the speaker model directly, then hand it back. This runs
    // before the 8086 exists, so there is nothing to conflict with.
    const uint16_t saved_reload = spk_reload;
    const bool     saved_gate   = spk_on;
    const uint8_t  saved_mode   = spk_mode;

    spk_reload = (uint16_t)(PIT_HZ / freq_hz);
    spk_on     = true;
    spk_mode   = 3;
    spk_phase  = 0;

    const absolute_time_t until = make_timeout_time_ms(ms);
    while (absolute_time_diff_us(get_absolute_time(), until) > 0) audio_task();

    spk_reload = saved_reload;
    spk_on     = saved_gate;
    spk_mode   = saved_mode;
    // One more block so the buffer that is about to play is silent rather
    // than the tail of the tone repeating until something else fills it.
    audio_task();
}
