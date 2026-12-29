/*
 * Copyright (c) 2024-2025 dresden elektronik ingenieurtechnik gmbh.
 * All rights reserved.
 *
 * The software in this package is published under the terms of the BSD
 * style license a copy of which has been included with this distribution in
 * the LICENSE.txt file.
 *
 */

#include <unistd.h>
#include <stdint.h>
#include <arpa/inet.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <errno.h>

#include "deconz/n_tcp.h"
#include "deconz/u_assert.h"
#include "deconz/u_memory.h"
#include "deconz/u_sstream.h"
#include "deconz/dbg_trace.h"


int N_TcpInit(N_TcpSocket *tcp, int af)
{
    tcp->fd = -1;
    tcp->addr.af = N_AF_UNKNOWN;

    if (af == N_AF_IPV4)
    {
        tcp->addr.af = af;
        af = AF_INET;
    }
    else if (af == N_AF_IPV6)
    {
        tcp->addr.af = af;
        af = AF_INET6;
    }
    else
    {
        return 0;
    }

    tcp->fd = socket(af, SOCK_STREAM, 0);
    if (tcp->fd < 0)
    {
        tcp->fd = -1;
        tcp->addr.af = N_AF_UNKNOWN;
        return 0;
    }

    return 1;
}

int N_TcpConnect(N_TcpSocket *tcp, const char *host, unsigned short port)
{
    struct addrinfo hints, *res, *p;
    U_SStream ss;
    char portstr[16];

    U_sstream_init(&ss, portstr, sizeof(portstr));
    U_sstream_put_long(&ss, (long)port);

    U_memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;

    if      (tcp->addr.af == N_AF_IPV4) { hints.ai_family = AF_INET; }
    else if (tcp->addr.af == N_AF_IPV6) { hints.ai_family = AF_INET6; }
    else                                { return 0; }

    if (tcp->fd < 0)
        return 0;

    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, portstr, &hints, &res) != 0)
        return 0;

    for (p = res; p != NULL; p = p->ai_next)
    {
        size_t addrsz = 0;

        if (p->ai_family == AF_INET)
        {
            addrsz = sizeof(struct sockaddr_in);
        }
        else if (p->ai_family == AF_INET6)
        {
            addrsz = sizeof(struct sockaddr_in6);
        }

        if (addrsz)
        {
            if (connect(tcp->fd, p->ai_addr, addrsz) == 0)
            {
                freeaddrinfo(res);
                return 1;
            }
        }
    }

    freeaddrinfo(res);
    N_TcpClose(tcp);
    return 0;
}

int N_TcpBind(N_TcpSocket *tcp, const N_Address *addr, unsigned short port)
{
    int reuse_addr = 1;
    struct sockaddr_in addr4;
    struct sockaddr_in6 addr6;

    if (tcp->fd < 0)
    {
        return 0;
    }

    /********************************************************************/
    /* The setsockopt() function is used to allow the local address to  */
    /* be reused when the server is restarted before the required wait  */
    /* time expires.                                                    */
    /********************************************************************/

    if (setsockopt(tcp->fd, SOL_SOCKET, SO_REUSEADDR, (void *)&reuse_addr, sizeof(reuse_addr)) < 0)
    {
    }

    U_memset(&addr4, 0, sizeof(addr4));
    U_memset(&addr6, 0, sizeof(addr6));

    if (addr->af == N_AF_IPV4)
    {
        addr4.sin_family = AF_INET;
        addr4.sin_port   = htons(port);
        {
            uint32_t ip = 0;
            U_memcpy(&ip, addr->data, sizeof(ip));
            addr4.sin_addr.s_addr = htonl(ip);
        }

        if (bind(tcp->fd, (struct sockaddr *)&addr4, sizeof(addr4)) == 0)
        {
            return 1;
        }
    }
    else if (addr->af == N_AF_IPV6)
    {
        addr6.sin6_family = AF_INET6;
        addr6.sin6_port   = htons(port);
        {
            int any = 1;
            for (int i = 0; i < 16; i++)
            {
                if (addr->data[i] != 0)
                {
                    any = 0;
                    break;
                }
            }
            if (any)
                addr6.sin6_addr = in6addr_any;
            else
                U_memcpy(&addr6.sin6_addr, addr->data, 16);
        }

        if (bind(tcp->fd, (struct sockaddr *)&addr6, sizeof(addr6)) == 0)
        {
            return 1;
        }
    }

    return 0;
}

