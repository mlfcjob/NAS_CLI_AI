# NAS Client MVP

Windows-first, cross-platform-ready NAS client skeleton implemented in C++17.

## Implemented

- Protocol abstraction layer for `smb`, `nfs`, `sftp`, `webdav`
- Unified connection manager
- Core file operations:
  - list directory
  - upload/download
  - mkdir
  - rename
  - copy/move
  - delete
- CLI entry point for quick validation

## Notes

This MVP uses a local filesystem mapped adapter for all protocols. It is designed to validate architecture and command flow first, and can be replaced by real protocol adapters later.

For now, `remote_root` is a local folder path that simulates a remote mount point.

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Run

```bash
./build/nas_client
```

### Example Session

```text
connect smb 127.0.0.1 445 demo demo E:/tmp/nas_root
ls /
mkdir /docs
upload E:/tmp/local.txt /docs/local.txt
download /docs/local.txt E:/tmp/downloaded.txt
```

## Next Steps

- Replace local mapped adapter with real protocol adapters:
  - SMB: libsmb2
  - NFS: libnfs
  - SFTP: libssh2 or libcurl+sftp
  - WebDAV: libcurl
- Add GUI layer (Windows first, then Linux/macOS/mobile)
- Add encrypted credential storage and operation log persistence
