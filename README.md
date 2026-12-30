# Minimal SSH VPN Client (Blood Native Rewrite)

Native Windows desktop rewrite of `ssh-vpn-client` in the **Blood** programming language (`v0.0.26`), compiled to native `x86_64-pc-windows-msvc` executables with **zero third-party runtime DLLs** and **zero Python dependency**.

## Deliverables (`dist/`)

- **`ssh-vpn.exe`** — Native Windows GUI (`/SUBSYSTEM:WINDOWS`, Direct3D 12 + DirectWrite + Win32 via Blood `pkg/ui`, zero console window on launch). Supports `--minimized` / `--tray`, native Windows system tray icon & context menu, close-to-tray while running, single-instance guard, and acts as its own OpenSSH askpass helper (`SSH_VPN_ASKPASS_MODE=1`, preferring DPAPI-encrypted `SSH_VPN_PASS_DPAPI`).
- **`ssh-vpn-cli.exe`** — Native Windows console CLI sharing the exact same `core` Blood library (`--cli`, `--no-proxy`, `--verbose`, `--verify-host-key`, `--restore-proxy`, `--version`, `--help`).
- **`config.json`** — Runtime configuration file (100% compatible with the Python client schema; no credentials are hardcoded in source code).

## Architecture

- **`core/`** — Pure Blood engine:
  - `config.blood` — `@derive(std.Json)` schema (with `minimize_to_tray`, `verify_host_key`, and `language`), input & argument-injection hardening, DPAPI-encrypted `load_config_secure` / `save_config_secure` with atomic writes & owner-only ACLs.
  - `usage.blood` — Lock-free `TrafficCounters`, per-config `UsageStore` (`usage.json`, keyed by `user@host:port`, zero secrets), server quota re-anchoring without drift, and `format_bytes` / `format_rate` / `format_percent_tenths` helpers.
  - `ports.blood` — `SO_EXCLUSIVEADDRUSE` bind probing and `+100` fallback port selection.
  - `banner.blood` — Persian quota banner parser (`روزهای مانده`, `حجم مصرف`, `حجم کل`) with numeric ASCII/Persian digit & unit byte parsing, host-key warning filter, `channel N: open failed:` filter, auth failure & host-key mismatch detectors.
  - `proxy_mgr.blood` — `HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings` atomic backup/restore/dirty-recovery manager with 100% `proxy_backup.json` parity (wrapped behind testable `WinRegistry` service).
  - `socks5.blood` — RFC 1928 SOCKS5 encoder/decoder with remote DNS (`ATYP=0x03`) and Windows `IdnToAscii` Punycode encoding.
  - `http_parse.blood` — `CONNECT` + plain HTTP request parser, strict method/version/control-char validation, header rewriting (`Proxy-*` stripped, `Connection: close`), loopback bypass, non-routable probe filter (`.local`, `.lan`, `wpad`, etc.).
  - `http_proxy.blood` — Non-blocking `std.sys.Poll` (`WSAPoll`) bidirectional HTTP→SOCKS5 proxy reactor with optional metered raw SOCKS5 passthrough listener (`run_proxy_reactor_metered`), exact TX/RX byte accounting (excluding loopback bypass), loopback SSRF/self-loop block (`403 Forbidden`), bounded concurrency (`256` slots with slot reuse), backpressure, and 5s half-close drain inside structured `scope` + `fork`.
  - `tunnel.blood` — Hardened OpenSSH (`C:\Windows\System32\OpenSSH\ssh.exe` checked first) supervisor over `std.sys.spawn_io` (`IoChild`), `-F NUL`, `ForwardAgent=no`, `ForwardX11=no`, `PermitLocalCommand=no`, `--` delimiter, optional TOFU `known_hosts`, DPAPI-encrypted askpass env (`SSH_VPN_PASS_DPAPI`), Job Object auto-kill on parent exit/crash, incremental IOCP stderr streaming, host-key mismatch halt, and exponential backoff reconnect (`3s..30s`).
  - `update.blood` — GitHub Releases SemVer update checker with proxy-first + direct fallback and strict repository URL validation.
  - `ip_check.blood` — External IP checker through local proxy across `ipwho.is`, `api.ipify.org`, and `ip-api.com` using Windows WinHTTP (OS Schannel TLS, TLS 1.2/1.3, bare `host:port` proxy format, per-endpoint diagnostics).
  - `logger.blood` — Persistent thread-safe session logger writing dated logs to `<app_dir>\logs\vpn-YYYY-MM-DD_HH-MM-SS-{gui,cli}.log` with automatic retention pruning, control-char scrubbing, owner-only ACL hardening, and active secret redaction.
  - `native/win_platform.c` + `native/win_inet.c` — Minimal stateless Win32 C shim linking **only** built-in Windows OS libraries (`advapi32`, `crypt32`, `wininet`, `winhttp`, `normaliz`, `kernel32`, `user32`, `shell32`) for Registry, WinHTTP, DPAPI, owner-only ACLs, clipboard, single-instance guard, and `Shell_NotifyIconW` system tray. `native/win_inet.c` isolates WinINet proxy refresh so `<wininet.h>` never collides with `<winhttp.h>`'s `INTERNET_SCHEME_HTTPS`.
