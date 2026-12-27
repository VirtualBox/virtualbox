/* $Id: tstNATLibslirpVBox.cpp 114884 2026-08-07 07:22:52Z andreas.loeffler@oracle.com $ */
/** @file
 * NAT libslirp VBox testcase.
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
 * SPDX-License-Identifier: GPL-3.0-only
 */


/*********************************************************************************************************************************
*   Header Files                                                                                                                 *
*********************************************************************************************************************************/
#ifdef RT_OS_WINDOWS
# include <iprt/win/winsock2.h>
# include <iprt/win/ws2tcpip.h>
# include <iprt/win/windows.h>
#endif

#include <slirp/libslirp.h>
#ifndef RT_OS_WINDOWS
# include <sys/socket.h>
# include <netinet/in.h>
# include <poll.h>
# include <unistd.h>
#endif

#include <iprt/asm.h>
#include <iprt/cdefs.h>
#include <iprt/errcore.h>
#include <iprt/mem.h>
#include <iprt/net.h>
#include <iprt/string.h>
#include <iprt/test.h>

#include <string.h>


/** Captured frame emitted by libslirp toward the guest. */
typedef struct TSTNATOUTPUT
{
    uint8_t  abFrame[2048];
    size_t   cbFrame;
    uint32_t cFrames;
} TSTNATOUTPUT;
/** Pointer to a captured libslirp output frame. */
typedef TSTNATOUTPUT *PTSTNATOUTPUT;

/** Descriptors libslirp asks the testcase to poll. */
typedef struct TSTNATPOLLSET
{
    struct pollfd aFds[32];
    uint32_t      cFds;
} TSTNATPOLLSET;
/** Pointer to a poll descriptor set. */
typedef TSTNATPOLLSET *PTSTNATPOLLSET;

#ifdef RT_OS_WINDOWS
# define TST_IS_VALID_SOCKET(a_hSocket) ((a_hSocket) != INVALID_SOCKET)
# define TST_CLOSE_SOCKET(a_hSocket)    closesocket(a_hSocket)
#else
# define TST_IS_VALID_SOCKET(a_hSocket) ((a_hSocket) >= 0)
# define TST_CLOSE_SOCKET(a_hSocket)    close(a_hSocket)
#endif




static DECLCALLBACK(slirp_ssize_t) tstSendPacket(const void *pvBuf, ssize_t cbBuf, void *pvOpaque)
{
    PTSTNATOUTPUT pOutput = (PTSTNATOUTPUT)pvOpaque;
    if (pOutput != NULL && cbBuf > 0)
    {
        pOutput->cbFrame = RT_MIN((size_t)cbBuf, sizeof(pOutput->abFrame));
        memcpy(pOutput->abFrame, pvBuf, pOutput->cbFrame);
        pOutput->cFrames++;
    }
    return cbBuf;
}


static DECLCALLBACK(void) tstGuestError(const char *pszMsg, void *pvOpaque)
{
    RT_NOREF(pszMsg, pvOpaque);
}


static DECLCALLBACK(int64_t) tstClockGetNs(void *pvOpaque)
{
    RT_NOREF(pvOpaque);
    return 0;
}


static DECLCALLBACK(void *) tstTimerNew(SlirpTimerCb pfnTimer, void *pvTimerOpaque, void *pvOpaque)
{
    RT_NOREF(pfnTimer, pvTimerOpaque, pvOpaque);
    return (void *)(uintptr_t)1;
}


static DECLCALLBACK(void) tstTimerFree(void *pvTimer, void *pvOpaque)
{
    RT_NOREF(pvTimer, pvOpaque);
}


static DECLCALLBACK(void) tstTimerMod(void *pvTimer, int64_t nsExpire, void *pvOpaque)
{
    RT_NOREF(pvTimer, nsExpire, pvOpaque);
}


static struct in_addr tstParseIPv4(const char *pszAddr)
{
    RTNETADDRIPV4 ParsedAddr;
    int rc = RTNetStrToIPv4Addr(pszAddr, &ParsedAddr);
    if (RT_FAILURE(rc))
        RTTestIFailed("RTNetStrToIPv4Addr failed for '%s': %Rrc", pszAddr, rc);

    struct in_addr Addr;
    RT_ZERO(Addr);
    Addr.s_addr = RT_SUCCESS(rc) ? ParsedAddr.u : 0;
    return Addr;
}


