/*-
 * Copyright (c) 2021 The FreeBSD Foundation
 *
 * This software was developed by Andrew Turner under sponsorship from
 * the FreeBSD Foundation.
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

#if defined(PHP_HASH_INTRIN_SHA512_ARM_NATIVE) || defined(PHP_HASH_INTRIN_SHA512_ARM_RESOLVER)

# include <arm_neon.h>

# if defined(PHP_HASH_INTRIN_SHA512_ARM_RESOLVER)
#  if defined(__clang__)
void SHA512_Transform_arm(uint64_t state[PHP_STATIC_RESTRICT 8], const uint8_t *blocks, size_t num_blocks) __attribute__((target("sha3")));
#  elif defined(__GNUC__)
#   if __GNUC__ >= 13
void SHA512_Transform_arm(uint64_t state[PHP_STATIC_RESTRICT 8], const uint8_t *blocks, size_t num_blocks) __attribute__((target("+sha3")));
#   else
void SHA512_Transform_arm(uint64_t state[PHP_STATIC_RESTRICT 8], const uint8_t *blocks, size_t num_blocks) __attribute__((target("arch=armv8.2-a+sha3")));
#   endif
#  endif
# endif

/* Original implementation from FreeBSD (sys/crypto/sha2/sha512c_arm64.c) follows.
 *
 * Modified to use `PHP_STATIC_RESTRICT`, byte-aligned vector loads (`vld1q_u8`),
 * self-contained round constants, and to process multiple 128-byte blocks per
 * call while keeping state in vector registers.
 */

/* SHA512 round constants. */
static const uint64_t Krnd[80] = {
	UINT64_C(0x428a2f98d728ae22), UINT64_C(0x7137449123ef65cd),
	UINT64_C(0xb5c0fbcfec4d3b2f), UINT64_C(0xe9b5dba58189dbbc),
	UINT64_C(0x3956c25bf348b538), UINT64_C(0x59f111f1b605d019),
	UINT64_C(0x923f82a4af194f9b), UINT64_C(0xab1c5ed5da6d8118),
	UINT64_C(0xd807aa98a3030242), UINT64_C(0x12835b0145706fbe),
	UINT64_C(0x243185be4ee4b28c), UINT64_C(0x550c7dc3d5ffb4e2),
	UINT64_C(0x72be5d74f27b896f), UINT64_C(0x80deb1fe3b1696b1),
	UINT64_C(0x9bdc06a725c71235), UINT64_C(0xc19bf174cf692694),
	UINT64_C(0xe49b69c19ef14ad2), UINT64_C(0xefbe4786384f25e3),
	UINT64_C(0x0fc19dc68b8cd5b5), UINT64_C(0x240ca1cc77ac9c65),
	UINT64_C(0x2de92c6f592b0275), UINT64_C(0x4a7484aa6ea6e483),
	UINT64_C(0x5cb0a9dcbd41fbd4), UINT64_C(0x76f988da831153b5),
	UINT64_C(0x983e5152ee66dfab), UINT64_C(0xa831c66d2db43210),
	UINT64_C(0xb00327c898fb213f), UINT64_C(0xbf597fc7beef0ee4),
	UINT64_C(0xc6e00bf33da88fc2), UINT64_C(0xd5a79147930aa725),
	UINT64_C(0x06ca6351e003826f), UINT64_C(0x142929670a0e6e70),
	UINT64_C(0x27b70a8546d22ffc), UINT64_C(0x2e1b21385c26c926),
	UINT64_C(0x4d2c6dfc5ac42aed), UINT64_C(0x53380d139d95b3df),
	UINT64_C(0x650a73548baf63de), UINT64_C(0x766a0abb3c77b2a8),
	UINT64_C(0x81c2c92e47edaee6), UINT64_C(0x92722c851482353b),
	UINT64_C(0xa2bfe8a14cf10364), UINT64_C(0xa81a664bbc423001),
	UINT64_C(0xc24b8b70d0f89791), UINT64_C(0xc76c51a30654be30),
	UINT64_C(0xd192e819d6ef5218), UINT64_C(0xd69906245565a910),
	UINT64_C(0xf40e35855771202a), UINT64_C(0x106aa07032bbd1b8),
	UINT64_C(0x19a4c116b8d2d0c8), UINT64_C(0x1e376c085141ab53),
	UINT64_C(0x2748774cdf8eeb99), UINT64_C(0x34b0bcb5e19b48a8),
	UINT64_C(0x391c0cb3c5c95a63), UINT64_C(0x4ed8aa4ae3418acb),
	UINT64_C(0x5b9cca4f7763e373), UINT64_C(0x682e6ff3d6b2b8a3),
	UINT64_C(0x748f82ee5defb2fc), UINT64_C(0x78a5636f43172f60),
	UINT64_C(0x84c87814a1f0ab72), UINT64_C(0x8cc702081a6439ec),
	UINT64_C(0x90befffa23631e28), UINT64_C(0xa4506cebde82bde9),
	UINT64_C(0xbef9a3f7b2c67915), UINT64_C(0xc67178f2e372532b),
	UINT64_C(0xca273eceea26619c), UINT64_C(0xd186b8c721c0c207),
	UINT64_C(0xeada7dd6cde0eb1e), UINT64_C(0xf57d4f7fee6ed178),
	UINT64_C(0x06f067aa72176fba), UINT64_C(0x0a637dc5a2c898a6),
	UINT64_C(0x113f9804bef90dae), UINT64_C(0x1b710b35131c471b),
	UINT64_C(0x28db77f523047d84), UINT64_C(0x32caab7b40c72493),
	UINT64_C(0x3c9ebe0a15c9bebc), UINT64_C(0x431d67c49c100d4c),
	UINT64_C(0x4cc5d4becb3e42b6), UINT64_C(0x597f299cfc657e2a),
	UINT64_C(0x5fcb6fab3ad6faec), UINT64_C(0x6c44198c4a475817)
};

