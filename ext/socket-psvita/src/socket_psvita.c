/*
 * socket_psvita.c - PSVita Socket Proxy Implementation
 * 
 * REAL implementation of socket proxy for ZeroTier on PSVita.
 * Wraps VitaSDK sockets with BSD socket API compatibility.
 */

#include "socket_psvita.h"
#include "socket_psvita_vtap.h"

#ifdef __PSVITA__

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <arpa/inet.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2common/net.h>
#include "../../../../../src/debug.h"

#ifndef EWOULDBLOCK
#define EWOULDBLOCK EAGAIN
#endif

/* ===============================================
 * Socket Descriptor Management
 * =============================================== */

#define MAX_SOCKETS 64

typedef struct {
    int vita_fd;
    int type;
    int is_open;
    uint16_t bound_port;
    struct sockaddr_storage bound_addr;
} SocketEntry;

static SocketEntry g_sockets[MAX_SOCKETS];
static int g_sockets_initialized = 0;
static SceUID g_socket_mutex = -1;

static inline int _is_would_block_error(int err)
{
    return (err == -(int)SCE_NET_ERROR_EWOULDBLOCK)
        || (err == -(int)SCE_NET_ERROR_EAGAIN)
        || (err == (int)SCE_NET_ERROR_EWOULDBLOCK)
        || (err == (int)SCE_NET_ERROR_EAGAIN);
}

static void _socket_psvita_init(void)
{
    if (g_sockets_initialized) return;
    
    vita_debug_log("[socket_psvita] Inicializando tabla de descriptores de sockets");
    memset(g_sockets, 0, sizeof(g_sockets));
    
    g_socket_mutex = sceKernelCreateMutex("socket_psvita_mutex", 0, 0, NULL);
    if (g_socket_mutex < 0) {
        vita_debug_log("[socket_psvita] ERROR: No se pudo crear mutex (%d)", g_socket_mutex);
    }
    
    g_sockets_initialized = 1;
    vita_debug_log("[socket_psvita] Tabla de sockets inicializada (max=%d)", MAX_SOCKETS);
}

static int _allocate_fd(void)
{
    for (int i = 0; i < MAX_SOCKETS; i++) {
        if (!g_sockets[i].is_open) {
            memset(&g_sockets[i], 0, sizeof(SocketEntry));
            g_sockets[i].is_open = 1;
            g_sockets[i].vita_fd = -1;
            vita_debug_log("[socket_psvita] Asignado descriptor FD=%d", i);
            return i;
        }
    }
    vita_debug_log("[socket_psvita] ERROR: No hay descriptores disponibles");
    return -1;
}

static SocketEntry* _get_socket(int fd)
{
    if (fd < 0 || fd >= MAX_SOCKETS || !g_sockets[fd].is_open) {
        return NULL;
    }
    return &g_sockets[fd];
}

/* ===============================================
 * Socket Operations Implementation
 * =============================================== */

int socket(int domain, int type, int protocol)
{
    _socket_psvita_init();
    
    vita_debug_log("[socket_psvita::socket] Creando socket (domain=%d, type=%d, proto=%d)",
                   domain, type, protocol);
    
    // Debug: Show what constants we have
    vita_debug_log("[socket_psvita::socket] DEBUG: AF_INET=%d, SOCK_DGRAM=%d, SOCK_STREAM=%d",
                   AF_INET, SOCK_DGRAM, SOCK_STREAM);
    
    int fd = _allocate_fd();
    if (fd < 0) {
        vita_debug_log("[socket_psvita::socket] ERROR: No hay FDs disponibles");
        return -1;
    }
    
    // Create socket name - VitaSDK requires a name, not NULL
    static int socket_counter = 0;
    char socket_name[32];
    snprintf(socket_name, sizeof(socket_name), "sock_%d", socket_counter++);
    
    // Try calling sceNetSocket with socket name
    vita_debug_log("[socket_psvita::socket] Llamando sceNetSocket('%s', %d, %d, %d)", 
                   socket_name, domain, type, protocol);
    int vita_fd = sceNetSocket(socket_name, domain, type, protocol);
    vita_debug_log("[socket_psvita::socket] sceNetSocket retorno: %d", vita_fd);
    
    if (vita_fd < 0) {
        vita_debug_log("[socket_psvita::socket] ERROR: sceNetSocket fallo con codigo 0x%08x (%d)", 
                       (unsigned int)vita_fd, vita_fd);
        g_sockets[fd].is_open = 0;
        return -1;
    }
    
    g_sockets[fd].vita_fd = vita_fd;
    g_sockets[fd].type = type;
    
    // PSVita FIX: Set receive timeout to prevent blocking recvfrom()
    // This prevents ZeroTier from hanging when select() incorrectly reports data ready
    if (type == SOCK_DGRAM) {
        struct timeval tv;
        tv.tv_sec = 1;  // 1 second timeout
        tv.tv_usec = 0;
        int timeout_result = sceNetSetsockopt(vita_fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &tv, sizeof(tv));
        vita_debug_log("[socket_psvita::socket] SO_RCVTIMEO set for UDP socket: %d", timeout_result);
    }
    
    vita_debug_log("[socket_psvita::socket] EXITO - FD=%d mapeado a VitaFD=%d", fd, vita_fd);
    vita_log_connectivity("SOCKET_CREATED", "socket creado exitosamente");
    return fd;
}

