// Minimal HTTP/1.0 client over lwIP sockets (plain HTTP, port 80)

#ifndef HTTP_CLIENT_H_
#define HTTP_CLIENT_H_

#include <stdint.h>
#include <stddef.h>

#define HTTP_PORT        (80U)     // Plain HTTP port
#define HTTP_TIMEOUT_MS  (10000U)  // Send and receive timeout in ms

int32_t Http_Get(const char *host, const char *path, char *body, size_t bodySize);  // GET host/path; returns body length or a negative error

#endif // HTTP_CLIENT_H_
