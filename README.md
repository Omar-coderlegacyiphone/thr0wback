# Thr0wback

**Run iOS 3.1.3 on an iPhone 4, on top of the iOS 4.1 it already has.**

Apple never made iOS 3 for the iPhone 4. Thr0wback starts it anyway: slide to start, and iOS 3's home screen
comes up. To go back to iOS 4, hold Power and Home for 10 seconds.

Made by Omar. Free, and still a beta.

## What you need

- An iPhone 4 GSM (iPhone3,1), jailbroken, on **iOS 4.1**. Other phones and versions aren't supported.
- Wi-Fi and a charger. Installing takes about 30 to 60 minutes.
- A backup. This is a beta, and it hasn't been tested on many phones.

## Install

1. In Cydia, add this source: `http://omar-coderlegacyiphone.github.io/Cydia-repo/`
2. Install **Thr0wback Beta**.
3. Open it and follow the steps. It downloads iOS 3 from Apple on the phone.
4. Slide to start iOS 3.

In iOS 3, don't use Erase or Reset, and don't connect it to iTunes.

## What works

| | iOS 3.1.3 | iOS 2.2.1 (only a test) |
|---|---|---|
| Home screen, touch | Yes | Yes |
| Apps | Safari, Settings, Calculator, Notes, Clock, Photos | Not yet |
| Sound | Yes | Not tested |
| Power button turns the screen dark | Yes | Not tested |
| Wi-Fi | Yes, connect in iOS 4 first (iOS 3's network list is empty) | No |
| Phone calls, mobile data | Off on purpose | Off on purpose |

Also good to know:

- The screen still flashes a little in iOS 3 apps.
- The main chip draws the screen, not the graphics chip, so it's slower than iOS 4.
- The phone doesn't really sleep in iOS 3, so it uses more battery.

## How it works

It isn't a normal dual boot. iOS 4's kernel keeps running, and iOS 3's own programs run on top of it in a
separate folder (a chroot). iOS 3 and iOS 4's kernel don't always speak the same language, so a helper sits
between them:

- It draws iOS 3's screen on the iPhone 4's display.
- When iOS 3 asks for a part from the iPhone 3GS, it gives it the iPhone 4's.
- It tells iOS 3 that it's on an iPhone 3GS.

The startup files, the kernel and the baseband aren't changed.

## Folders

- `tools/`: the command-line tools (Theos)
  - `ios3_boot.c`: installs and starts the old iOS, and makes the report
  - `sbhelper.c`: the helper (screen, converter, sound, Wi-Fi)
  - `pid1shim.c`: lets iOS 3's launchd run next to iOS 4's
  - `ios3_disk.c`, `ios2_disk.c`, `decrypt_rootfs.c`, `unpack_ios3.c`: the install steps
  - `ios2glue/`: builds the helper for iOS 2
- `app/`: the Thr0wback app
- `hfs_resize/`, `serve_file/`: small extra tools

## Build

You need [Theos](https://theos.dev). In `tools/`, run `make`, then `sh ios2glue/build.sh` for iOS 2's helper.
In `app/`, run `make package`.

## Something broke?

Hold Power and Home for 10 seconds to go back to iOS 4. Then open Thr0wback, Extras, Tools, Send report.
Read the report before you share it, and don't post it in public: it's a log from your phone.

## Credits

Made by Omar with Claude, an AI by Anthropic, which wrote much of the code.
Apple's firmware isn't in this repo. Not made or approved by Apple.
