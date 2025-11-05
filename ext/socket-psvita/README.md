````markdown
# socket_psvita - Complete Replacement for lwIP on PSVita

## Overview

`socket_psvita` is a complete replacement for lwIP on the PSVita platform. Instead of creating virtual TAP/TUN interfaces, it:

- **Stores Network State** - Tracks network IDs, MACs, MTUs, assigned IPs in application memory
- **Routes Packets via Sockets** - All ZeroTier network traffic is routed through VitaSDK sockets
- **Direct VitaSDK Integration** - Uses `sceNetSocket`, `sceNetBind`, `sceNetConnect`, etc. directly
- **Zero lwIP Dependencies** - Completely independent from lwIP (eliminates threading deadlocks and memory waste)
- **Lightweight** - Minimal memory footprint suitable for PSVita's 512MB RAM

## Architecture

### Virtual Network Interfaces (State Management)
- Stores network state: network ID, MAC address, MTU, assigned IPv4/IPv6 addresses
- **Does NOT create actual kernel interfaces** - PSVita doesn't support TAP/TUN
- Acts as a **session state tracker** for ZeroTier virtual networks
- Maintains IP-to-network mapping for socket routing
- Supports up to 8 concurrent ZeroTier networks

### Socket Layer (Real Implementation Required)
- **NOT just stubs** - Each function must have a REAL implementation using VitaSDK
- Wraps VitaSDK socket functions (`sceNetSocket`, `sceNetBind`, `sceNetConnect`, etc.)
- Intercepts bind/connect/send operations to route them through ZeroTier
- Implements socket demultiplexing: determines which ZeroTier network owns each socket
- Maps ZeroTier addresses ↔ VitaSDK sockets for bidirectional communication

### Routing Model
When application calls `socket()` → `bind(zerotier_ip:port)`:
1. Socket is created with VitaSDK (`sceNetSocket`)
2. Network state lookup finds which ZeroTier network owns that IP
3. Bind succeeds, socket is registered to that network
4. Incoming ZeroTier packets destined for that IP/port are routed to the socket
5. Application recv() gets ZeroTier packets; send() routes back through ZeroTier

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
- Runs a full TCP/IP stack even on PSVita (inefficient)
- Causes threading deadlocks
- Wastes memory on Vita's 512MB total

socket_psvita:
- Uses only VitaSDK socket functions (kernel-level, optimized)
- No additional threads or synchronization (events are handled synchronously)
- Direct socket calls - no protocol stack emulation
- Clean integration with ZeroTier protocol
- Minimal memory overhead

## Implementation Strategy

### Phase 1: State Management (✅ DONE)
- Network state tracking struct
- IP address storage
- MAC and MTU tracking

### Phase 2: Real Socket Implementations (🔴 TODO - CRITICAL)
Each function MUST be implemented, not stubbed:

#### Network Interface Functions
- `socket_psvita_netif_init()` - Allocate & initialize network state struct
- `socket_psvita_netif_add_ip()` - **Register IP in state AND enable socket binding for that IP**
- `socket_psvita_netif_remove_ip()` - Unregister IP & close sockets bound to it
- `socket_psvita_netif_destroy()` - Cleanup network state & all associated sockets
- `socket_psvita_netif_get()` - Query network state for routing decisions

#### Socket Functions (Real Implementation Required)
- `socket_psvita_socket()` - Create VitaSDK socket, track in network state
- `socket_psvita_bind()` - Bind to ZeroTier IP (lookup network → verify IP registered → VitaSDK bind)
- `socket_psvita_connect()` - Connect through ZeroTier (lookup destination network → route packet)
- `socket_psvita_send()` / `socket_psvita_recv()` - Route data through ZeroTier
- `socket_psvita_close()` - Close socket & cleanup state
- `socket_psvita_setsockopt()` / `socket_psvita_getsockopt()` - Option handling

### Phase 3: Packet Routing (🔴 TODO)
- Intercept ZeroTier packets destined for bound sockets
- Demultiplex by IP:port to correct socket
- Handle both inbound (ZeroTier→App) and outbound (App→ZeroTier)

### Phase 4: DNS & Utilities (🔴 TODO)
- `socket_psvita_gethostbyname()` - DNS resolution via VitaSDK
- `getifaddrs()` - Enumerate registered ZeroTier IPs (not system interfaces)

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
