/* $Id: tstRTCrCipher.cpp 115403 2026-12-10 14:40:54Z aleksey.ilyushin@oracle.com $ */
/** @file
 * IPRT testcase - AES ciphers and PBKDF2.
 */

/*
 * Copyright (C) 2026 Oracle and/or its affiliates.
 *
 * This file is part of VirtualBox base platform packages, as
 * available from https://www.virtualbox.org.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation, in version 3 of the
 * License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <https://www.gnu.org/licenses>.
 *
 * The contents of this file may alternatively be used under the terms
 * of the Common Development and Distribution License Version 1.0
 * (CDDL), a copy of it is provided in the "COPYING.CDDL" file included
 * in the VirtualBox distribution, in which case the provisions of the
 * CDDL are applicable instead of those of the GPL.
 *
 * You may elect to license modified versions of this file under the
 * terms and conditions of either the GPL or the CDDL or both.
 *
 * SPDX-License-Identifier: GPL-3.0-only OR CDDL-1.0
 */


/*********************************************************************************************************************************
*   Header Files                                                                                                                 *
*********************************************************************************************************************************/
#include <iprt/crypto/cipher.h>
#include <iprt/crypto/misc.h>
#include <iprt/errcore.h>
#include <iprt/string.h>
#include <iprt/test.h>

#include "../include/internal/openssl-pre.h"
#include <openssl/crypto.h>
#include "../include/internal/openssl-post.h"