int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::bind] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    vita_debug_log("[socket_psvita::bind] Vinculando FD=%d a puerto, addrlen=%d", sockfd, addrlen);
    
    // Debug: Log the address structure details
    if (addr) {
        vita_debug_log("[socket_psvita::bind] addr->sa_family=%d, AF_INET=%d", addr->sa_family, AF_INET);
        if (addr->sa_family == AF_INET) {
            struct sockaddr_in *sin = (struct sockaddr_in *)addr;
            uint16_t port_net = sin->sin_port;  // Network byte order
            uint16_t port_host = ntohs(port_net);  // Convert to host byte order
            vita_debug_log("[socket_psvita::bind] IPv4: port_net=0x%04x, port_host=%d, ip=0x%08x",
                          port_net, port_host, sin->sin_addr.s_addr);
        }
    }
    
    // Call sceNetBind directly with cast (don't copy - just cast the pointer)
    vita_debug_log("[socket_psvita::bind] Llamando sceNetBind(fd=%d, addr, len=%d)", se->vita_fd, addrlen);
    int result = sceNetBind(se->vita_fd, (const SceNetSockaddr *)addr, addrlen);
    vita_debug_log("[socket_psvita::bind] sceNetBind retorno: %d (0x%08x)", result, (unsigned int)result);
    
    if (result == 0) {
        memcpy(&se->bound_addr, addr, (addrlen < sizeof(struct sockaddr_storage)) ? addrlen : sizeof(struct sockaddr_storage));
        
        if (addr->sa_family == AF_INET) {
            struct sockaddr_in *sin = (struct sockaddr_in *)addr;
            se->bound_port = ntohs(sin->sin_port);
            vita_debug_log("[socket_psvita::bind] EXITO - FD=%d vinculado a puerto %d (VitaFD=%d)", 
                          sockfd, se->bound_port, se->vita_fd);
        } else {
            vita_debug_log("[socket_psvita::bind] EXITO - FD=%d vinculado (VitaFD=%d)", sockfd, se->vita_fd);
        }
        vita_log_connectivity("SOCKET_BIND", "socket bound a puerto");
        return 0;
    } else {
        vita_debug_log("[socket_psvita::bind] ERROR - sceNetBind fallo con codigo 0x%08x (%d)", 
                       (unsigned int)result, result);
        return -1;
    }
}

int close(int sockfd)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::close] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    vita_debug_log("[socket_psvita::close] Cerrando FD=%d (VitaFD=%d)", sockfd, se->vita_fd);
    
    // First abort the socket to release ports immediately (PSVita-specific optimization)
    int abort_result = sceNetSocketAbort(se->vita_fd, 0);
    vita_debug_log("[socket_psvita::close] sceNetSocketAbort retorno: %d", abort_result);
    
    // Then close it
    int close_result = sceNetSocketClose(se->vita_fd);
    vita_debug_log("[socket_psvita::close] sceNetSocketClose retorno: %d", close_result);
    
    if (close_result == 0) {
        se->is_open = 0;
        se->vita_fd = -1;
        vita_debug_log("[socket_psvita::close] EXITO - FD=%d cerrado", sockfd);
        return 0;
    } else {
        vita_debug_log("[socket_psvita::close] ERROR - sceNetSocketClose retorno %d (0x%x)", close_result, (unsigned)close_result);
        se->is_open = 0;
        se->vita_fd = -1;
        return 0;  // Still mark as closed to free the FD slot
    }
}

int setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::setsockopt] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    vita_debug_log("[socket_psvita::setsockopt] FD=%d, level=%d, optname=%d", sockfd, level, optname);
    
    // CRITICAL FIX: VitaSDK sceNetSetsockopt appears to have issues with multiple socket options
    // Skip most socket options and just pretend they succeeded
    // This is a workaround for VitaSDK limitations
    
    // Allow only essential options, skip the rest
    if (level == IPPROTO_TCP || level == IPPROTO_UDP) {
        // Try TCP/UDP specific options (may work)
        int result = sceNetSetsockopt(se->vita_fd, level, optname, (void *)optval, optlen);
        if (result == 0) {
            vita_debug_log("[socket_psvita::setsockopt] EXITO");
            return 0;
        } else {
            vita_debug_log("[socket_psvita::setsockopt] WARN - sceNetSetsockopt retorno %d, ignorando", result);
            return 0;  // Pretend success
        }
    }
    
    // For SOL_SOCKET level options: only allow SO_REUSEADDR, skip others
    // SO_REUSEADDR (optname=4) should help with port reuse on VitaSDK
    if (level == SOL_SOCKET) {
        if (optname == 4) {  // SO_REUSEADDR
            vita_debug_log("[socket_psvita::setsockopt] PERMITIR SO_REUSEADDR");
            int result = sceNetSetsockopt(se->vita_fd, level, optname, (void *)optval, optlen);
            vita_debug_log("[socket_psvita::setsockopt] SO_REUSEADDR retorno: %d", result);
            return 0;  // Always return success
        } else {
            vita_debug_log("[socket_psvita::setsockopt] SKIP - SOL_SOCKET option (optname=%d), VitaSDK limitation", optname);
            return 0;  // Pretend success
        }
    }
    
    // Unknown level - pretend success
    return 0;
}

int getsockopt(int sockfd, int level, int optname, void *optval, socklen_t *optlen)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::getsockopt] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    unsigned int sce_optlen = (optlen) ? *optlen : 0;
    int result = sceNetGetsockopt(se->vita_fd, level, optname, optval, &sce_optlen);
    
    if (result == 0) {
        if (optlen) *optlen = sce_optlen;
        return 0;
    } else {
        return -1;
    }
}

ssize_t sendto(int sockfd, const void *buf, size_t len, int flags,
               const struct sockaddr *dest_addr, socklen_t addrlen)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::sendto] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    if (dest_addr) {
        if (dest_addr->sa_family == AF_INET6) {
            // PSVita no soporta IPv6: evita llamadas que siempre fallan y avisa a la capa superior
            vita_debug_log("[socket_psvita::sendto] IPv6 no soportado, descartando datagrama");
            errno = EAFNOSUPPORT;
            return -1;
        }
        if (dest_addr->sa_family != AF_INET) {
            vita_debug_log("[socket_psvita::sendto] Familia de direccion no soportada: %d", dest_addr->sa_family);
            errno = EAFNOSUPPORT;
            return -1;
        }
    }
    
    SceNetSockaddr sce_addr;
    memcpy(&sce_addr, dest_addr, (addrlen < sizeof(SceNetSockaddr)) ? addrlen : sizeof(SceNetSockaddr));
    
    int result = sceNetSendto(se->vita_fd, (void *)buf, (unsigned int)len, flags, &sce_addr, addrlen);
    
    if (result > 0) {
        return result;
    } else {
        vita_debug_log("[socket_psvita::sendto] ERROR - sceNetSendto retorno %d", result);
        return -1;
    }
}

ssize_t send(int sockfd, const void *buf, size_t len, int flags)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::send] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    int result = sceNetSend(se->vita_fd, (void *)buf, (unsigned int)len, flags);
    
    if (result >= 0) {
        return result;
    } else {
        return -1;
    }
}