static struct in6_addr tstParseIPv6(const char *pszAddr)
{
    RTNETADDRIPV6 ParsedAddr;
    char *pszZone = NULL;
    int rc = RTNetStrToIPv6Addr(pszAddr, &ParsedAddr, &pszZone);
    if (RT_FAILURE(rc))
        RTTestIFailed("RTNetStrToIPv6Addr failed for '%s': %Rrc", pszAddr, rc);

    struct in6_addr Addr;
    RT_ZERO(Addr);
    if (RT_SUCCESS(rc))
        memcpy(&Addr, &ParsedAddr, sizeof(Addr));
    return Addr;
}


static struct in_addr *tstDupInAddr(const char *pszAddr)
{
    struct in_addr Addr = tstParseIPv4(pszAddr);
    return (struct in_addr *)RTMemDup(&Addr, sizeof(Addr));
}


static struct in6_addr *tstDupIn6Addr(const char *pszAddr)
{
    struct in6_addr Addr = tstParseIPv6(pszAddr);
    return (struct in6_addr *)RTMemDup(&Addr, sizeof(Addr));
}


/** Socket registration is not needed, slirp_pollfds_fill_socket hands out the sockets to poll. */
static DECLCALLBACK(void) tstRegisterPollSocket(slirp_os_socket hSocket, void *pvOpaque)
{
    RT_NOREF(hSocket, pvOpaque);
}


/** Socket unregistration is not needed either. */
static DECLCALLBACK(void) tstUnregisterPollSocket(slirp_os_socket hSocket, void *pvOpaque)
{
    RT_NOREF(hSocket, pvOpaque);
}


/** Adds a descriptor requested by slirp_pollfds_fill_socket. */
static DECLCALLBACK(int) tstAddPollSocket(slirp_os_socket hSocket, int fEvents, void *pvOpaque)
{
    PTSTNATPOLLSET pSet = (PTSTNATPOLLSET)pvOpaque;
    if (pSet->cFds >= RT_ELEMENTS(pSet->aFds))
        return -1;

    struct pollfd *pFd = &pSet->aFds[pSet->cFds];
    pFd->fd      = hSocket;
    pFd->events  = 0;
    pFd->revents = 0;
#ifndef RT_OS_WINDOWS
    if (fEvents & SLIRP_POLL_IN)
        pFd->events |= POLLIN;
    if (fEvents & SLIRP_POLL_OUT)
        pFd->events |= POLLOUT;
    if (fEvents & SLIRP_POLL_PRI)
        pFd->events |= POLLPRI;
#else
    if (fEvents & SLIRP_POLL_IN)
        pFd->events |= POLLRDNORM | POLLRDBAND;
    if (fEvents & SLIRP_POLL_OUT)
        pFd->events |= POLLWRNORM;
    if (fEvents & SLIRP_POLL_PRI)
        pFd->events |= POLLIN;
#endif
    return (int)pSet->cFds++;
}


/** Returns the events polled for a descriptor added by tstAddPollSocket. */
static DECLCALLBACK(int) tstGetREvents(int idx, void *pvOpaque)
{
    PTSTNATPOLLSET pSet = (PTSTNATPOLLSET)pvOpaque;
    if (idx < 0 || (uint32_t)idx >= pSet->cFds)
        return 0;

    short const fREvents = pSet->aFds[idx].revents;
    int         fEvents  = 0;
#ifndef RT_OS_WINDOWS
    if (fREvents & POLLIN)
        fEvents |= SLIRP_POLL_IN;
    if (fREvents & POLLOUT)
        fEvents |= SLIRP_POLL_OUT;
    if (fREvents & POLLPRI)
        fEvents |= SLIRP_POLL_PRI;
#else
    if (fREvents & (POLLRDNORM | POLLRDBAND))
        fEvents |= SLIRP_POLL_IN;
    if (fREvents & POLLWRNORM)
        fEvents |= SLIRP_POLL_OUT;
#endif
    if (fREvents & POLLERR)
        fEvents |= SLIRP_POLL_ERR;
    if (fREvents & POLLHUP)
        fEvents |= SLIRP_POLL_HUP;
    return fEvents;
}


/**
 * Checks whether the captured frame is a TCP SYN over IPv4 and returns the
 * value of its MSS option.
 *
 * @returns true if it is a TCP SYN over IPv4, false if not.
 * @param   pOutput     The captured frame.
 * @param   puMss       Where to return the MSS option, 0 if there is none.
 */
