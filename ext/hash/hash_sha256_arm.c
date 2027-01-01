/*-
 * Copyright 2021-2026 Tarsnap Backup Inc.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "php_hash.h"
#include "php_hash_sha.h"

#if defined(PHP_HASH_INTRIN_SHA256_ARM_NATIVE) || defined(PHP_HASH_INTRIN_SHA256_ARM_RESOLVER)

# include <arm_neon.h>

# if defined(PHP_HASH_INTRIN_SHA256_ARM_RESOLVER)
#  if defined(__clang__)
void SHA256_Transform_arm(uint32_t state[PHP_STATIC_RESTRICT 8], const uint8_t *blocks, size_t num_blocks) __attribute__((target("sha2")));
#  elif defined(__GNUC__)
void SHA256_Transform_arm(uint32_t state[PHP_STATIC_RESTRICT 8], const uint8_t *blocks, size_t num_blocks) __attribute__((target("+crypto")));
#  endif
# endif

/* Original implementation from libcperciva (alg/sha256_arm.c) follows.
 *
 * Modified to use `PHP_STATIC_RESTRICT` and to process multiple 64-byte blocks
 * per call while keeping state in vector registers.
 */

/* SHA256 round constants. */
static const uint32_t Krnd[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
	0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
	0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
	0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
	0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
	0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
	0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
	0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
	0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

/* Round computation. */
#define RND4(S, M, Kp) do {					\
	uint32x4_t S0_step;					\
	uint32x4_t Wk;						\
	S0_step = (S)[0];					\
	Wk = vaddq_u32((M), vld1q_u32(Kp));			\
	(S)[0] = vsha256hq_u32((S)[0], (S)[1], Wk);		\
	(S)[1] = vsha256h2q_u32((S)[1], S0_step, Wk);		\
} while (0)

/* Message schedule computation */
#define MSG4(X0, X1, X2, X3)					\
	(X0) = vsha256su1q_u32(vsha256su0q_u32((X0), (X1)), (X2), (X3))

/**
 * SHA256_Transform_arm(state, blocks, num_blocks):
 * Compute the SHA256 block compression function, transforming ${state} using
 * ${num_blocks} 64-byte blocks starting at ${blocks}.  This implementation
 * uses ARMv8 SHA256 instructions.
 */
void
SHA256_Transform_arm(uint32_t state[PHP_STATIC_RESTRICT 8],
    const uint8_t *blocks, size_t num_blocks)
{
	uint32x4_t Y[4];
	uint32x4_t S[2];
	uint32x4_t _state[2];
	int i;

	/* Load state. */
	_state[0] = vld1q_u32(&state[0]);
	_state[1] = vld1q_u32(&state[4]);

	while (num_blocks--) {
		/* 1. Prepare the first part of the message schedule W. */
		Y[0] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(&blocks[0])));
		Y[1] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(&blocks[16])));
		Y[2] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(&blocks[32])));
		Y[3] = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(&blocks[48])));

		/* 2. Initialize working variables. */
		S[0] = _state[0];
		S[1] = _state[1];

		/* 3. Mix. */
		for (i = 0; i < 64; i += 16) {
			RND4(S, Y[0], &Krnd[i + 0]);
			RND4(S, Y[1], &Krnd[i + 4]);
			RND4(S, Y[2], &Krnd[i + 8]);
			RND4(S, Y[3], &Krnd[i + 12]);

			if (i == 48)
				break;
			MSG4(Y[0], Y[1], Y[2], Y[3]);
			MSG4(Y[1], Y[2], Y[3], Y[0]);
			MSG4(Y[2], Y[3], Y[0], Y[1]);
			MSG4(Y[3], Y[0], Y[1], Y[2]);
		}

		/* 4. Mix local working variables into global state. */
		_state[0] = vaddq_u32(_state[0], S[0]);
		_state[1] = vaddq_u32(_state[1], S[1]);

		blocks += 64;
	}

	/* Store updated state. */
	vst1q_u32(&state[0], _state[0]);
	vst1q_u32(&state[4], _state[1]);
}

#endif