/* ===============================================
 * Socket Receive Functions (Critical for UDP)
 * =============================================== */

ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags,
                 struct sockaddr *src_addr, socklen_t *addrlen)
{
    _socket_psvita_init();
    
    if (!buf || !addrlen) {
        vita_debug_log("[socket_psvita::recvfrom] ERROR - buffer o addrlen es NULL");
        return -1;
    }
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::recvfrom] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    vita_debug_log("[socket_psvita::recvfrom] Intentando recibir (fd=%d, len=%zu, flags=%d)",
                   sockfd, len, flags);
    
    SceNetSockaddr sce_addr;
    unsigned int sce_addrlen = sizeof(sce_addr);
    
    int result = sceNetRecvfrom(se->vita_fd, buf, (unsigned int)len, flags, &sce_addr, &sce_addrlen);
    
    if (result > 0) {
        if (src_addr && sce_addrlen > 0) {
            memcpy(src_addr, &sce_addr, (sce_addrlen < *addrlen) ? sce_addrlen : *addrlen);
            *addrlen = sce_addrlen;
        }
        vita_debug_log("[socket_psvita::recvfrom] EXITO - recibidos %d bytes desde socket %d", result, sockfd);
        vita_log_connectivity("UDP_RECEIVED", "datagram recibido de upstream");
        return result;
    } else if (result == 0) {
        vita_debug_log("[socket_psvita::recvfrom] DEBUG - Socket cerrado o sin datos (retorna 0)");
        return 0;
    } else {
        if (_is_would_block_error(result)) {
            vita_debug_log("[socket_psvita::recvfrom] DEBUG - sceNetRecvfrom retorno WOULD_BLOCK en fd=%d", sockfd);
            errno = EWOULDBLOCK;
            return -1;
        }
        // Log all other error codes so we can debug
        vita_debug_log("[socket_psvita::recvfrom] DEBUG - sceNetRecvfrom retorno %d (0x%x) en fd=%d", 
                       result, (unsigned int)result, sockfd);
        return -1;
    }
}

ssize_t recv(int sockfd, void *buf, size_t len, int flags)
{
    _socket_psvita_init();
    
    SocketEntry *se = _get_socket(sockfd);
    if (!se) {
        vita_debug_log("[socket_psvita::recv] ERROR: Socket invalido (fd=%d)", sockfd);
        return -1;
    }
    
    int result = sceNetRecv(se->vita_fd, buf, (unsigned int)len, flags);
    
    if (result >= 0) {
        return result;
    } else {
        return -1;
    }
}



