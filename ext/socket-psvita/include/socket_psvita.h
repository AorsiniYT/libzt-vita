/*
 * socket_psvita.h - PSVita Socket Proxy Layer
 * 
 * Complete replacement for lwIP on PSVita platform.
 * Uses VitaSDK socket functions directly via macro wrappers.
 */

#ifndef SOCKET_PSVITA_H
#define SOCKET_PSVITA_H

#ifdef __PSVITA__

#include <stdint.h>
#include <stddef.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <psp2/net/net.h>

/* ===============================================
 * IPv6 Stub Definitions (PSVita doesn't support IPv6)
 * =============================================== */
#ifndef IPPROTO_IPV6
#define IPPROTO_IPV6 41
#endif

#ifndef IPV6_V6ONLY
#define IPV6_V6ONLY 27
#endif

/* ===============================================
 * lwIP Compatibility Macros (redirect to VitaSDK)
 * These macros map lwIP socket names to VitaSDK
 * =============================================== */

/* Basic socket operations */
#define lwip_socket(domain, type, proto)           psvita_socket(domain, type, proto)
#define lwip_bind(fd, addr, len)                   psvita_bind(fd, (const struct sockaddr*)(addr), len)
#define lwip_listen(fd, backlog)                   sceNetListen(fd, backlog)
#define lwip_accept(fd, addr, len)                 sceNetAccept(fd, (SceNetSockaddr*)(addr), (unsigned int*)(len))
#define lwip_connect(fd, addr, len)                sceNetConnect(fd, (const SceNetSockaddr*)(addr), len)
#define lwip_send(fd, buf, len, flags)             sceNetSend(fd, (void*)(buf), len, flags)
#define lwip_recv(fd, buf, len, flags)             recv(fd, (void*)(buf), len, flags)
#define lwip_sendto(fd, buf, len, flags, addr, addrlen) psvita_sendto(fd, (void*)(buf), len, flags, (const struct sockaddr*)(addr), addrlen)
#define lwip_recvfrom(fd, buf, len, flags, addr, addrlen) psvita_recvfrom(fd, (void*)(buf), len, flags, (struct sockaddr*)(addr), (socklen_t*)(addrlen))
#define lwip_close(fd)                             psvita_close(fd)
#define lwip_setsockopt(fd, level, optname, optval, optlen) psvita_setsockopt(fd, level, optname, (void*)(optval), optlen)
#define lwip_getsockopt(fd, level, optname, optval, optlen) psvita_getsockopt(fd, level, optname, (void*)(optval), (socklen_t*)(optlen))
#define lwip_getsockname(fd, addr, len)            psvita_getsockname(fd, (struct sockaddr*)(addr), (socklen_t*)(len))
#define lwip_getpeername(fd, addr, len)            sceNetGetpeername(fd, (SceNetSockaddr*)(addr), (unsigned int*)(len))
#define lwip_read(fd, buf, len)                    recv(fd, (void*)(buf), len, 0)
#define lwip_write(fd, buf, len)                   sceNetSend(fd, (void*)(buf), len, 0)

/* readv/writev not supported on VitaSDK - return -1 */
#define lwip_readv(fd, iov, iovcnt)                (-1)
#define lwip_writev(fd, iov, iovcnt)               (-1)

/* Select, poll, fcntl, ioctl - simple NO-OP for now */
#define lwip_select(nfds, readfds, writefds, exceptfds, timeout) select(nfds, readfds, writefds, exceptfds, timeout)
#define lwip_poll(fds, nfds, timeout)              (-1)
#define lwip_fcntl(fd, cmd, flags)                 (-1)
#define lwip_ioctl(fd, request, argp)              (-1)

/* Message I/O - VitaSDK doesn't have standard equivalents */
#define lwip_sendmsg(fd, msg, flags)               (-1)
#define lwip_recvmsg(fd, msg, flags)               (-1)

/* Shutdown - may not be available on VitaSDK */
#define lwip_shutdown(fd, how)                     (-1)

/* ===============================================
 * Function Declarations for wrapper functions
 * =============================================== */

