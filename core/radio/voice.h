// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Voice prompts (CONFIG_VOICE_PROMPTS): spoken words and phrases from a pack in the data flash. The pack is built on a
// computer (tools/voice_pack.py: text to speech, then the firmware's own full-rate vocoder, core/mbe) and written with
// the CPS at VOICE_PACK_ADDR. A phrase is asked for by the hash of its text; when the pack has no recording of the
// whole text, its words are spoken one by one (those the pack has).
//
// Pack: "QVP1", u32 count, u32 reserved[2], then count entries sorted by hash { u32 hash, u32 offset from the pack's
// start, u16 frames, u16 0 }, then the frames (11 bytes each, IMBE_BYTES).
#ifndef RADIO_VOICE_H
#define RADIO_VOICE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VOICE_PACK_ADDR		0xC00000u	// data flash address (unused by the codeplug layout)
#define VOICE_WORDS_MAX		12		// words a phrase falls back to
#define VOICE_HASH_BASIS	2166136261u

// FNV-1a over the text's bytes, ASCII letters folded to lower case, spaces at both ends left out
uint32_t voice_hash(const char *s, size_t n);

// Radio task. op: VOICE_OP_PHRASE starts a phrase (the hash of its whole text; a phrase still playing is cut),
// VOICE_OP_WORD adds a word to fall back to, VOICE_OP_SAY looks the phrase up and starts it at level 1..100
enum { VOICE_OP_PHRASE, VOICE_OP_WORD, VOICE_OP_SAY, VOICE_OP_STOP };
void voice_request(uint8_t op, uint32_t hash, uint8_t level, bool shared);
void voice_service(void);	// keeps the frame queue filled from the flash (each radio task poll)
bool voice_pack_present(void);

// Audio side (beep.c): the next 20 ms of speech into pcm (AUDIO_BLOCK_SAMPLES), added to what is there. False when the
// phrase is over
bool voice_mix(int16_t *pcm, int32_t amp_q15);
void voice_audio_reset(void);
#endif