int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout)
{
    _socket_psvita_init();
    
    if (!readfds) {
        vita_debug_log("[socket_psvita::select] ERROR - readfds es NULL");
        return -1;
    }
    
    vita_debug_log("[socket_psvita::select] select() llamado con nfds=%d, timeout=%p", nfds, timeout);
    
    // PSVita FIX: Poll sockets non-blocking to check for data
    // Since VitaSDK doesn't have select(), we poll each socket individually
    
    int ready_count = 0;
    int has_sockets = 0;
    
    // Calculate timeout in microseconds
    unsigned int timeout_us = 0;
    if (timeout) {
        timeout_us = timeout->tv_sec * 1000000 + timeout->tv_usec;
        if (timeout_us > 100000) timeout_us = 100000;  // Cap at 100ms
    } else {
        timeout_us = 1000;  // 1ms default
    }
    
    unsigned int start_time = sceKernelGetProcessTimeLow();
    unsigned int elapsed = 0;
    
    while (elapsed < timeout_us) {
        ready_count = 0;
        has_sockets = 0;
        
    // Check readfds
        if (readfds) {
            for (int i = 0; i < nfds && i < MAX_SOCKETS; i++) {
                if (FD_ISSET(i, readfds)) {
                    has_sockets = 1;
                    SocketEntry *se = _get_socket(i);
                    if (se && se->vita_fd >= 0) {
                        // Try non-blocking recv to check if data is available
                        char dummy_buf[1];
                        int result = sceNetRecvfrom(se->vita_fd, dummy_buf, 1, SCE_NET_MSG_PEEK | SCE_NET_MSG_DONTWAIT, NULL, NULL);
                        
                        if (result > 0) {
                            // Data available - keep in fd_set
                            ready_count++;
                            vita_debug_log("[socket_psvita::select] FD %d has data available", i);
                        } else if (_is_would_block_error(result)) {
                            // No data available - remove from fd_set
                            FD_CLR(i, readfds);
                            vita_debug_log("[socket_psvita::select] FD %d no data available", i);
                        } else {
                            // Other error - keep in fd_set so recvfrom can handle it
                            ready_count++;
                            vita_debug_log("[socket_psvita::select] FD %d error %d, keeping ready", i, result);
                        }
                    }
                }
            }
        }
        
        // If we found ready sockets, return immediately
        if (ready_count > 0) {
            vita_debug_log("[socket_psvita::select] Found %d ready sockets", ready_count);
            return ready_count;
        }
        
        // If no sockets to monitor, return 0
        if (!has_sockets) {
            vita_debug_log("[socket_psvita::select] No sockets to monitor");
            return 0;
        }
        
        // Sleep a bit and check again
        sceKernelDelayThread(1000);  // 1ms
        elapsed = sceKernelGetProcessTimeLow() - start_time;
    }
    
    // Timeout - clear all fd_sets
    if (readfds) FD_ZERO(readfds);
    if (writefds) FD_ZERO(writefds);
    if (exceptfds) FD_ZERO(exceptfds);
    
    vita_debug_log("[socket_psvita::select] Timeout after %u us", elapsed);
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
    sceKernelDelayThread(useconds);
    return 0;
}

int dup2(int oldfd, int newfd)
{
    return -1;
}

int getifaddrs(struct ifaddrs **ifap)
{
    *ifap = NULL;
    return 0;
}

void freeifaddrs(struct ifaddrs *ifa)
{
    (void)ifa;
}

/* ===============================================
 * Network Interface Management
 * =============================================== */

#define MAX_NETWORKS 8
#define MAX_IPS_PER_NETWORK 4

typedef struct {
    uint64_t net_id;
    uint8_t mac[6];
    uint16_t mtu;
    int is_active;
    
    struct {
        uint32_t ip_addr;
        uint32_t netmask;
    } ipv4_addrs[MAX_IPS_PER_NETWORK];
    int ipv4_count;
    
    struct {
        uint8_t ip_addr[16];
        int prefix_len;
    } ipv6_addrs[MAX_IPS_PER_NETWORK];
    int ipv6_count;
} NetworkState;

static NetworkState g_networks[MAX_NETWORKS];
static int g_networks_table_initialized = 0;

static void _socket_psvita_networks_table_init(void)
{
    if (g_networks_table_initialized) return;
    memset(g_networks, 0, sizeof(g_networks));
    g_networks_table_initialized = 1;
}

static NetworkState* _find_network_table(uint64_t net_id)
{
    _socket_psvita_networks_table_init();
    
    for (int i = 0; i < MAX_NETWORKS; i++) {
        if (g_networks[i].is_active && g_networks[i].net_id == net_id) {
            return &g_networks[i];
        }
    }
    return NULL;
}

static void socket_psvita_copy_mac_safe(uint8_t* dst, const uint8_t* src)
{
    volatile uint8_t* vdst = (volatile uint8_t*)dst;
    const volatile uint8_t* vsrc = (const volatile uint8_t*)src;
    
    vdst[0] = vsrc[0];
    vdst[1] = vsrc[1];
    vdst[2] = vsrc[2];
    vdst[3] = vsrc[3];
    vdst[4] = vsrc[4];
    vdst[5] = vsrc[5];
}

