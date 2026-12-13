// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Voice prompts (voice.h)
#include "voice.h"
#include <string.h>
#include "config.h"
#include "board.h"
#include "beep.h"
#include "mbe/imbe.h"
#include "radio/radio.h"

#if CONFIG_VOICE_PROMPTS

#define LOAD(x)		__atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x, v)	__atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

#define VQ		32u		// frames queued ahead of the audio callback (640 ms), a power of two
#define CLIPS_MAX	(VOICE_WORDS_MAX + 1)
#define GAP_FRAMES	3		// silence between two clips

uint32_t voice_hash(const char *s, size_t n)
{
	while (n && *s == ' ') {
		s++;
		n--;
	}
	while (n && s[n - 1] == ' ')
		n--;
	uint32_t h = VOICE_HASH_BASIS;
	for (size_t i = 0; i < n; i++) {
		uint8_t c = (uint8_t)s[i];
		if (c >= 'A' && c <= 'Z')
			c = (uint8_t)(c + 32);
		h = (h ^ c) * 16777619u;
	}
	return h;
}

static bool flash_read(uint32_t addr, void *buf, uint32_t len)
{
	return board.flash != NULL && board.flash->size != 0 && board.flash->read(addr, buf, len);
}

// --- the pack ---
static uint32_t pack_count;	// 0: none (read at the first use)
static bool pack_read;

bool voice_pack_present(void)
{
	if (!pack_read) {
		uint8_t h[8];
		pack_read = true;
		pack_count = 0;
		if (flash_read(VOICE_PACK_ADDR, h, sizeof h) && memcmp(h, "QVP1", 4) == 0) {
			uint32_t n;
			memcpy(&n, h + 4, 4);
			pack_count = n < 100000u ? n : 0;
		}
	}
	return pack_count != 0;
}

static bool pack_find(uint32_t hash, uint32_t *addr, uint16_t *frames)
{
	if (!voice_pack_present())
		return false;
	uint32_t lo = 0, hi = pack_count;
	while (lo < hi) {
		uint32_t mid = (lo + hi) / 2;
		uint8_t e[12];
		if (!flash_read(VOICE_PACK_ADDR + 16u + mid * 12u, e, sizeof e))
			return false;
		uint32_t h, off;
		memcpy(&h, e, 4);
		if (h == hash) {
			memcpy(&off, e + 4, 4);
			memcpy(frames, e + 8, 2);
			*addr = VOICE_PACK_ADDR + off;
			return *frames != 0;
		}
		if (h < hash)
			lo = mid + 1;
		else
			hi = mid;
	}
	return false;
}

// --- the phrase being built, and the clips playing (radio task) ---
static uint32_t ph_hash, ph_words[VOICE_WORDS_MAX];
static uint8_t ph_nwords;
static struct {
	uint32_t addr;
	uint16_t frames;
} clips[CLIPS_MAX];
static uint8_t n_clips, clip_i;
static uint16_t clip_pos;	// frames of clips[clip_i] queued; then GAP_FRAMES of silence
static uint8_t gap_left;
static bool playing;

// Queue: producer the radio task (head), consumer the audio callback (tail)
static uint8_t vq[VQ][IMBE_BYTES];
static uint8_t vq_head, vq_tail;
static volatile bool vq_done;	// nothing more will be queued for this phrase
static volatile uint8_t vq_gen, cb_gen;	// a new phrase: the callback restarts its decoder

static void queue_reset(void)
{
	STORE(vq_done, true);
	STORE(vq_tail, LOAD(vq_head));	// the callback skips what is left
	n_clips = clip_i = 0;
	clip_pos = 0;
	gap_left = 0;
	playing = false;
}

