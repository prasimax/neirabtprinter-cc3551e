/**
 * @file    http_client.c
 * @brief   Minimal HTTP/1.0 client over lwIP sockets.
 */

#include <stdio.h>
#include <string.h>

#include "lwip/sockets.h"
#include "lwip/netdb.h"

#include "http_client.h"

#define HTTP_REQUEST_MAX  (256U)

/**
 * @brief   Resolve the host and open a TCP connection to it.
 * @param   host  Host name.
 * @return  Socket descriptor, or -1 on failure.
 */
static int Http_Connect(const char *host)
{
    struct addrinfo  hints;
    struct addrinfo *result = NULL;
    struct timeval   timeout;
    char             port[6];
    int              sock;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    snprintf(port, sizeof(port), "%u", (unsigned)HTTP_PORT);

    if ((lwip_getaddrinfo(host, port, &hints, &result) != 0) || (result == NULL))
    {
        return -1;
    }

    sock = lwip_socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (sock >= 0)
    {
        timeout.tv_sec  = HTTP_TIMEOUT_MS / 1000U;
        timeout.tv_usec = (HTTP_TIMEOUT_MS % 1000U) * 1000U;
        lwip_setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        lwip_setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

        if (lwip_connect(sock, result->ai_addr, result->ai_addrlen) != 0)
        {
            lwip_close(sock);
            sock = -1;
        }
    }

    lwip_freeaddrinfo(result);
    return sock;
}

/**
 * @brief   Send an HTTP GET request and read the response body.
 * @param   host      Host name, e.g. "api.open-meteo.com".
 * @param   path      Path and query, e.g. "/v1/forecast?...".
 * @param   body      Buffer for the response body (NUL-terminated).
 * @param   bodySize  Size of the body buffer.
 * @return  Body length on success; -1 connect error, -2 send error,
 *          -3 no or bad response, -4 HTTP status not 200.
 */
int32_t Http_Get(const char *host, const char *path, char *body, size_t bodySize)
{
    char    request[HTTP_REQUEST_MAX];
    int     sock;
    int     len;
    size_t  total = 0;
    char   *bodyStart;
    int     status = 0;

    if ((body == NULL) || (bodySize < 2U))
    {
        return -3;
    }

    sock = Http_Connect(host);
    if (sock < 0)
    {
        return -1;
    }

    len = snprintf(request, sizeof(request),
                   "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: cc3551e\r\nConnection: close\r\n\r\n",
                   path, host);
    if ((len <= 0) || ((size_t)len >= sizeof(request)) ||
        (lwip_send(sock, request, (size_t)len, 0) != len))
    {
        lwip_close(sock);
        return -2;
    }

    /* Read the whole response (headers and body); the server closes the connection */
    while (total < (bodySize - 1U))
    {
        len = lwip_recv(sock, body + total, bodySize - 1U - total, 0);
        if (len <= 0)
        {
            break;
        }
        total += (size_t)len;
    }
    body[total] = '\0';
    lwip_close(sock);

    if ((sscanf(body, "HTTP/%*d.%*d %d", &status) != 1))
    {
        return -3;
    }
    if (status != 200)
    {
        return -4;
    }

    /* Move the body to the start of the buffer */
    bodyStart = strstr(body, "\r\n\r\n");
    if (bodyStart == NULL)
    {
        return -3;
    }
    bodyStart += 4;
    total = strlen(bodyStart);
    memmove(body, bodyStart, total + 1U);

    return (int32_t)total;
}
