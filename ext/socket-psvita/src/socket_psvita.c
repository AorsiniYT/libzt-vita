/*
 * socket_psvita.c - PSVita Socket Proxy Implementation
 * 
 * Minimal stubs for socket_psvita functions.
 * All real socket operations use VitaSDK via macros in socket_psvita.h
 */

#include "socket_psvita.h"

#ifdef __PSVITA__

#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/threadmgr.h>

/* ===============================================
 * DNS Resolution Stubs
 * =============================================== */

struct hostent* socket_psvita_gethostbyname(const char* name)
{
    /* VitaSDK doesn't provide DNS resolution in the same way.
     * Applications should use sceNetResolverCreate + sceNetResolverStartNtoa
     * For now, return NULL to indicate no resolution */
    return NULL;
}

int socket_psvita_gethostbyname_r(const char* name, struct hostent* ret, char* buf,
                                  size_t buflen, struct hostent** result, int* h_errnop)
{
    if (result) *result = NULL;
    if (h_errnop) *h_errnop = 2;  /* HOST_NOT_FOUND */
    return -1;
}

/* ===============================================
 * Address Conversion Stubs
 * =============================================== */

const char* socket_psvita_inet_ntop(int af, const void* src, char* dst, socklen_t size)
{
    if (!src || !dst || size < 1) return NULL;
    
    /* Use standard POSIX inet_ntop - VitaSDK has it */
    switch (af) {
        case AF_INET:
            if (size < 16) return NULL;
            {
                struct in_addr addr = *(struct in_addr*)src;
                const char* result = inet_ntoa(addr);
                if (result) {
                    strncpy(dst, result, size - 1);
                    dst[size - 1] = '\0';
                    return dst;
                }
                return NULL;
            }
        case AF_INET6:
            if (size < 40) return NULL;
            /* VitaSDK might not have IPv6, just null-terminate */
            dst[0] = '\0';
            return dst;
        default:
            return NULL;
    }
}

int socket_psvita_inet_pton(int af, const char* src, void* dst)
{
    if (!src || !dst) return -1;
    
    switch (af) {
        case AF_INET: {
            struct in_addr addr;
            if (inet_aton(src, &addr) <= 0) return 0;  /* Invalid */
            *(struct in_addr*)dst = addr;
            return 1;  /* Valid */
        }
        case AF_INET6:
            /* IPv6 not supported on PSVita */
            return 0;
        default:
            return -1;
    }
}

/* ===============================================
 * DNS Server Management (Stubs)
 * =============================================== */

static struct in_addr g_dns_servers[2] = {0};

void socket_psvita_dns_setserver(uint8_t numdns, const struct in_addr* dnsserver)
{
    if (numdns < 2 && dnsserver) {
        g_dns_servers[numdns] = *dnsserver;
    }
}

struct in_addr* socket_psvita_dns_getserver(uint8_t numdns)
{
    if (numdns < 2) {
        return &g_dns_servers[numdns];
    }
    return NULL;
}

/* ===============================================
 * Network Interface Management (Stubs)
 * =============================================== */

int socket_psvita_netif_init(uint64_t net_id, const uint8_t* mac, uint16_t mtu)
{
    /* PSVita uses VitaSDK network directly, no virtual interfaces needed */
    return 0;
}

int socket_psvita_netif_destroy(uint64_t net_id)
{
    /* No-op for PSVita */
    return 0;
}

int socket_psvita_netif_add_ip(uint64_t net_id, const uint8_t* ip_addr, 
                               const uint8_t* netmask, int is_ipv6)
{
    /* PSVita uses VitaSDK network directly */
    return 0;
}

int socket_psvita_netif_remove_ip(uint64_t net_id, const uint8_t* ip_addr, int is_ipv6)
{
    /* PSVita uses VitaSDK network directly */
    return 0;
}

/* ===============================================
 * Library Initialization (Stubs)
 * =============================================== */

int socket_psvita_lib_init(void)
{
    /* PSVita network is initialized by VitaSDK itself */
    return 0;
}

int socket_psvita_lib_cleanup(void)
{
    /* PSVita network is managed by VitaSDK */
    return 0;
}

/* ===============================================
 * String Functions (Missing from PSVita libc)
 * =============================================== */

size_t strnlen(const char *s, size_t maxlen)
{
    size_t len = 0;
    while (len < maxlen && s[len] != '\0') {
        len++;
    }
    return len;
}

int usleep(unsigned int useconds)
{
    /* PSVita doesn't have usleep - use sceKernelDelayThread instead */
    sceKernelDelayThread(useconds);
    return 0;
}

int dup2(int oldfd, int newfd)
{
    /* PSVita doesn't have dup2. This is used for stdout/stderr redirection.
     * Since PSVita doesn't support file descriptor manipulation like this,
     * we just return -1 to indicate failure. The redirectUnixOutputs function
     * will handle this gracefully. */
    return -1;
}

/* Interface enumeration (stub for PSVita) */
int getifaddrs(struct ifaddrs **ifap)
{
    /* PSVita doesn't have interface enumeration like Linux/BSD
     * Return empty list - Binder.hpp has fallback to wildcard binding */
    *ifap = NULL;
    return 0;
}

void freeifaddrs(struct ifaddrs *ifa)
{
    /* No-op stub */
    (void)ifa;
}

#endif /* __PSVITA__ */