int N_TcpListen(N_TcpSocket *tcp, int backlog)
{
    if (tcp->fd >= 0 && listen(tcp->fd, backlog) == 0)
    {
        return 1;
    }

    return 0;
}

int N_TcpAccept(N_TcpSocket *tcp, N_TcpSocket *client)
{
    struct sockaddr_in6 addr6;
    struct sockaddr_in *addr4;
    socklen_t addrlen = sizeof(addr6);

    client->addr.af = N_AF_UNKNOWN;

    if (tcp->fd < 0)
        return 0;

    client->fd = accept(tcp->fd, (struct sockaddr*)&addr6, &addrlen);
    if (client->fd < 0)
    {
        client->fd = -1;
        return 0;
    }

    if (addrlen == sizeof(addr6))
    {
        client->port = addr6.sin6_port;
        client->addr.af = N_AF_IPV6; /* this can also be a mapped IPv4 address */
        U_memcpy(&client->addr.data[0], &addr6.sin6_addr, 16);
    }
    else if (addrlen == sizeof(*addr4))
    {
        addr4 = (struct sockaddr_in*)&addr6;
        client->port = addr4->sin_port;
        client->addr.af = N_AF_IPV4;
        U_memcpy(&client->addr.data[0], &addr4->sin_addr.s_addr, 4);
    }
    else
    {
        /* TODO test, shouldn't happen */
        client->addr.af = N_AF_UNKNOWN;
        client->port = 0;
    }

    return 1;
}

int N_TcpClose(N_TcpSocket *tcp)
{
    if (tcp->fd >= 0)
    {
        close(tcp->fd);
        tcp->fd = -1;
        return 1;
    }
    return 0;
}

int N_TcpCanRead(N_TcpSocket *tcp)
{
    struct pollfd pfd;

    if (tcp->fd < 0)
    {
        return 0;
    }

    pfd.fd = tcp->fd;
    pfd.events = POLLIN;
    pfd.revents = 0;

    if (poll(&pfd, 1, 0) > 0 && (pfd.revents & (POLLIN | POLLHUP | POLLERR)))
    {
        return 1;
    }

    return 0;
}

int N_TcpCanWrite(N_TcpSocket *tcp)
{
    struct pollfd pfd;

    if (tcp->fd < 0)
    {
        return 0;
    }

    pfd.fd = tcp->fd;
    pfd.events = POLLOUT;
    pfd.revents = 0;

    if (poll(&pfd, 1, 0) > 0 && (pfd.revents & (POLLOUT | POLLHUP | POLLERR)))
    {
        return 1;
    }

    return 0;
}

int N_TcpFlush(N_TcpSocket *tcp)
{
    return 0;
}

int N_TcpRead(N_TcpSocket *tcp, void *buf, unsigned maxlen)
{
    ssize_t n;

    U_ASSERT(maxlen <= 0x7FFFFFFF); /* positive int range */

    if (tcp->fd >= 0)
    {
        for (;;)
        {
            n = read(tcp->fd, buf, (size_t)maxlen);
            if (n == -1)
            {
                if (errno == EINTR)
                    continue;
                if (errno == EBADF)
                    tcp->fd = -1;
            }
            break;
        }
        return (int)n;
    }

    return -1;
}

int N_TcpWrite(N_TcpSocket *tcp, const void *buf, unsigned len)
{
    int err;
    ssize_t n;
    ssize_t pos;
    const char *data;

    pos = 0;
    if (tcp->fd >= 0 && len)
    {
        pos = 0;
        data = buf;

        for (;pos < (ssize_t)len;)
        {
            n = write(tcp->fd, &data[pos], (ssize_t)(len - pos));
            if (n == -1)
            {
                err = errno;
#ifdef DECONZ_DEBUG_BUILD
                DBG_Printf(DBG_ERROR, "TCP write errno: %d\n", err);
                DBG_Flush();
#endif
                if (err == EINTR)
                    continue;

                if (err == EPIPE || err == ECONNRESET)
                {
                    N_TcpClose(tcp);
                }
                else if (err == EBADF)
                {
                    tcp->fd = -1;
                }

                if (tcp->fd >= 0)
                {
                    N_TcpClose(tcp);
                    U_ASSERT(0 && "unhandled errno");
                }

                return 0;
            }

            if (n > 0)
            {
                pos += n;
                U_ASSERT(pos <= (ssize_t)len);
            }
            else
            {
                break;
            }
        }
    }

    return (int)pos;
}