static bool tstIsIPv4TcpSyn(PTSTNATOUTPUT pOutput, uint16_t *puMss)
{
    *puMss = 0;
    if (pOutput->cbFrame < sizeof(RTNETETHERHDR) + RTNETIPV4_MIN_LEN + RTNETTCP_MIN_LEN)
        return false;
    PCRTNETETHERHDR pEth = (PCRTNETETHERHDR)&pOutput->abFrame[0];
    if (RT_N2H_U16(pEth->EtherType) != RTNET_ETHERTYPE_IPV4)
        return false;

    PCRTNETIPV4  pIp     = (PCRTNETIPV4)(pEth + 1);
    size_t const cbIpHdr = (size_t)pIp->ip_hl * 4;
    if (   pIp->ip_p != RTNETIPV4_PROT_TCP
        || cbIpHdr < RTNETIPV4_MIN_LEN
        || sizeof(*pEth) + cbIpHdr + RTNETTCP_MIN_LEN > pOutput->cbFrame)
        return false;

    PCRTNETTCP   pTcp     = (PCRTNETTCP)((uint8_t const *)pIp + cbIpHdr);
    size_t const cbTcpHdr = (size_t)pTcp->th_off * 4;
    if (   !(pTcp->th_flags & RTNETTCP_F_SYN)
        || cbTcpHdr < RTNETTCP_MIN_LEN
        || sizeof(*pEth) + cbIpHdr + cbTcpHdr > pOutput->cbFrame)
        return false;

    /* Look for the MSS option (kind 2, length 4). */
    uint8_t const *pbOpt = (uint8_t const *)pTcp + RTNETTCP_MIN_LEN;
    size_t         cbOpt = cbTcpHdr - RTNETTCP_MIN_LEN;
    while (cbOpt > 0 && pbOpt[0] != 0 /* end of option list */)
    {
        if (pbOpt[0] == 1 /* no-operation */)
        {
            pbOpt++;
            cbOpt--;
            continue;
        }
        if (cbOpt < 2 || pbOpt[1] < 2 || pbOpt[1] > cbOpt)
            break;
        if (pbOpt[0] == 2 && pbOpt[1] == 4)
        {
            *puMss = RT_MAKE_U16(pbOpt[3], pbOpt[2]);
            break;
        }
        cbOpt -= pbOpt[1];
        pbOpt += pbOpt[1];
    }
    return true;
}


/**
 * The MSS of TCP connections over IPv4 must follow the IPv4 MTU and MRU
 * (SlirpMTU), not the IPv6 ones, which DrvNAT and VBoxNetNAT leave at their
 * default.
 */
