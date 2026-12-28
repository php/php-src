/*
 * Copyright (C) 2015-2019 NGINX, Inc.
 * Copyright (C) 2019-2025 F5, Inc.
 * Copyright (C) 2015-2021 Igor Sysoev
 * Copyright (C) 2017-2025 Dmitry Volyntsev
 * Copyright (C) 2019-2022 Alexander Borisov
 * Copyright (C) 2022-2025 Vadim Zhestikov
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

/*
 * Copyright (C) Alexander Borisov
 */

#ifndef LEXBOR_STRTOD_H
#define LEXBOR_STRTOD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lexbor/core/base.h"


/*
 * The significant digits lexbor_strtod_internal() keeps; of the others it
 * only matters whether one of them is not zero.  A caller may keep this
 * many after the leading zeros and, if a digit after them is not zero,
 * one digit "1" more, and get the same double.
 */
#define LEXBOR_STRTOD_SIGNIFICANT_MAX 800


/*
 * The double nearest to the digits times 10^exp, half way to the even one
 * (correctly rounded): infinity above the doubles and 0 below them, for any
 * exp and length.
 *
 * @param[in] Decimal digits, ASCII "0" to "9" only.
 * @param[in] Number of the digits.
 * @param[in] Decimal exponent.
 *
 * @return the double.
 */
LXB_API double
lexbor_strtod_internal(const lxb_char_t *start, size_t length, int exp);


#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LEXBOR_STRTOD_H */