#ifdef __cplusplus
extern "C" {
#endif

/* DNS resolution functions (simple stubs for now) */
struct hostent* socket_psvita_gethostbyname(const char* name);
int socket_psvita_gethostbyname_r(const char* name, struct hostent* ret, char* buf, 
                                  size_t buflen, struct hostent** result, int* h_errnop);

/* Address conversion functions */
const char* socket_psvita_inet_ntop(int af, const void* src, char* dst, socklen_t size);
int socket_psvita_inet_pton(int af, const char* src, void* dst);

/* DNS server management (stubs for PSVita) */
void socket_psvita_dns_setserver(uint8_t numdns, const struct in_addr* dnsserver);
struct in_addr* socket_psvita_dns_getserver(uint8_t numdns);

/* Network interface management (stubs for PSVita - not used) */
int socket_psvita_netif_init(uint64_t net_id, const uint8_t* mac, uint16_t mtu);
int socket_psvita_netif_destroy(uint64_t net_id);
int socket_psvita_netif_add_ip(uint64_t net_id, const uint8_t* ip_addr, const uint8_t* netmask, int is_ipv6);
int socket_psvita_netif_remove_ip(uint64_t net_id, const uint8_t* ip_addr, int is_ipv6);

/* Query network state - used by Controls.cpp to get assigned IPs */
int socket_psvita_netif_get_ipv4(uint64_t net_id, uint32_t* ip_addr, uint32_t* netmask);

/* Library initialization */
int socket_psvita_lib_init(void);
int socket_psvita_lib_cleanup(void);

/* String functions (missing from PSVita libc) */
size_t strnlen(const char *s, size_t maxlen);
int usleep(unsigned int useconds);

/* File descriptor operations (missing from PSVita libc) */
int dup2(int oldfd, int newfd);

/* Unix Domain Sockets (not supported on PSVita) */
#ifndef SUN_LEN
#define SUN_LEN(su) \
	(sizeof(*(su)) - sizeof((su)->sun_path) + strlen((su)->sun_path))
#endif

struct sockaddr_un {
	unsigned char sun_len;
	unsigned char sun_family;
	char sun_path[104];
};

/* Interface enumeration (stub for PSVita) */
struct ifaddrs {
    struct ifaddrs* ifa_next;
    char* ifa_name;
    unsigned int ifa_flags;
    struct sockaddr* ifa_addr;
    struct sockaddr* ifa_netmask;
    struct sockaddr* ifa_broadaddr;
    struct sockaddr* ifa_dstaddr;
    void* ifa_data;
};

int getifaddrs(struct ifaddrs **ifap);
void freeifaddrs(struct ifaddrs *ifa);

/* ===============================================
 * Socket Receive Functions (Critical for UDP)
 * These wrappers bridge BSD socket API with VitaSDK
 * =============================================== */

/**
 * Receive UDP datagram from socket
 * Wrapper around sceNetRecvfrom() for BSD compatibility
 * CRITICAL: Called by Phy<>::poll() when receiving UDP packets
 */
ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags,
                 struct sockaddr *src_addr, socklen_t *addrlen);

/**
 * Simple recv wrapper for TCP or unconnected UDP
 */
ssize_t recv(int sockfd, void *buf, size_t len, int flags);

/* ===============================================
 * PSVita-Specific Function Wrappers (for Phy.hpp)
 * These call the actual implementations with logging
 * =============================================== */

/**
 * Create a socket with logging and error handling
 * PSVita version: Calls socket_psvita::socket() wrapper
 */
int psvita_socket(int domain, int type, int protocol);

/**
 * Bind a socket with logging
 * PSVita version: Calls socket_psvita::bind() wrapper
 */
int psvita_bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);

/**
 * Close a socket with logging
 * PSVita version: Calls socket_psvita::close() wrapper
 */
int psvita_close(int sockfd);

/**
 * Set socket options with logging
 * PSVita version: Calls socket_psvita::setsockopt() wrapper
 */
int psvita_setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen);

/**
 * Get socket options
 * PSVita version: Calls socket_psvita::getsockopt() wrapper
 */
int psvita_getsockopt(int sockfd, int level, int optname, void *optval, socklen_t *optlen);

/**
 * Get socket name
 * PSVita version: Calls socket_psvita::getsockname() wrapper
 */
int psvita_getsockname(int sockfd, struct sockaddr *addr, socklen_t *addrlen);

/**
 * Send to a socket
 * PSVita version: Calls socket_psvita::sendto() wrapper
 */
ssize_t psvita_sendto(int sockfd, const void *buf, size_t len, int flags,
                      const struct sockaddr *dest_addr, socklen_t addrlen);

/**
 * Receive from a socket
 * PSVita version: Calls socket_psvita::recvfrom() wrapper
 */
ssize_t psvita_recvfrom(int sockfd, void *buf, size_t len, int flags,
                        struct sockaddr *src_addr, socklen_t *addrlen);

/**
 * Wait for sockets to be ready
 * PSVita version: Calls socket_psvita::select() wrapper with VitaSDK support
 */
int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout);

#ifdef __cplusplus
}
#endif

#endif /* __PSVITA__ */

#endif /* SOCKET_PSVITA_H */