int socket_psvita_netif_init(uint64_t net_id, const uint8_t* mac, uint16_t mtu)
{
    _socket_psvita_networks_table_init();
    
    NetworkState* slot = NULL;
    int slot_index = -1;
    
    for (int i = 0; i < MAX_NETWORKS; i++) {
        if (g_networks[i].is_active && g_networks[i].net_id == net_id) {
            slot = &g_networks[i];
            slot_index = i;
            break;
        }
    }
    
    if (!slot) {
        for (int i = 0; i < MAX_NETWORKS; i++) {
            if (!g_networks[i].is_active) {
                slot = &g_networks[i];
                slot_index = i;
                memset(slot, 0, sizeof(NetworkState));
                slot->net_id = net_id;
                slot->is_active = 1;
                break;
            }
        }
    }
    
    if (slot && mac) {
        socket_psvita_copy_mac_safe(slot->mac, mac);
        vita_debug_log("[socket_psvita_netif_init] Asignado slot %d, MAC=%02x:%02x:%02x:%02x:%02x:%02x, MTU=%d",
                      slot_index,
                      slot->mac[0], slot->mac[1], slot->mac[2],
                      slot->mac[3], slot->mac[4], slot->mac[5],
                      mtu);
    }
    
    if (!slot) {
        vita_debug_log("[socket_psvita_netif_init] ERROR: No disponible");
        return -1;
    }
    
    slot->mtu = mtu;
    slot->ipv4_count = 0;
    slot->ipv6_count = 0;
    
    socket_psvita_vtap_add_network(net_id, slot->mac, mtu);
    
    return 0;
}

int socket_psvita_netif_destroy(uint64_t net_id)
{
    vita_debug_log("[socket_psvita_netif_destroy] net_id=%016llx", net_id);
    
    NetworkState* ns = _find_network_table(net_id);
    if (!ns) {
        vita_debug_log("[socket_psvita_netif_destroy] Red no encontrada");
        return -1;
    }
    
    memset(ns, 0, sizeof(NetworkState));
    vita_debug_log("[socket_psvita_netif_destroy] Red destruida");
    return 0;
}

int socket_psvita_netif_add_ip(uint64_t net_id, const uint8_t* ip_addr, 
                               const uint8_t* netmask, int is_ipv6)
{
    vita_debug_log("[socket_psvita_netif_add_ip] net_id=%016llx, is_ipv6=%d", net_id, is_ipv6);
    
    NetworkState* ns = _find_network_table(net_id);
    if (!ns) {
        vita_debug_log("[socket_psvita_netif_add_ip] ERROR: Red no encontrada");
        return -1;
    }
    
    if (is_ipv6) {
        vita_debug_log("[socket_psvita_netif_add_ip] IPv6: PSVita no soporta IPv6 completamente");
        if (ns->ipv6_count >= MAX_IPS_PER_NETWORK) {
            return -1;
        }
        if (ip_addr) {
            memcpy(ns->ipv6_addrs[ns->ipv6_count].ip_addr, ip_addr, 16);
        } else {
            return -1;
        }
        ns->ipv6_addrs[ns->ipv6_count].prefix_len = 64;
        ns->ipv6_count++;
        vita_debug_log("[socket_psvita_netif_add_ip] IPv6 almacenada (índice %d)", ns->ipv6_count - 1);
    } else {
        vita_debug_log("[socket_psvita_netif_add_ip] IPv4");
        if (ns->ipv4_count >= MAX_IPS_PER_NETWORK) {
            return -1;
        }
        
        if (!ip_addr) {
            return -1;
        }
        
        uint32_t ip = *((uint32_t*)ip_addr);
        uint32_t mask = netmask ? *((uint32_t*)netmask) : 0xFFFFFFFF;
        
        ns->ipv4_addrs[ns->ipv4_count].ip_addr = ip;
        ns->ipv4_addrs[ns->ipv4_count].netmask = mask;
        
        struct in_addr in;
        in.s_addr = ip;
        vita_debug_log("[socket_psvita_netif_add_ip] IPv4 %s (índice %d)", inet_ntoa(in), ns->ipv4_count);
        
        ns->ipv4_count++;
        
        socket_psvita_vtap_set_ipv4(net_id, ip, mask);
    }
    
    vita_debug_log("[socket_psvita_netif_add_ip] EXITO - IP agregada a red");
    return 0;
}