void voice_request(uint8_t op, uint32_t hash, uint8_t level, bool shared)
{
	switch (op) {
	case VOICE_OP_PHRASE:
		ph_hash = hash;
		ph_nwords = 0;
		break;
	case VOICE_OP_WORD:
		if (ph_nwords < VOICE_WORDS_MAX)
			ph_words[ph_nwords++] = hash;
		break;
	case VOICE_OP_STOP:
		queue_reset();
		break;
	case VOICE_OP_SAY: {
		queue_reset();
		uint32_t a;
		uint16_t f;
		if (pack_find(ph_hash, &a, &f)) {
			clips[0].addr = a;
			clips[0].frames = f;
			n_clips = 1;
		} else {
			for (uint8_t i = 0; i < ph_nwords && n_clips < CLIPS_MAX; i++) {
				if (pack_find(ph_words[i], &a, &f)) {
					clips[n_clips].addr = a;
					clips[n_clips].frames = f;
					n_clips++;
				}
			}
		}
		if (n_clips == 0)
			return;
		playing = true;
		STORE(vq_gen, (uint8_t)(vq_gen + 1));
		STORE(vq_done, false);
		voice_service();	// the first frames before the stream asks for them
		beep_play(BEEP_VOICE, level, shared);
		break;
	}
	default:
		break;
	}
}

void voice_service(void)
{
	if (!playing)
		return;
	for (;;) {
		uint8_t h = vq_head;
		if ((uint8_t)(h - LOAD(vq_tail)) >= VQ)
			return;		// full
		if (clip_i >= n_clips) {
			playing = false;
			STORE(vq_done, true);
			return;
		}
		uint8_t *slot = vq[h & (VQ - 1u)];
		if (clip_pos < clips[clip_i].frames) {
			// as many frames as fit in one read, up to the end of the clip
			uint32_t room = VQ - (uint8_t)(h - LOAD(vq_tail));
			uint32_t to_end = VQ - (h & (VQ - 1u));
			uint32_t left = clips[clip_i].frames - clip_pos;
			uint32_t n = room < to_end ? room : to_end;
			n = n < left ? n : left;
			if (!flash_read(clips[clip_i].addr + (uint32_t)clip_pos * IMBE_BYTES, slot, n * IMBE_BYTES)) {
				queue_reset();
				return;
			}
			clip_pos = (uint16_t)(clip_pos + n);
			STORE(vq_head, (uint8_t)(h + n));
			if (clip_pos >= clips[clip_i].frames)
				gap_left = GAP_FRAMES;
			continue;
		}
		if (gap_left) {
			memcpy(slot, imbe_silence, IMBE_BYTES);
			gap_left--;
			STORE(vq_head, (uint8_t)(h + 1));
			continue;
		}
		clip_i++;
		clip_pos = 0;
	}
}

// --- the audio side ---
// The decoder in main RAM, not the CCM: the CCM left over is the RTOS heap (every task stack), and 3.6 KB less there
// ran the DMR task out of heap during a CPS write (crash log kind 3, 2026-12-13)
static imbe_dec_state_t d_st;
static mbe_params_t d_pr;
static mbe_state_t d_ms;
static mbe_frame_t d_prev, d_cur;
static int32_t d_buf[MBE_BUF_WORDS];
static imbe_mem_t dec;

void voice_audio_reset(void)
{
	dec.s = &d_st;
	dec.p = &d_pr;
	dec.mbe.s = &d_ms;
	dec.mbe.prev = &d_prev;
	dec.mbe.cur = &d_cur;
	dec.mbe.buf = d_buf;
	imbe_dec_init(&dec);
}

bool voice_mix(int16_t *pcm, int32_t amp_q15)
{
	uint8_t g = LOAD(vq_gen);
	if (g != cb_gen) {
		cb_gen = g;
		voice_audio_reset();
	}
	uint8_t t = vq_tail;
	if (t == LOAD(vq_head)) {
		return !LOAD(vq_done);	// late: a silent block, unless the phrase is over
	}
	int16_t spk[AUDIO_BLOCK_SAMPLES];
	imbe_dec_frame(&dec, vq[t & (VQ - 1u)], 0, spk);
	STORE(vq_tail, (uint8_t)(t + 1));
	for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
		int32_t v = pcm[i] + ((int32_t)spk[i] * amp_q15 >> 15) * 2;
		pcm[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
	}
	return true;
}

#endif
