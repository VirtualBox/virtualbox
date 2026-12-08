/* $Id: tstRTZlib.cpp 115397 2026-12-08 13:10:00Z aleksey.ilyushin@oracle.com $ */
/** @file
 * IPRT Testcase - Compare embedded packed and unpacked zlib data.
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
#include <iprt/errcore.h>
#include <iprt/mem.h>
#include <iprt/string.h>
#include <iprt/test.h>
#include <iprt/zip.h>

#include <zlib.h>


/** @page pg_tstRTZlib    tstRTZlib - zlib block comparison
 *
 * Usage: tstRTZlib
 *
 * Decompresses an embedded zlib block and compares it with the expected text,
 * then compresses the text using zlib's default compression and compares it
 * with the embedded block.  Exact compressed equality requires matching zlib
 * versions and compression settings; otherwise equivalent streams may differ.
 * Also decompresses the recompressed block and checks the text again.
 */


/** Decompresses a complete zlib stream and checks its contents. */
static void tstRTZlibDecompress(const void *pvPacked, size_t cbPacked, const void *pvUnpacked,
                                size_t cbUnpacked, void *pvDst, size_t cbDst)
{
    size_t cbSrcActual = 0;
    size_t cbDstActual = 0;
    int rc = RTZipBlockDecompress(RTZIPTYPE_ZLIB, 0, pvPacked, cbPacked, &cbSrcActual,
                                 pvDst, cbDst, &cbDstActual);
    RTTESTI_CHECK_RC_OK_RETV(rc);
    RTTESTI_CHECK(cbSrcActual == cbPacked);
    RTTESTI_CHECK(cbDstActual == cbUnpacked);
    if (cbDstActual == cbUnpacked && cbUnpacked != 0)
        RTTESTI_CHECK(memcmp(pvDst, pvUnpacked, cbUnpacked) == 0);
}


/** Checks both directions, with all temporary allocations owned here. */
static void tstRTZlibCompare(const void *pvPacked, size_t cbPacked, const void *pvUnpacked, size_t cbUnpacked)
{
    /* The block decompressor uses uInt lengths.  Reserve an extra output byte
       to detect a stream that expands beyond the expected text. */
    if (cbPacked > UINT32_MAX || cbUnpacked >= UINT32_MAX)
    {
        RTTestIFailed("Blocks are too large for the zlib block interface");
        return;
    }
    size_t const cbDst = cbUnpacked + 1;
    void *pvDst = RTMemAlloc(cbDst);
    if (!pvDst)
    {
        RTTestIFailed("Cannot allocate %zu bytes for decompression", cbDst);
        return;
    }

    RTTestISub("Packed to unpacked");
    tstRTZlibDecompress(pvPacked, cbPacked, pvUnpacked, cbUnpacked, pvDst, cbDst);

    RTTestISub("Unpacked to packed");
    /* RTZipBlockCompress does not implement RTZIPTYPE_ZLIB. */
    uLongf cbCompressed = compressBound((uLong)cbUnpacked);
    if (cbCompressed < cbUnpacked || cbCompressed > UINT32_MAX)
        RTTestIFailed("Compressed buffer size exceeds the zlib block interface limit");
    else
    {
        void *pvCompressed = RTMemAlloc((size_t)cbCompressed);
        if (!pvCompressed)
            RTTestIFailed("Cannot allocate %zu bytes for compression", (size_t)cbCompressed);
        else
        {
            int rcZlib = compress2((Bytef *)pvCompressed, &cbCompressed, (const Bytef *)pvUnpacked,
                                   (uLong)cbUnpacked, Z_DEFAULT_COMPRESSION);
            RTTESTI_CHECK_MSG(rcZlib == Z_OK, ("compress2 returned %d", rcZlib));
            if (rcZlib == Z_OK)
            {
                RTTESTI_CHECK_MSG(cbCompressed == cbPacked,
                                 ("Compressed size %zu, expected %zu; compression settings or zlib versions may differ",
                                  (size_t)cbCompressed, cbPacked));
                if (cbCompressed == cbPacked)
                    RTTESTI_CHECK_MSG(memcmp(pvCompressed, pvPacked, cbPacked) == 0,
                                     ("Compressed bytes differ; compression settings or zlib versions may differ"));

                RTTestISub("Recompressed round trip");
                tstRTZlibDecompress(pvCompressed, (size_t)cbCompressed, pvUnpacked, cbUnpacked, pvDst, cbDst);
            }
            RTMemFree(pvCompressed);
        }
    }
    RTMemFree(pvDst);
}


int main()
{
    RTTEST hTest;
    int rc = RTTestInitAndCreate("tstRTZlib", &hTest);
    if (rc)
        return rc;
    RTTestBanner(hTest);
    RTTestIPrintf(RTTESTLVL_ALWAYS, "zlib version: %s\n", zlibVersion());

    static const char s_szUnpacked[] =
        "0123456789\n"
        "0123456789\n"
        "0123456789\n"
        "0123456789\n";
    /* Generated with Python and zlib 1.3:
       zlib.compress(b'0123456789\n' * 4) */
    static const uint8_t s_abPacked[] =
    {
        0x78, 0x9c, 0x33, 0x30, 0x34, 0x32, 0x36, 0x31, 0x35, 0x33, 0xb7, 0xb0,
        0xe4, 0x32, 0x20, 0xc4, 0x04, 0x00, 0xbe, 0x4a, 0x08, 0x5d,
    };

    tstRTZlibCompare(s_abPacked, sizeof(s_abPacked), s_szUnpacked, sizeof(s_szUnpacked) - 1);
    return RTTestSummaryAndDestroy(hTest);
}