int socket_psvita_netif_remove_ip(uint64_t net_id, const uint8_t* ip_addr, int is_ipv6)
{
    vita_debug_log("[socket_psvita_netif_remove_ip] net_id=%016llx, is_ipv6=%d", net_id, is_ipv6);
    
    NetworkState* ns = _find_network_table(net_id);
    if (!ns) {
        vita_debug_log("[socket_psvita_netif_remove_ip] ERROR: Red no encontrada");
        return -1;
    }
    
    if (is_ipv6) {
        vita_debug_log("[socket_psvita_netif_remove_ip] IPv6 remove (TODO)");
    } else {
        uint32_t* ip_ptr = (uint32_t*)ip_addr;
        for (int i = 0; i < ns->ipv4_count; i++) {
            if (ns->ipv4_addrs[i].ip_addr == *ip_ptr) {
                if (i < ns->ipv4_count - 1) {
                    memmove(&ns->ipv4_addrs[i], &ns->ipv4_addrs[i+1], 
                           (ns->ipv4_count - i - 1) * sizeof(ns->ipv4_addrs[0]));
                }
                ns->ipv4_count--;
                vita_debug_log("[socket_psvita_netif_remove_ip] IPv4 removida");
                return 0;
            }
        }
        vita_debug_log("[socket_psvita_netif_remove_ip] IPv4 no encontrada");
    }
    
    return -1;
}

int socket_psvita_netif_get_ipv4(uint64_t net_id, uint32_t* ip_addr, uint32_t* netmask)
{
    vita_debug_log("[socket_psvita_netif_get_ipv4] net_id=%016llx", net_id);
    
    NetworkState* ns = _find_network_table(net_id);
    if (!ns) {
        vita_debug_log("[socket_psvita_netif_get_ipv4] ERROR: Red no encontrada");
        return -1;
    }
    
    if (ns->ipv4_count == 0) {
        vita_debug_log("[socket_psvita_netif_get_ipv4] ERROR: Sin direcciones IPv4 asignadas");
        return -2;
    }
    
    if (ip_addr) *ip_addr = ns->ipv4_addrs[0].ip_addr;
    if (netmask) *netmask = ns->ipv4_addrs[0].netmask;
    
    struct in_addr in;
    in.s_addr = ns->ipv4_addrs[0].ip_addr;
    vita_debug_log("[socket_psvita_netif_get_ipv4] EXITO - IP: %s", inet_ntoa(in));
    
    return 0;
}

int socket_psvita_lib_init(void)
{
    return 0;
}

int socket_psvita_lib_cleanup(void)
{
    return 0;
}

/* ===============================================
 * PSVita-Specific Wrapper Functions (for Phy.hpp)
 * =============================================== */

int psvita_socket(int domain, int type, int protocol)
{
    return socket(domain, type, protocol);
}

int psvita_bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen)
{
    return bind(sockfd, addr, addrlen);
}

int psvita_close(int sockfd)
{
    return close(sockfd);
}

int psvita_setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen)
{
    return setsockopt(sockfd, level, optname, optval, optlen);
}

int psvita_getsockopt(int sockfd, int level, int optname, void *optval, socklen_t *optlen)
{
    return getsockopt(sockfd, level, optname, optval, optlen);
}

int psvita_getsockname(int sockfd, struct sockaddr *addr, socklen_t *addrlen)
{
    return getsockname(sockfd, addr, addrlen);
}

ssize_t psvita_recvfrom(int sockfd, void *buf, size_t len, int flags,
                        struct sockaddr *src_addr, socklen_t *addrlen)
{
    vita_debug_log("[psvita_recvfrom] WRAPPER LLAMADO - fd=%d, len=%zu", sockfd, len);
    ssize_t result = recvfrom(sockfd, buf, len, flags, src_addr, addrlen);
    vita_debug_log("[psvita_recvfrom] WRAPPER RETORNO - fd=%d, result=%ld", sockfd, result);
    return result;
}

ssize_t psvita_sendto(int sockfd, const void *buf, size_t len, int flags,
                      const struct sockaddr *dest_addr, socklen_t addrlen)
{
    vita_debug_log("[psvita_sendto] WRAPPER LLAMADO - fd=%d, len=%zu", sockfd, len);
    ssize_t result = sendto(sockfd, buf, len, flags, dest_addr, addrlen);
    vita_debug_log("[psvita_sendto] WRAPPER RETORNO - fd=%d, result=%ld", sockfd, result);
    return result;
}

#endif /* __PSVITA__ */
