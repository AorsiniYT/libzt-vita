# socket_psvita - Complete Replacement for lwIP on PSVita

## Overview

`socket_psvita` is a complete replacement for lwIP on the PSVita platform. It provides:

- **Virtual Network Interface Management** - Manage ZeroTier networks without TAP/TUN
- **BSD Socket API** - Direct wrappers around VitaSDK socket functions
- **Zero lwIP Dependencies** - Completely independent from lwIP
- **Lightweight** - Minimal memory footprint suitable for PSVita

## Architecture

### Virtual Network Interfaces
- Stores network state (network ID, MAC, MTU, IP addresses)
- No actual interface creation - state only exists in application memory
- Supports both IPv4 and IPv6 address tracking
- Up to 8 concurrent networks

### Socket Layer
- Direct wrappers around VitaSDK socket functions (`sceNetSocket`, `sceNetBind`, etc.)
- Complete BSD socket compatibility
- Support for TCP, UDP, and other protocol families
- Non-blocking and blocking modes

## Integration with ZeroTierOne

### Network Interface Callbacks

When ZeroTierOne assigns an IP to a network:
```c
// NodeService::nodeVirtualNetworkConfigFunction()
#ifdef __PSVITA__
    socket_psvita_netif_init(net_id, nwc->mac, nwc->mtu);
#else
    // Normal VirtualTap creation
#endif
```

### Socket Operations

Applications communicate through PSVita's native socket API:
```c
int sock = socket_psvita_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
socket_psvita_connect(sock, ...);
socket_psvita_send(sock, data, len, 0);
```

## No lwIP Overhead

Unlike lwIP which:
- Requires a mailbox-based threading model
- Creates virtual TAP interfaces
- Runs a full TCP/IP stack even on PSVita
- Causes threading and memory issues

socket_psvita:
- Uses only VitaSDK socket functions
- No additional threads or synchronization primitives
- Direct kernel socket calls
- Clean integration with ZeroTierOne protocol

## API Reference

### Network Interface Functions
- `socket_psvita_netif_init()` - Initialize virtual network
- `socket_psvita_netif_destroy()` - Destroy virtual network
- `socket_psvita_netif_add_ip()` - Add IP address
- `socket_psvita_netif_remove_ip()` - Remove IP address
- `socket_psvita_netif_get()` - Get network state

### Socket Functions
- `socket_psvita_socket()` - Create socket
- `socket_psvita_bind()` - Bind socket
- `socket_psvita_listen()` - Listen for connections
- `socket_psvita_accept()` - Accept connection
- `socket_psvita_connect()` - Connect to remote
- `socket_psvita_send()` / `socket_psvita_recv()` - Data transfer
- `socket_psvita_sendto()` / `socket_psvita_recvfrom()` - Datagram operations
- `socket_psvita_close()` - Close socket
- `socket_psvita_setsockopt()` - Socket options

### Library Functions
- `socket_psvita_lib_init()` - Initialize library
- `socket_psvita_lib_cleanup()` - Cleanup library
- `socket_psvita_process_events()` - Process events

## Building

The library is automatically compiled when `VITASDK=TRUE` or `BUILD_PSVITA=TRUE`.

See `/third_party/libzt/CMakeLists.txt` for integration details.

## Status

- ✅ Virtual network interface management
- ✅ Socket proxy (TCP/UDP)
- ✅ VitaSDK integration
- ✅ Complete lwIP replacement for PSVita
- ⏳ Advanced features (DNS, multicast) - future

## Design Goals

1. **Zero lwIP** - No lwIP code execution on PSVita
2. **Minimal Memory** - Small state structures
3. **Direct VitaSDK** - Use native kernel functions
4. **ZeroTierOne Compatible** - Drop-in replacement for VirtualTap
5. **Robust** - Handle edge cases and errors gracefully