#define A64_LOAD_W(x)							\
	W[x] = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(&blocks[(x) * 16])))

/*
 * The schedule array has 4 vectors:
 *  ab = S[( 8 - i) % 4]
 *  cd = S[( 9 - i) % 4]
 *  ef = S[(10 - i) % 4]
 *  gh = S[(11 - i) % 4]
 *
 * The following macro:
 *  - Loads the round constants
 *  - Adds them to schedule words
 *  - Rotates the total to switch the order of the two halves
 *    so they are in the correct order for gh
 *  - Fixes the alignment
 *    - Extracts fg from ef and gh
 *    - Extracts de from cd and ef
 *  - Passes these into the first part of the sha512 calculation
 *    to calculate the Sigma 1 and Ch steps
 *  - Calculates the Sigma 0 and Maj steps and stores to gh
 *  - Adds the first part to the cd vector
 */
#define A64_RNDr(S, W, i, ii) do {					\
	K_tmp = vld1q_u64(Krnd + ((i) * 2) + (ii));			\
	K_tmp = vaddq_u64((W)[i], K_tmp);				\
	K_tmp = vextq_u64(K_tmp, K_tmp, 1);				\
	K_tmp = vaddq_u64(K_tmp, (S)[(11 - (i)) % 4]);			\
	S_tmp = vsha512hq_u64(K_tmp,					\
	    vextq_u64((S)[(10 - (i)) % 4], (S)[(11 - (i)) % 4], 1),	\
	    vextq_u64((S)[(9 - (i)) % 4], (S)[(10 - (i)) % 4], 1));	\
	(S)[(11 - (i)) % 4] = vsha512h2q_u64(S_tmp,			\
	    (S)[(9 - (i)) % 4], (S)[(8 - (i)) % 4]);			\
	(S)[(9 - (i)) % 4] = vaddq_u64((S)[(9 - (i)) % 4], S_tmp);	\
} while (0)

/*
 * Perform the Message schedule computation:
 *  - vsha512su0q_u64 performs the sigma 0 half and adds it to
 *    the old value
 *  - vextq_u64 fixes the alignment of the vectors
 *  - vsha512su1q_u64 performs the sigma 1 half and adds it
 *    and both the above all together
 */
#define A64_MSCH(x)							\
	W[x] = vsha512su1q_u64(						\
	    vsha512su0q_u64(W[x], W[((x) + 1) % 8]),			\
	    W[((x) + 7) % 8],						\
	    vextq_u64(W[((x) + 4) % 8], W[((x) + 5) % 8], 1))

/**
 * SHA512_Transform_arm(state, blocks, num_blocks):
 * Compute the SHA512 block compression function, transforming ${state} using
 * ${num_blocks} 128-byte blocks starting at ${blocks}.  This implementation
 * uses ARMv8.2 SHA512 instructions.
 */
void
SHA512_Transform_arm(uint64_t state[PHP_STATIC_RESTRICT 8],
    const uint8_t *blocks, size_t num_blocks)
{
	uint64x2_t W[8];
	uint64x2_t S[4];
	uint64x2_t S_start[4];
	uint64x2_t K_tmp, S_tmp;
	int i;

	/* Load state. */
	S_start[0] = vld1q_u64(&state[0]);
	S_start[1] = vld1q_u64(&state[2]);
	S_start[2] = vld1q_u64(&state[4]);
	S_start[3] = vld1q_u64(&state[6]);

	while (num_blocks--) {
		/* 1. Prepare the first part of the message schedule W. */
		A64_LOAD_W(0);
		A64_LOAD_W(1);
		A64_LOAD_W(2);
		A64_LOAD_W(3);
		A64_LOAD_W(4);
		A64_LOAD_W(5);
		A64_LOAD_W(6);
		A64_LOAD_W(7);

		/* 2. Initialize working variables. */
		S[0] = S_start[0];
		S[1] = S_start[1];
		S[2] = S_start[2];
		S[3] = S_start[3];

		/* 3. Mix. */
		for (i = 0; i < 80; i += 16) {
			A64_RNDr(S, W, 0, i);
			A64_RNDr(S, W, 1, i);
			A64_RNDr(S, W, 2, i);
			A64_RNDr(S, W, 3, i);
			A64_RNDr(S, W, 4, i);
			A64_RNDr(S, W, 5, i);
			A64_RNDr(S, W, 6, i);
			A64_RNDr(S, W, 7, i);

			if (i == 64)
				break;

			A64_MSCH(0);
			A64_MSCH(1);
			A64_MSCH(2);
			A64_MSCH(3);
			A64_MSCH(4);
			A64_MSCH(5);
			A64_MSCH(6);
			A64_MSCH(7);
		}

		/* 4. Mix local working variables into global state. */
		S_start[0] = vaddq_u64(S[0], S_start[0]);
		S_start[1] = vaddq_u64(S[1], S_start[1]);
		S_start[2] = vaddq_u64(S[2], S_start[2]);
		S_start[3] = vaddq_u64(S[3], S_start[3]);

		blocks += 128;
	}

	/* Store updated state. */
	vst1q_u64(&state[0], S_start[0]);
	vst1q_u64(&state[2], S_start[1]);
	vst1q_u64(&state[4], S_start[2]);
	vst1q_u64(&state[6], S_start[3]);
}

#endif
