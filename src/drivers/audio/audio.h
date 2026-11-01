/*
 * frank-xt8086 — an RP2350B acting as the whole chipset for a real 8086
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-xt8086
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * Two audio pins, two sound sources.
 *
 * GP46 is PWM_L and GP44 PWM_R (GP46 alone with UART_CONSOLE=ON; see
 * xt8086.h). Both sources are mono, so both pins play the same mix. The
 * PC speaker and the OPL2 both want them, so they stop being a
 * square-wave output and become a PWM DAC: a ~1.97 MHz carrier whose duty cycle is rewritten at
 * the sample rate by DMA, with both sources mixed in software.
 *
 * That is a strict improvement even ignoring the OPL. The speaker was a
 * hardware square wave whose frequency came from reprogramming the PWM
 * wrap register, which meant the PIT's channel-2 reload value and the
 * PWM's resolution were the same number — at a typical DOS reload of 1193
 * the duty resolution was eleven bits, and at a high-pitched 100 it was
 * seven. Synthesising the square wave instead decouples the two.
 *
 * Timing comes from a DMA pacing timer rather than a PWM wrap interrupt,
 * so nothing here needs servicing per sample: two DMA channels ping-pong
 * between two buffers, chained to each other, and core 0 refills whichever
 * one just drained.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

// 44.1 kHz. The OPL2's own output is band-limited well below this and
// core 0 has the headroom at 504 MHz; halve it first if anything starts
// missing frames.
#define AUDIO_RATE_HZ    44100u

// Samples per buffer. 256 is ~5.8 ms of latency and ~170 refills a
// second, which is comfortably slower than the 60 Hz frame tick that
// drives everything else on core 0.
#define AUDIO_BLOCK      256u

/*
 * Take over the audio pins and start the DAC running.
 *
 * Claims two DMA channels per pin and one DMA pacing timer. Must run before core
 * 1 releases the CPU: it allocates, and it reprograms the pin the guest
 * can start writing to the moment the 8086 is out of reset.
 */
void audio_init(void);

/*
 * Refill whichever buffer has drained. Core 0 only.
 *
 * Returns immediately when neither buffer is due, so it is cheap to call
 * from the main loop. Everything expensive — OPL synthesis, mixing —
 * happens here rather than in an interrupt.
 */
void audio_task(void);

// ---------------------------------------------------------------------------
// What the emulated chips tell us
// ---------------------------------------------------------------------------
//
// All of these are called from the bus interrupt, so all do nothing but
// store a number. The waveform is generated later, on core 0.

// PIT channel 2's reload value: the speaker's frequency divisor.
void audio_speaker_divisor(uint16_t reload);

/*
 * PIT channel 2's operating mode, bits 1-3 of its control word.
 *
 * Only mode 3 (and its alias 7) is a square wave. The others leave OUT
 * sitting at one level -- modes 0, 1, 4 and 5 change it once per count,
 * modes 2 and 6 dip it for a single 0.84 us input clock per period -- so
 * on a real PC they are a click at most. Loaders and timing loops use
 * channel 2 that way with port 61h's speaker bits left set, and playing
 * the count as a tone turned every one of them into a buzz.
 */
void audio_speaker_mode(uint8_t mode);

// Port 61h bits 0 and 1: the speaker gate.
void audio_speaker_gate(bool on);

/*
 * A tone straight out of the mixer, for the boot chime.
 *
 * Bypasses the guest entirely — the speaker model belongs to the 8086 and
 * this runs before the 8086 exists. Blocking, and only ever called during
 * bring-up.
 */
void audio_beep(uint32_t freq_hz, uint32_t ms);

/*
 * Silence, or not.
 *
 * Muting fills the blocks with the idle level rather than stopping the
 * DMA. The carrier keeps running and the pin stays at mid-scale, so
 * switching back on makes no click and there is no half-configured state
 * to get wrong -- the speaker and the OPL go on being modelled, they are
 * simply not listened to.
 */
void audio_set_enabled(bool on);