- **`gui/`** — Native Blood desktop interface (`pkg/ui` + `pkg/ui/app`, `476×740`) with unified `36pt` titlebar (`gui/native/gui_chrome.c` + `blood_win_set_titlebar`), dedicated **Check for Updates** button (`↓`) with bilingual Update Available banner, smaller-hyphen vector **Minimize-to-Tray** button flush left of Windows' native Minimize button, **EN | فا** segmented language toggle, pure-Blood Persian contextual reshaper + visual bidi (`persian.blood`) and bilingual strings (`i18n.blood`), pixel-centered buttons (`draw_btn`), real-time speed/session/per-config usage card with threshold-colored progress bar, inline validation banner, keyboard shortcuts (`Ctrl+Enter`, `Ctrl+M`, `Ctrl+T`, `Ctrl+L`), color-coded activity log toolbar (`Copy` / `Clear` / `Folder`), and headless `ui.FakeShell` tests.
- **`cli/`** — Thin console CLI sharing `core`, with `std.sys.Signals.Live` (`SIGINT`/`SIGTERM`) clean shutdown and `--verify-host-key` support.

## Installation

Download the latest release from [GitHub Releases](https://github.com/AllEyEsOnMe9977/ssh-vpn-blood/releases):

- **`Minimal-SSH-VPN-Setup-v<version>-x64.exe`** — Blood-themed dark-slate Windows installer (Inno Setup 6):
  - **Per-user zero-UAC install** (`%LOCALAPPDATA%\Programs\Minimal SSH VPN`) so `config.json` and `logs\` stay writable and private.
  - **Component selection**: Desktop GUI (required) + Console CLI (`ssh-vpn-cli.exe`, optional).
  - **Optional tasks**: Desktop shortcut, add install folder to user `PATH`, launch on Windows startup.
  - **Robust lifecycle**: checks for Windows OpenSSH Client, warns on downgrades, verifies destination writability, gracefully closes running instances before updating, preserves `config.json` and `logs\` on upgrade, restores Windows system proxy on uninstall *only* if `proxy_backup.json` exists, and asks before deleting user data (or pass `/PURGE`).
- **`Minimal-SSH-VPN-v<version>-win-x64-portable.zip`** — Standalone portable bundle (`ssh-vpn.exe`, `ssh-vpn-cli.exe`, `README.md`, `VERSION`).
- **`SHA256SUMS.txt`** — SHA-256 checksums for all release artifacts.

## Versioning & Releases

Application version follows SemVer (`X.Y.Z`) with a single source of truth in [`VERSION`](VERSION), synchronized across `core/version.blood`, `core/package.blood`, `gui/package.blood`, and `cli/package.blood` by `scripts/release.ps1`:

```powershell
# Build, verify, and package using current VERSION
.\scripts\release.ps1

# Bump version across all manifests, build, test, and package
.\scripts\release.ps1 -Version 1.1.0
```

## Usage

### GUI
Double-click `ssh-vpn.exe` (no console window, no `.vbs` wrapper needed), or run `ssh-vpn.exe --minimized` to start directly in the Windows system tray.

### CLI
```powershell
ssh-vpn-cli.exe                  # Connect & enable Windows system proxy
ssh-vpn-cli.exe --no-proxy       # Local SOCKS5/HTTP proxy only (do not touch system proxy)
ssh-vpn-cli.exe --verbose        # Include routine per-channel OpenSSH stderr messages
ssh-vpn-cli.exe --verify-host-key # Enable TOFU SSH host-key verification (known_hosts)
ssh-vpn-cli.exe --restore-proxy  # Restore proxy settings from proxy_backup.json (or disable)
ssh-vpn-cli.exe --version        # Print application name and SemVer version
```

## Build & Test

Dot-source `build-env.ps1` (configures Blood `v0.0.26`, LLVM `21.1.8`, and `xwin` MSVC/Windows SDK sysroot):

```powershell
. .\build-env.ps1
blood check
blood test
blood lint
blood build gui.main -o dist\ssh-vpn.exe
blood build cli.main -o dist\ssh-vpn-cli.exe
```

## Runtime Dependencies

Zero third-party DLLs, zero Python, zero MinGW. Requires only standard Windows 10/11 OS components including built-in OpenSSH (`C:\Windows\System32\OpenSSH\ssh.exe`).