static void tstTcpMssIPv4(void)
{
    RTTestISub("Data path: TCP MSS over IPv4");

    uint32_t const cbMtu = 1400;

    SlirpConfig Cfg;
    RT_ZERO(Cfg);
    Cfg.version        = SLIRP_CONFIG_VERSION_MAX;
    Cfg.in_enabled     = true;
    Cfg.vnetwork       = tstParseIPv4("10.0.2.0");
    Cfg.vnetmask       = tstParseIPv4("255.255.255.0");
    Cfg.vhost          = tstParseIPv4("10.0.2.2");
    Cfg.vdhcp_start    = tstParseIPv4("10.0.2.15");
    Cfg.vnameserver    = tstParseIPv4("10.0.2.3");
    Cfg.if_mtu         = cbMtu;
    Cfg.if_mru         = cbMtu;
    Cfg.fDisableIPv6RA = true;

    SlirpCb Cb;
    RT_ZERO(Cb);
    Cb.send_packet            = tstSendPacket;
    Cb.guest_error            = tstGuestError;
    Cb.clock_get_ns           = tstClockGetNs;
    Cb.timer_new              = tstTimerNew;
    Cb.timer_free             = tstTimerFree;
    Cb.timer_mod              = tstTimerMod;
    Cb.register_poll_socket   = tstRegisterPollSocket;
    Cb.unregister_poll_socket = tstUnregisterPollSocket;

    TSTNATOUTPUT Output;
    RT_ZERO(Output);
    Slirp *pSlirp = slirp_new(&Cfg, &Cb, &Output);
    RTTESTI_CHECK_RETV(pSlirp != NULL);

    /*
     * An ARP request from the guest, so that libslirp knows the guest's MAC
     * address when it opens the connection to it.
     */
    uint8_t abArp[sizeof(RTNETETHERHDR) + sizeof(RTNETARPIPV4)];
    RT_ZERO(abArp);
    PRTNETETHERHDR pEth = (PRTNETETHERHDR)&abArp[0];
    memset(&pEth->DstMac, 0xff, sizeof(pEth->DstMac));
    pEth->SrcMac.au8[0] = 0x08;
    pEth->SrcMac.au8[1] = 0x00;
    pEth->SrcMac.au8[2] = 0x27;
    pEth->SrcMac.au8[3] = 0x12;
    pEth->SrcMac.au8[4] = 0x34;
    pEth->SrcMac.au8[5] = 0x56;
    pEth->EtherType = RT_H2N_U16(RTNET_ETHERTYPE_ARP);
    PRTNETARPIPV4 pArp = (PRTNETARPIPV4)(pEth + 1);
    pArp->Hdr.ar_htype = RT_H2N_U16(RTNET_ARP_ETHER);
    pArp->Hdr.ar_ptype = RT_H2N_U16(RTNET_ETHERTYPE_IPV4);
    pArp->Hdr.ar_hlen  = sizeof(RTMAC);
    pArp->Hdr.ar_plen  = sizeof(RTNETADDRIPV4);
    pArp->Hdr.ar_oper  = RT_H2N_U16(RTNET_ARPOP_REQUEST);
    pArp->ar_sha       = pEth->SrcMac;
    pArp->ar_spa.u     = Cfg.vdhcp_start.s_addr;
    pArp->ar_tpa.u     = Cfg.vhost.s_addr;
    slirp_input(pSlirp, abArp, sizeof(abArp));

    /*
     * Forward a free port on the host's loopback interface to the guest and
     * connect to it.  libslirp accepts the connection and sends a SYN to the
     * guest, with the MSS option.
     */
    struct sockaddr_in HostAddr;
    RT_ZERO(HostAddr);
    HostAddr.sin_family = AF_INET;
    HostAddr.sin_addr   = tstParseIPv4("127.0.0.1");
    socklen_t cbHostAddr = sizeof(HostAddr);
    slirp_os_socket hSocket = socket(AF_INET, SOCK_STREAM, 0);
    RTTESTI_CHECK(TST_IS_VALID_SOCKET(hSocket));
    if (TST_IS_VALID_SOCKET(hSocket))
    {
        RTTESTI_CHECK(bind(hSocket, (struct sockaddr *)&HostAddr, sizeof(HostAddr)) == 0);
        RTTESTI_CHECK(getsockname(hSocket, (struct sockaddr *)&HostAddr, &cbHostAddr) == 0);
        TST_CLOSE_SOCKET(hSocket);
    }
    RTTESTI_CHECK(slirp_add_hostfwd(pSlirp, 0 /*is_udp*/, HostAddr.sin_addr, RT_N2H_U16(HostAddr.sin_port),
                                    Cfg.vdhcp_start, 22) == 0);

    hSocket = socket(AF_INET, SOCK_STREAM, 0);
    RTTESTI_CHECK(TST_IS_VALID_SOCKET(hSocket));
    if (TST_IS_VALID_SOCKET(hSocket))
    {
        RTTESTI_CHECK(connect(hSocket, (struct sockaddr *)&HostAddr, sizeof(HostAddr)) == 0);

        RT_ZERO(Output);
        uint16_t uMss = 0;
        for (unsigned iPoll = 0; iPoll < 50 && !tstIsIPv4TcpSyn(&Output, &uMss); iPoll++)
        {
            TSTNATPOLLSET PollSet;
            RT_ZERO(PollSet);
            uint32_t cMsTimeout = 100;
            slirp_pollfds_fill_socket(pSlirp, &cMsTimeout, tstAddPollSocket, &PollSet);
#ifdef RT_OS_WINDOWS
            int const cReady = WSAPoll(PollSet.aFds, PollSet.cFds, 100);
#else
            int const cReady = poll(PollSet.aFds, PollSet.cFds, 100);
#endif
            slirp_pollfds_poll(pSlirp, cReady < 0, tstGetREvents, &PollSet);
        }
        RTTESTI_CHECK_MSG(tstIsIPv4TcpSyn(&Output, &uMss), ("No TCP SYN sent to the guest"));
        RTTESTI_CHECK_MSG(uMss == cbMtu - RTNETIPV4_MIN_LEN - RTNETTCP_MIN_LEN,
                          ("MSS=%u, expected %u", uMss, cbMtu - RTNETIPV4_MIN_LEN - RTNETTCP_MIN_LEN));

        TST_CLOSE_SOCKET(hSocket);
    }

    slirp_cleanup(pSlirp);
}