static void testAesXts(void)
{
    /* IEEE Std 1619-2007 AES-XTS vector, also in OpenSSL's evpciph_aes_common.txt. */
    static const uint8_t s_abKey[] =
    {
        0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
        0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22
    };
    static const uint8_t s_abIv[] =
    {
        0x33, 0x33, 0x33, 0x33, 0x33, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    static const uint8_t s_abPlaintext[] =
    {
        0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44,
        0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44
    };
    static const uint8_t s_abCiphertext[] =
    {
        0xc4, 0x54, 0x18, 0x5e, 0x6a, 0x16, 0x93, 0x6e, 0x39, 0x33, 0x40, 0x38, 0xac, 0xef, 0x83, 0x8b,
        0xfb, 0x18, 0x6f, 0xff, 0x74, 0x80, 0xad, 0xc4, 0x28, 0x93, 0x82, 0xec, 0xd6, 0xd3, 0x94, 0xf0
    };

    RTTestISub("AES-128-XTS");
    RTCRCIPHER hCipher;
    RTTESTI_CHECK_RC_RETV(RTCrCipherOpenByType(&hCipher, RTCRCIPHERTYPE_XTS_AES_128, 0), VINF_SUCCESS);

    uint8_t abEncrypted[sizeof(s_abCiphertext)];
    size_t cbEncrypted = 0;
    int rc = RTCrCipherEncrypt(hCipher, s_abKey, sizeof(s_abKey), s_abIv, sizeof(s_abIv),
                              s_abPlaintext, sizeof(s_abPlaintext), abEncrypted, sizeof(abEncrypted), &cbEncrypted);
    RTTESTI_CHECK_RC(rc, VINF_SUCCESS);
    if (RT_SUCCESS(rc))
        RTTESTI_CHECK(cbEncrypted == sizeof(s_abCiphertext) && memcmp(abEncrypted, s_abCiphertext, cbEncrypted) == 0);

    uint8_t abDecrypted[sizeof(s_abPlaintext)];
    size_t cbDecrypted = 0;
    rc = RTCrCipherDecrypt(hCipher, s_abKey, sizeof(s_abKey), s_abIv, sizeof(s_abIv),
                          s_abCiphertext, sizeof(s_abCiphertext), abDecrypted, sizeof(abDecrypted), &cbDecrypted);
    RTTESTI_CHECK_RC(rc, VINF_SUCCESS);
    if (RT_SUCCESS(rc))
        RTTESTI_CHECK(cbDecrypted == sizeof(s_abPlaintext) && memcmp(abDecrypted, s_abPlaintext, cbDecrypted) == 0);

    RTCrCipherRelease(hCipher);
}


static void testAesGcm(void)
{
    /* NIST AES-GCM vector with associated data, also in OpenSSL's evpciph_aes_common.txt. */
    static const uint8_t s_abKey[] =
    {
        0xfe, 0xff, 0xe9, 0x92, 0x86, 0x65, 0x73, 0x1c, 0x6d, 0x6a, 0x8f, 0x94, 0x67, 0x30, 0x83, 0x08,
        0xfe, 0xff, 0xe9, 0x92, 0x86, 0x65, 0x73, 0x1c, 0x6d, 0x6a, 0x8f, 0x94, 0x67, 0x30, 0x83, 0x08
    };
    static const uint8_t s_abIv[] =
    {
        0xca, 0xfe, 0xba, 0xbe, 0xfa, 0xce, 0xdb, 0xad, 0xde, 0xca, 0xf8, 0x88
    };
    static const uint8_t s_abPlaintext[] =
    {
        0xd9, 0x31, 0x32, 0x25, 0xf8, 0x84, 0x06, 0xe5, 0xa5, 0x59, 0x09, 0xc5, 0xaf, 0xf5, 0x26, 0x9a,
        0x86, 0xa7, 0xa9, 0x53, 0x15, 0x34, 0xf7, 0xda, 0x2e, 0x4c, 0x30, 0x3d, 0x8a, 0x31, 0x8a, 0x72,
        0x1c, 0x3c, 0x0c, 0x95, 0x95, 0x68, 0x09, 0x53, 0x2f, 0xcf, 0x0e, 0x24, 0x49, 0xa6, 0xb5, 0x25,
        0xb1, 0x6a, 0xed, 0xf5, 0xaa, 0x0d, 0xe6, 0x57, 0xba, 0x63, 0x7b, 0x39
    };
    static const uint8_t s_abCiphertext[] =
    {
        0x52, 0x2d, 0xc1, 0xf0, 0x99, 0x56, 0x7d, 0x07, 0xf4, 0x7f, 0x37, 0xa3, 0x2a, 0x84, 0x42, 0x7d,
        0x64, 0x3a, 0x8c, 0xdc, 0xbf, 0xe5, 0xc0, 0xc9, 0x75, 0x98, 0xa2, 0xbd, 0x25, 0x55, 0xd1, 0xaa,
        0x8c, 0xb0, 0x8e, 0x48, 0x59, 0x0d, 0xbb, 0x3d, 0xa7, 0xb0, 0x8b, 0x10, 0x56, 0x82, 0x88, 0x38,
        0xc5, 0xf6, 0x1e, 0x63, 0x93, 0xba, 0x7a, 0x0a, 0xbc, 0xc9, 0xf6, 0x62
    };
    static const uint8_t s_abAuthData[] =
    {
        0xfe, 0xed, 0xfa, 0xce, 0xde, 0xad, 0xbe, 0xef, 0xfe, 0xed, 0xfa, 0xce, 0xde, 0xad, 0xbe, 0xef,
        0xab, 0xad, 0xda, 0xd2
    };
    static const uint8_t s_abTag[] =
    {
        0x76, 0xfc, 0x6e, 0xce, 0x0f, 0x4e, 0x17, 0x68, 0xcd, 0xdf, 0x88, 0x53, 0xbb, 0x2d, 0x55, 0x1b
    };

    RTTestISub("AES-256-GCM");
    RTCRCIPHER hCipher;
    RTTESTI_CHECK_RC_RETV(RTCrCipherOpenByType(&hCipher, RTCRCIPHERTYPE_GCM_AES_256, 0), VINF_SUCCESS);

    uint8_t abEncrypted[sizeof(s_abCiphertext)];
    uint8_t abTag[sizeof(s_abTag)];
    size_t cbEncrypted = 0;
    size_t cbTag = 0;
    int rc = RTCrCipherEncryptEx(hCipher, s_abKey, sizeof(s_abKey), s_abIv, sizeof(s_abIv), s_abAuthData, sizeof(s_abAuthData),
                                s_abPlaintext, sizeof(s_abPlaintext), abEncrypted, sizeof(abEncrypted), &cbEncrypted,
                                abTag, sizeof(abTag), &cbTag);
    RTTESTI_CHECK_RC(rc, VINF_SUCCESS);
    if (RT_SUCCESS(rc))
    {
        RTTESTI_CHECK(cbEncrypted == sizeof(s_abCiphertext) && memcmp(abEncrypted, s_abCiphertext, cbEncrypted) == 0);
        RTTESTI_CHECK(cbTag == sizeof(s_abTag) && memcmp(abTag, s_abTag, cbTag) == 0);
    }

    uint8_t abDecrypted[sizeof(s_abPlaintext)];
    size_t cbDecrypted = 0;
    memcpy(abTag, s_abTag, sizeof(abTag));
    rc = RTCrCipherDecryptEx(hCipher, s_abKey, sizeof(s_abKey), s_abIv, sizeof(s_abIv), s_abAuthData, sizeof(s_abAuthData),
                            abTag, sizeof(abTag), s_abCiphertext, sizeof(s_abCiphertext),
                            abDecrypted, sizeof(abDecrypted), &cbDecrypted);
    RTTESTI_CHECK_RC(rc, VINF_SUCCESS);
    if (RT_SUCCESS(rc))
        RTTESTI_CHECK(cbDecrypted == sizeof(s_abPlaintext) && memcmp(abDecrypted, s_abPlaintext, cbDecrypted) == 0);

    abTag[0] ^= 1;
    rc = RTCrCipherDecryptEx(hCipher, s_abKey, sizeof(s_abKey), s_abIv, sizeof(s_abIv), s_abAuthData, sizeof(s_abAuthData),
                            abTag, sizeof(abTag), s_abCiphertext, sizeof(s_abCiphertext),
                            abDecrypted, sizeof(abDecrypted), &cbDecrypted);
    RTTESTI_CHECK_MSG(RT_FAILURE(rc), ("Tampered authentication tag returned %Rrc\n", rc));

    RTCrCipherRelease(hCipher);
}


static void testPbkdf2(void)
{
    /* PBKDF2-HMAC-SHA256 vector from OpenSSL's evpkdf_pbkdf2.txt. */
    static const char s_szPassword[] = "passwordPASSWORDpassword";
    static const char s_szSalt[] = "saltSALTsaltSALTsaltSALTsaltSALTsalt";
    static const uint8_t s_abExpected[] =
    {
        0x34, 0x8c, 0x89, 0xdb, 0xcb, 0xd3, 0x2b, 0x2f, 0x32, 0xd8, 0x14, 0xb8, 0x11, 0x6e, 0x84, 0xcf,
        0x2b, 0x17, 0x34, 0x7e, 0xbc, 0x18, 0x00, 0x18, 0x1c, 0x4e, 0x2a, 0x1f, 0xb8, 0xdd, 0x53, 0xe1,
        0xc6, 0x35, 0x51, 0x8c, 0x7d, 0xac, 0x47, 0xe9
    };

    RTTestISub("PBKDF2-HMAC-SHA256");
    uint8_t abDerived[sizeof(s_abExpected)];
    RTTESTI_CHECK_RC_RETV(RTCrPkcs5Pbkdf2Hmac(RT_STR_TUPLE(s_szPassword), RT_STR_TUPLE(s_szSalt), 4096,
                                            RTDIGESTTYPE_SHA256, sizeof(abDerived), abDerived), VINF_SUCCESS);
    RTTESTI_CHECK(memcmp(abDerived, s_abExpected, sizeof(abDerived)) == 0);
}


int main()
{
    RTTEST hTest;
    RTEXITCODE rcExit = RTTestInitAndCreate("tstRTCrCipher", &hTest);
    if (rcExit != RTEXITCODE_SUCCESS)
        return rcExit;
    RTTestBanner(hTest);
    RTTestIPrintf(RTTESTLVL_ALWAYS, "Using %s\n", OpenSSL_version(OPENSSL_VERSION));

    testAesXts();
    testAesGcm();
    testPbkdf2();

    return RTTestSummaryAndDestroy(hTest);
}
