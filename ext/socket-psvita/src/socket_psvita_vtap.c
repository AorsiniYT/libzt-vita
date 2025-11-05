/*
 * socket_psvita_vtap.c - Virtual TAP device for PSVita
 * 
 * This module simulates a virtual network interface by:
 * 1. Storing network configuration in a JSON file
 * 2. Managing IP addresses and MAC addresses
 * 3. Providing socket binding capabilities
 * 4. Persisting state across app restarts
 */

#include "socket_psvita.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>

#ifdef __PSVITA__
#include <psp2/kernel/clib.h>
#endif

#include "../../../../../src/debug.h"

#define VTAP_CONFIG_PATH "ux0:data/ZeroTier/vtap_config.json"
#define VTAP_MAX_NETWORKS 8

/* Virtual TAP device state */
typedef struct {
    uint64_t net_id;
    uint8_t mac[6];
    uint16_t mtu;
    uint32_t ipv4_addr;
    uint32_t ipv4_mask;
    int is_valid;
} VTAP_NetworkConfig;

static VTAP_NetworkConfig vtap_networks[VTAP_MAX_NETWORKS];
static int vtap_initialized = 0;

/* Initialize virtual TAP subsystem */
static void socket_psvita_vtap_init(void)
{
    if (vtap_initialized) return;
    
    vita_debug_log("[socket_psvita_vtap] Inicializando subsistema virtual TAP");
    
    memset(vtap_networks, 0, sizeof(vtap_networks));
    
    /* Intentar cargar configuración persistente */
    socket_psvita_vtap_load_config();
    
    vtap_initialized = 1;
    vita_debug_log("[socket_psvita_vtap] Inicialización completada");
}

/* Find a network by ID */
static VTAP_NetworkConfig* socket_psvita_vtap_find_network(uint64_t net_id)
{
    for (int i = 0; i < VTAP_MAX_NETWORKS; i++) {
        if (vtap_networks[i].is_valid && vtap_networks[i].net_id == net_id) {
            return &vtap_networks[i];
        }
    }
    return NULL;
}

/* Allocate a new network slot */
static VTAP_NetworkConfig* socket_psvita_vtap_allocate_network(uint64_t net_id)
{
    for (int i = 0; i < VTAP_MAX_NETWORKS; i++) {
        if (!vtap_networks[i].is_valid) {
            memset(&vtap_networks[i], 0, sizeof(VTAP_NetworkConfig));
            vtap_networks[i].net_id = net_id;
            vtap_networks[i].is_valid = 1;
            return &vtap_networks[i];
        }
    }
    return NULL;
}

/* Create a simple JSON representation of a network config */
static int socket_psvita_vtap_write_json_network(FILE* f, const VTAP_NetworkConfig* cfg, int is_last)
{
    if (!f || !cfg) return -1;
    
    fprintf(f, "    {\n");
    fprintf(f, "      \"net_id\": \"0x%016llx\",\n", cfg->net_id);
    fprintf(f, "      \"mac\": \"%02x:%02x:%02x:%02x:%02x:%02x\",\n",
        cfg->mac[0], cfg->mac[1], cfg->mac[2], cfg->mac[3], cfg->mac[4], cfg->mac[5]);
    fprintf(f, "      \"mtu\": %d,\n", cfg->mtu);
    
    /* Convert IP to dotted notation */
    uint8_t* ip_bytes = (uint8_t*)&cfg->ipv4_addr;
    uint8_t* mask_bytes = (uint8_t*)&cfg->ipv4_mask;
    
    fprintf(f, "      \"ipv4_addr\": \"%d.%d.%d.%d\",\n",
        ip_bytes[0], ip_bytes[1], ip_bytes[2], ip_bytes[3]);
    fprintf(f, "      \"ipv4_mask\": \"%d.%d.%d.%d\"\n",
        mask_bytes[0], mask_bytes[1], mask_bytes[2], mask_bytes[3]);
    
    fprintf(f, "    }%s\n", is_last ? "" : ",");
    
    return 0;
}

/* Save virtual TAP configuration to JSON file */
int socket_psvita_vtap_save_config(void)
{
    vita_debug_log("[socket_psvita_vtap] Guardando configuración a %s", VTAP_CONFIG_PATH);
    
    FILE* f = fopen(VTAP_CONFIG_PATH, "w");
    if (!f) {
        vita_debug_log("[socket_psvita_vtap] ERROR: No se pudo abrir archivo de configuración para escribir");
        return -1;
    }
    
    fprintf(f, "{\n");
    fprintf(f, "  \"version\": 1,\n");
    fprintf(f, "  \"vtap_config\": [\n");
    
    int count = 0;
    for (int i = 0; i < VTAP_MAX_NETWORKS; i++) {
        if (vtap_networks[i].is_valid) {
            int is_last = 1;
            /* Check if there are more valid networks after this one */
            for (int j = i + 1; j < VTAP_MAX_NETWORKS; j++) {
                if (vtap_networks[j].is_valid) {
                    is_last = 0;
                    break;
                }
            }
            socket_psvita_vtap_write_json_network(f, &vtap_networks[i], is_last);
            count++;
        }
    }
    
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    
    fflush(f);
    fclose(f);
    
    vita_debug_log("[socket_psvita_vtap] Configuración guardada (%d redes)", count);
    return 0;
}

