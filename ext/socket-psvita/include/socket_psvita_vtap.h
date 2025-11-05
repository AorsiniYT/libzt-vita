/*
 * socket_psvita_vtap.h - Virtual TAP device header for PSVita
 * 
 * Declares functions for managing virtual network interfaces on PSVita
 */

#ifndef SOCKET_PSVITA_VTAP_H
#define SOCKET_PSVITA_VTAP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Save virtual TAP configuration to persistent storage (JSON file)
 */
int socket_psvita_vtap_save_config(void);

/**
 * Load virtual TAP configuration from persistent storage
 */
int socket_psvita_vtap_load_config(void);

/**
 * Register a network in the virtual TAP device
 * @param net_id - ZeroTier network ID
 * @param mac - MAC address (6 bytes)
 * @param mtu - Maximum Transmission Unit
 * @return 0 on success, -1 on error
 */
int socket_psvita_vtap_add_network(uint64_t net_id, const uint8_t* mac, uint16_t mtu);

/**
 * Set IPv4 address for a network
 * @param net_id - ZeroTier network ID
 * @param ip_addr - IPv4 address (network byte order)
 * @param netmask - Netmask (network byte order)
 * @return 0 on success, negative on error
 */
int socket_psvita_vtap_set_ipv4(uint64_t net_id, uint32_t ip_addr, uint32_t netmask);

/**
 * Get IPv4 address for a network
 * @param net_id - ZeroTier network ID
 * @param ip_addr - Output: IPv4 address
 * @param netmask - Output: Netmask
 * @return 0 on success, -1 if not found, -2 if no IP assigned
 */
int socket_psvita_vtap_get_ipv4(uint64_t net_id, uint32_t* ip_addr, uint32_t* netmask);

/**
 * Get MAC address for a network
 * @param net_id - ZeroTier network ID
 * @param mac - Output: MAC address (6 bytes)
 * @return 0 on success, -1 on error
 */
int socket_psvita_vtap_get_mac(uint64_t net_id, uint8_t* mac);

/**
 * Remove a network from the virtual TAP device
 * @param net_id - ZeroTier network ID
 * @return 0 on success, -1 on error
 */
int socket_psvita_vtap_remove_network(uint64_t net_id);

#ifdef __cplusplus
}
#endif

#endif /* SOCKET_PSVITA_VTAP_H */
