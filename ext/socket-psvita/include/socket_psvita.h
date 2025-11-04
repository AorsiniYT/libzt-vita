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
#define lwip_socket(domain, type, proto)           sceNetSocket(NULL, domain, type, proto)
#define lwip_bind(fd, addr, len)                   sceNetBind(fd, (const SceNetSockaddr*)(addr), len)
#define lwip_listen(fd, backlog)                   sceNetListen(fd, backlog)
#define lwip_accept(fd, addr, len)                 sceNetAccept(fd, (SceNetSockaddr*)(addr), (unsigned int*)(len))
#define lwip_connect(fd, addr, len)                sceNetConnect(fd, (const SceNetSockaddr*)(addr), len)
#define lwip_send(fd, buf, len, flags)             sceNetSend(fd, (void*)(buf), len, flags)
#define lwip_recv(fd, buf, len, flags)             sceNetRecv(fd, (void*)(buf), len, flags)
#define lwip_sendto(fd, buf, len, flags, addr, addrlen) sceNetSendto(fd, (void*)(buf), len, flags, (const SceNetSockaddr*)(addr), addrlen)
#define lwip_recvfrom(fd, buf, len, flags, addr, addrlen) sceNetRecvfrom(fd, (void*)(buf), len, flags, (SceNetSockaddr*)(addr), (unsigned int*)(addrlen))
#define lwip_close(fd)                             sceNetSocketClose(fd)
#define lwip_setsockopt(fd, level, optname, optval, optlen) sceNetSetsockopt(fd, level, optname, (void*)(optval), optlen)
#define lwip_getsockopt(fd, level, optname, optval, optlen) sceNetGetsockopt(fd, level, optname, (void*)(optval), (unsigned int*)(optlen))
#define lwip_getsockname(fd, addr, len)            sceNetGetsockname(fd, (SceNetSockaddr*)(addr), (unsigned int*)(len))
#define lwip_getpeername(fd, addr, len)            sceNetGetpeername(fd, (SceNetSockaddr*)(addr), (unsigned int*)(len))
#define lwip_read(fd, buf, len)                    sceNetRecv(fd, (void*)(buf), len, 0)
#define lwip_write(fd, buf, len)                   sceNetSend(fd, (void*)(buf), len, 0)

/* readv/writev not supported on VitaSDK - return -1 */
#define lwip_readv(fd, iov, iovcnt)                (-1)
#define lwip_writev(fd, iov, iovcnt)               (-1)

/* Select, poll, fcntl, ioctl - simple NO-OP for now */
#define lwip_select(nfds, readfds, writefds, exceptfds, timeout) (-1)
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

#ifdef __cplusplus
}
#endif

#endif /* __PSVITA__ */

#endif /* SOCKET_PSVITA_H */