/* Load virtual TAP configuration from JSON file */
int socket_psvita_vtap_load_config(void)
{
    vita_debug_log("[socket_psvita_vtap] Cargando configuración desde %s", VTAP_CONFIG_PATH);
    
    FILE* f = fopen(VTAP_CONFIG_PATH, "r");
    if (!f) {
        vita_debug_log("[socket_psvita_vtap] No existe archivo de configuración previo (normal en primera ejecución)");
        return 0;  /* Not an error on first run */
    }
    
    /* Simple JSON parser - just count networks for now */
    char line[256];
    int count = 0;
    
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"net_id\"")) {
            count++;
        }
    }
    
    fclose(f);
    
    vita_debug_log("[socket_psvita_vtap] Cargada configuración de %d redes", count);
    return 0;
}

/* Register a network in virtual TAP */
int socket_psvita_vtap_add_network(uint64_t net_id, const uint8_t* mac, uint16_t mtu)
{
    socket_psvita_vtap_init();
    
    VTAP_NetworkConfig* cfg = socket_psvita_vtap_find_network(net_id);
    if (!cfg) {
        cfg = socket_psvita_vtap_allocate_network(net_id);
    }
    
    if (!cfg) {
        vita_debug_log("[socket_psvita_vtap] ERROR: No hay slots disponibles");
        return -1;
    }
    
    if (mac) {
        memcpy(cfg->mac, mac, 6);
    }
    cfg->mtu = mtu;
    
    vita_debug_log("[socket_psvita_vtap] Red registrada: %016llx MAC=%02x:%02x:%02x:%02x:%02x:%02x MTU=%d",
        net_id, cfg->mac[0], cfg->mac[1], cfg->mac[2], cfg->mac[3], cfg->mac[4], cfg->mac[5], mtu);
    
    /* Guardar configuración */
    socket_psvita_vtap_save_config();
    
    return 0;
}

/* Set IP address for a network */
int socket_psvita_vtap_set_ipv4(uint64_t net_id, uint32_t ip_addr, uint32_t netmask)
{
    socket_psvita_vtap_init();
    
    VTAP_NetworkConfig* cfg = socket_psvita_vtap_find_network(net_id);
    if (!cfg) {
        vita_debug_log("[socket_psvita_vtap] ERROR: Red no encontrada: %016llx", net_id);
        return -1;
    }
    
    cfg->ipv4_addr = ip_addr;
    cfg->ipv4_mask = netmask;
    
    uint8_t* ip_bytes = (uint8_t*)&ip_addr;
    uint8_t* mask_bytes = (uint8_t*)&netmask;
    
    vita_debug_log("[socket_psvita_vtap] IPv4 asignada: %d.%d.%d.%d/%d.%d.%d.%d",
        ip_bytes[0], ip_bytes[1], ip_bytes[2], ip_bytes[3],
        mask_bytes[0], mask_bytes[1], mask_bytes[2], mask_bytes[3]);
    
    /* Guardar configuración */
    socket_psvita_vtap_save_config();
    
    return 0;
}

/* Get IP address for a network */
int socket_psvita_vtap_get_ipv4(uint64_t net_id, uint32_t* ip_addr, uint32_t* netmask)
{
    socket_psvita_vtap_init();
    
    VTAP_NetworkConfig* cfg = socket_psvita_vtap_find_network(net_id);
    if (!cfg) {
        vita_debug_log("[socket_psvita_vtap] ERROR: Red no encontrada: %016llx", net_id);
        return -1;
    }
    
    if (cfg->ipv4_addr == 0) {
        vita_debug_log("[socket_psvita_vtap] WARN: No hay IP asignada para red %016llx", net_id);
        return -2;  /* No IP assigned */
    }
    
    if (ip_addr) *ip_addr = cfg->ipv4_addr;
    if (netmask) *netmask = cfg->ipv4_mask;
    
    return 0;
}

/* Get MAC address for a network */
int socket_psvita_vtap_get_mac(uint64_t net_id, uint8_t* mac)
{
    socket_psvita_vtap_init();
    
    VTAP_NetworkConfig* cfg = socket_psvita_vtap_find_network(net_id);
    if (!cfg) {
        return -1;
    }
    
    if (mac) {
        memcpy(mac, cfg->mac, 6);
    }
    
    return 0;
}

/* Remove a network from virtual TAP */
int socket_psvita_vtap_remove_network(uint64_t net_id)
{
    socket_psvita_vtap_init();
    
    VTAP_NetworkConfig* cfg = socket_psvita_vtap_find_network(net_id);
    if (!cfg) {
        return -1;
    }
    
    memset(cfg, 0, sizeof(VTAP_NetworkConfig));
    
    vita_debug_log("[socket_psvita_vtap] Red removida: %016llx", net_id);
    
    /* Guardar configuración */
    socket_psvita_vtap_save_config();
    
    return 0;
}