static void tstVBoxAbi(void)
{
    RTTestISub("ABI: VBox-only SlirpConfig fields");

    struct ip4_lomap aLoopbackMap[] =
    {
        { tstParseIPv4("127.0.0.1").s_addr, 42 }
    };
    const struct ip4_lomap_desc LoopbackMapDesc =
    {
        aLoopbackMap, RT_ELEMENTS(aLoopbackMap)
    };

    struct in_addr *paRealNameservers = tstDupInAddr("8.8.4.4");
    struct in6_addr *paIPv6RealNameservers = tstDupIn6Addr("2001:db8::53");
    RTTESTI_CHECK_RETV(paRealNameservers);
    RTTESTI_CHECK_RETV(paIPv6RealNameservers);

    SlirpConfig Cfg;
    RT_ZERO(Cfg);
    Cfg.version             = SLIRP_CONFIG_VERSION_MAX;
    Cfg.in_enabled          = true;
    Cfg.in6_enabled         = false;
    Cfg.vnetwork            = tstParseIPv4("10.0.2.0");
    Cfg.vnetmask            = tstParseIPv4("255.255.255.0");
    Cfg.vhost               = tstParseIPv4("10.0.2.2");
    Cfg.vdhcp_start         = tstParseIPv4("10.0.2.15");
    Cfg.vnameserver         = tstParseIPv4("10.0.2.3");
    Cfg.vprefix_len         = 64;
    Cfg.vhost6              = tstParseIPv6("fec0::2");
    Cfg.vnameserver6        = tstParseIPv6("fec0::3");
    Cfg.if_mtu              = 1500;
    Cfg.if_mru              = 1500;
    Cfg.if_mtu_v6           = 1280;
    Cfg.if_mru_v6           = 1280;
    Cfg.aRealNameservers    = paRealNameservers;
    Cfg.cRealNameservers    = 1;
    Cfg.aIPv6RealNameservers = paIPv6RealNameservers;
    Cfg.cIPv6RealNameservers = 1;
    Cfg.fForwardBroadcast   = true;
    Cfg.iSoMaxConn          = 7;
    Cfg.fDisableIPv6RA      = true;
    Cfg.mLoopbackMap        = &LoopbackMapDesc;

    SlirpCb Cb;
    RT_ZERO(Cb);
    Cb.send_packet  = tstSendPacket;
    Cb.guest_error  = tstGuestError;
    Cb.clock_get_ns = tstClockGetNs;
    Cb.timer_new    = tstTimerNew;
    Cb.timer_free   = tstTimerFree;
    Cb.timer_mod    = tstTimerMod;

    TSTNATOUTPUT Output;
    RT_ZERO(Output);
    Slirp *pSlirp = slirp_new(&Cfg, &Cb, &Output);
    if (!pSlirp)
    {
        RTTestIFailed("slirp_new failed");
        RTMemFree(paRealNameservers);
        RTMemFree(paIPv6RealNameservers);
        return;
    }

    struct in_addr NetworkAddr = slirp_get_vnetwork_addr(pSlirp);
    RTTESTI_CHECK_MSG(NetworkAddr.s_addr == Cfg.vnetwork.s_addr,
                      ("NetworkAddr=%#RX32 expected %#RX32", NetworkAddr.s_addr, Cfg.vnetwork.s_addr));

    char *pszDomain = slirp_set_vdomainname(pSlirp, "vbox.example");
    RTTESTI_CHECK(pszDomain != NULL);
    RTTESTI_CHECK_MSG(strcmp(slirp_get_vdomainname(pSlirp), "vbox.example") == 0,
                      ("vdomainname='%s'", slirp_get_vdomainname(pSlirp)));

    static const char * const s_apszSearchDomains[] = { "vbox.example", "test.invalid", NULL };
    RTTESTI_CHECK(slirp_set_vdnssearch(pSlirp, s_apszSearchDomains) == 0);

    struct in_addr NameServer = tstParseIPv4("1.1.1.1");
    slirp_set_vnameserver(pSlirp, NameServer);

    struct in6_addr NameServer6 = tstParseIPv6("2001:4860:4860::8888");
    slirp_set_vnameserver6(pSlirp, NameServer6);
    slirp_set_disable_dns(pSlirp, true);
    slirp_set_disable_dns(pSlirp, false);

    struct in_addr *paNewRealNameservers = tstDupInAddr("9.9.9.9");
    struct in6_addr *paNewIPv6RealNameservers = tstDupIn6Addr("2001:db8::54");
    RTTESTI_CHECK(paNewRealNameservers != NULL);
    RTTESTI_CHECK(paNewIPv6RealNameservers != NULL);
    if (paNewRealNameservers && paNewIPv6RealNameservers)
    {
        slirp_set_RealNameservers(pSlirp, 1, paNewRealNameservers);
        slirp_set_IPv6RealNameservers(pSlirp, 1, paNewIPv6RealNameservers);
    }
    else
    {
        RTMemFree(paNewRealNameservers);
        RTMemFree(paNewIPv6RealNameservers);
    }

    RTTESTI_CHECK(slirp_version_string() != NULL);

    RTTestISub("Data path: IPv4 gateway ARP");

    uint8_t abRequest[sizeof(RTNETETHERHDR) + sizeof(RTNETARPIPV4)];
    RT_ZERO(abRequest);
    PRTNETETHERHDR pEth = (PRTNETETHERHDR)&abRequest[0];
    memset(&pEth->DstMac, 0xff, sizeof(pEth->DstMac));
    pEth->SrcMac.au8[0] = 0x08;
    pEth->SrcMac.au8[1] = 0x00;
    pEth->SrcMac.au8[2] = 0x27;
    pEth->SrcMac.au8[3] = 0x12;
    pEth->SrcMac.au8[4] = 0x34;
    pEth->SrcMac.au8[5] = 0x56;
    pEth->EtherType = RT_H2N_U16(RTNET_ETHERTYPE_ARP);

    PRTNETARPIPV4 pArp = (PRTNETARPIPV4)&abRequest[sizeof(*pEth)];
    pArp->Hdr.ar_htype = RT_H2N_U16(RTNET_ARP_ETHER);
    pArp->Hdr.ar_ptype = RT_H2N_U16(RTNET_ETHERTYPE_IPV4);
    pArp->Hdr.ar_hlen  = sizeof(RTMAC);
    pArp->Hdr.ar_plen  = sizeof(RTNETADDRIPV4);
    pArp->Hdr.ar_oper  = RT_H2N_U16(RTNET_ARPOP_REQUEST);
    pArp->ar_sha       = pEth->SrcMac;
    pArp->ar_spa.u     = tstParseIPv4("10.0.2.15").s_addr;
    pArp->ar_tpa.u     = Cfg.vhost.s_addr;

    RT_ZERO(Output);
    slirp_input(pSlirp, abRequest, sizeof(abRequest));
    RTTESTI_CHECK_MSG(Output.cFrames > 0, ("No frame returned for gateway ARP request"));
    RTTESTI_CHECK_MSG(Output.cbFrame >= sizeof(RTNETETHERHDR) + sizeof(RTNETARPIPV4),
                      ("ARP reply is too small: %zu", Output.cbFrame));
    if (Output.cbFrame >= sizeof(RTNETETHERHDR) + sizeof(RTNETARPIPV4))
    {
        PCRTNETETHERHDR pReplyEth = (PCRTNETETHERHDR)&Output.abFrame[0];
        PCRTNETARPIPV4 pReplyArp = (PCRTNETARPIPV4)&Output.abFrame[sizeof(*pReplyEth)];
        RTTESTI_CHECK(RT_N2H_U16(pReplyEth->EtherType) == RTNET_ETHERTYPE_ARP);
        RTTESTI_CHECK(RT_N2H_U16(pReplyArp->Hdr.ar_oper) == RTNET_ARPOP_REPLY);
        RTTESTI_CHECK(pReplyArp->ar_spa.u == Cfg.vhost.s_addr);
        RTTESTI_CHECK(pReplyArp->ar_tpa.u == pArp->ar_spa.u);
        RTTESTI_CHECK(memcmp(&pReplyArp->ar_tha, &pEth->SrcMac, sizeof(RTMAC)) == 0);
    }

    slirp_cleanup(pSlirp);
}


int main(int argc, char **argv)
{
    RT_NOREF(argc, argv);

    RTTEST hTest;
    int rc = RTTestInitAndCreate("tstNATLibslirpVBox", &hTest);
    if (rc)
        return rc;
    RTTestBanner(hTest);

    tstTcpMssIPv4();
    tstVBoxAbi();

    return RTTestSummaryAndDestroy(hTest);
}
