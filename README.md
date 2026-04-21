# NAS Client MVP

Windows-first, cross-platform-ready NAS client skeleton implemented in C++17.

## Implemented

- Protocol abstraction layer for `smb`, `nfs`, `sftp`, `webdav`
- Unified connection manager
- Protocol backend order:
  - `SFTP` -> `libcurl` backend
  - `WebDAV` -> `libcurl` backend
  - `SMB` -> `libdsm` backend (`connect` / `ls` / `upload` / `download` + mkdir/rename/rm)
  - `NFS` -> `libnfs` backend (`connect` / `ls` / `upload` / `download` + mkdir/rename/rm)
- Core file operations:
  - list directory
  - upload/download
  - mkdir
  - rename
  - copy/move
  - delete
- Connection profile persistence (`data/connections.db`)
- Encrypted credential storage (Windows DPAPI; non-Windows fallback XOR obfuscation)
- Operation log persistence (`data/operation.log`)
- CLI entry point for quick validation

## Build

```bash
cmake -S . -B build
cmake --build build
```

The build auto-detects optional protocol dependencies:
- `libcurl` -> enables SFTP/WebDAV runtime backend
- `libdsm` (+ `libtasn1`, `libiconv`) -> enables SMB runtime backend
- `libnfs` -> enables NFS runtime backend

If a dependency is missing, the binary still builds and reports clear runtime errors for that protocol backend.

## Windows (MSYS2 Quick Setup)

```powershell
# 1) 下载并解压 MSYS2 基础环境（镜像）
Invoke-WebRequest -Uri "https://mirrors.tuna.tsinghua.edu.cn/msys2/distrib/x86_64/msys2-base-x86_64-20260322.tar.xz" -OutFile "$env:TEMP\msys2-base.tar.xz"
tar -xf "$env:TEMP\msys2-base.tar.xz" -C "C:\"

# 2) 初始化并安装协议依赖与编译工具链
& "C:\msys64\usr\bin\bash.exe" -lc "pacman -Sy --noconfirm"
& "C:\msys64\usr\bin\bash.exe" -lc "pacman -S --noconfirm --needed mingw-w64-x86_64-curl mingw-w64-x86_64-pkgconf mingw-w64-x86_64-libnfs mingw-w64-x86_64-libdsm mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja"

# 3) 使用 MinGW 工具链编译（可链接 MSYS2 安装的依赖库）
$env:PATH="C:\msys64\mingw64\bin;C:\msys64\usr\bin;$env:PATH"
cmake -S . -B build-mingw -G Ninja
cmake --build build-mingw
```

## Run

```bash
./build/nas_client
```

## CLI Commands

- `connect <protocol> <host> <port> <username> <password> <remote_root>`
- `save-profile <name> <protocol> <host> <port> <username> <password> <remote_root> <save_password:0|1>`
- `list-profiles`
- `connect-profile <name>`
- `ls [remote_dir]`
- `upload <local_file> <remote_file>`
- `download <remote_file> <local_file>`
- `mkdir <remote_dir>`
- `rename <old_remote> <new_remote>`
- `copy <src_remote> <dst_remote>`
- `move <src_remote> <dst_remote>`
- `rm <remote_path>`

## Notes

- For SFTP/WebDAV, `host` + `port` are used to build remote URL.
- **SMB (`remote_root`)**: first path segment is the **share name**; optional remainder is a folder prefix inside that share. Examples: `homes`, `public/documents` (share `public`, base folder `documents`).
- **NFS (`remote_root`)**: NFS **export path** as shown in `showmount -e` (must start with `/`, e.g. `/volume1/video`). After mount, CLI paths are POSIX paths on that export (`/`, `/subdir/file.txt`).
- **SMB NetBIOS name**: derived from `host` (substring before the first `.`). If login fails, try using the NAS NetBIOS name as the hostname part or ensure DNS resolves to the correct server.

## Next Steps

- Add GUI layer (Windows first, then Linux/macOS/mobile).

## Data Files

- Connection profiles: `data/connections.db`
- Operation logs: `data/operation.log`

