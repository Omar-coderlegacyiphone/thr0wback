# Thr0wback

Run an old iOS userland (iOS 3.1.3 or iOS 2.2.1) on a jailbroken iPhone 4 (iPhone3,1) on iOS 4.1.

It's a warm switch: iOS 4's kernel and launchd stay in charge. The old iOS's programs run inside a
chroot. Nothing in the bootchain, the kernel or the baseband is changed.

Install it from the Cydia repo: https://omar-coderlegacyiphone.github.io/Cydia-repo/

## Status

- iOS 3.1.3: boots to its SpringBoard.
- iOS 2.2.1: work in progress. SpringBoard starts, the screen isn't drawn yet.

## Folders

- `tools/` – the command-line tools (Theos project):
  - `ios3_boot.c` – installs, starts and reports on the old iOS (`ios3_boot go`, `go2`, `web`).
  - `sbhelper.c` – the helper loaded into the old SpringBoard (IOKit converter, screen, notes).
  - `ios3_disk.c`, `ios2_disk.c`, `decrypt_rootfs.c`, `unpack_ios3.c` – disk and install steps.
  - `pid1shim.c`, `pidtest.c`, `gpuprobe.c` and small test tools.
  - `ios2glue/` – the armv6 build for iOS 2's helper.
- `app/` – the Thr0wback app (slider, install screens, report).
- `hfs_resize/`, `serve_file/` – small helper tools.

## Build

Needs Theos. In `tools/`: `make` (and `sh ios2glue/build.sh` for the iOS 2 helper). In `app/`: `make package`.

## Notes

- Apple's firmware isn't in this repo. The install step downloads it from Apple on the phone.
- The activation screen is left as it is.
