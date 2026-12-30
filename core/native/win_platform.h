#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Registry (HKCU) helpers — return 0 on success, negative Win32 error code on failure.
int32_t vpn_reg_query_dword(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t *out_val,
    uint32_t *out_exists
);

int32_t vpn_reg_query_sz(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len,
    uint32_t *out_type,
    uint32_t *out_exists
);

int32_t vpn_reg_set_dword(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t val
);

int32_t vpn_reg_set_sz(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t reg_type,
    const uint8_t *val, uint64_t val_len
);

int32_t vpn_reg_delete_value(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len
);

// Notify Windows (WinINet) that Internet Settings changed.
int32_t vpn_notify_proxy_change(void);

// Perform an HTTP/HTTPS GET through an explicit local HTTP proxy using Windows WinHTTP (OS Schannel TLS).
// Returns 0 on success, negative error code on failure.
int32_t vpn_winhttp_get_via_proxy(
    const uint8_t *proxy_hp, uint64_t proxy_hp_len,
    const uint8_t *url, uint64_t url_len,
    const uint8_t *user_agent, uint64_t user_agent_len,
    uint32_t timeout_ms,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len,
    uint32_t *out_status
);

// Read local wall-clock time (hour 0..23, minute 0..59, second 0..59).
void vpn_local_hms(uint32_t *out_h, uint32_t *out_m, uint32_t *out_s);

// Read local wall-clock date and time.
void vpn_local_datetime(
    uint32_t *out_y, uint32_t *out_mo, uint32_t *out_d,
    uint32_t *out_h, uint32_t *out_mi, uint32_t *out_s
);

// Open a folder in Windows Explorer via ShellExecuteW. Returns 0 on success, -1 on failure.
int32_t vpn_open_folder(const uint8_t *path_utf8, uint64_t path_len);

// Convert a UTF-8 hostname to ASCII Punycode via Windows normaliz.dll (IdnToAscii).
int32_t vpn_idn_to_ascii(
    const uint8_t *in_utf8, uint64_t in_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len
);

// Write raw bytes directly to STD_OUTPUT_HANDLE via WriteFile (safe under /SUBSYSTEM:WINDOWS).
int32_t vpn_write_stdout_raw(const uint8_t *buf, uint64_t len);

// Lock a top-level window owned by the current process matching title_utf8 to non-resizable (removes WS_THICKFRAME | WS_MAXIMIZEBOX).
int32_t vpn_lock_window_fixed(const uint8_t *title_utf8, uint64_t title_len);

#ifdef __cplusplus
}
#endif
