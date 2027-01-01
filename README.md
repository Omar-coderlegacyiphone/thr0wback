# Thr0wback

**Run iOS 3, iOS 2 and iOS 1 on an iPhone 4, on top of the iOS 4.1 it already has.**

Apple never made these for the iPhone 4. Thr0wback starts them anyway: pick one, then slide to start. To go back
to iOS 4, hold Power and Home for 10 seconds.

Made by Omar. Free, and still a beta. This page is about version **3.0.12**
([what's new](https://omar-coderlegacyiphone.github.io/Cydia-repo/thr0wback.html)).

## Warning: the screen can flash

The screen can flash black in every old iOS. Flashing can cause seizures in some people. Don't use Thr0wback if you, or someone who
will see the screen, gets seizures or feels sick from flashing lights. To stop it, look away and hold Power and Home for 10 seconds.
It isn't fixed yet. Since 2.90 the old iOS starts with a weaker light (Calm screen, in Settings).

There is a test in Settings, **Fewer flashes** (off at first; iOS 3.1 to 3.1.3 on the iPhone 4). Videos of iOS 3 show single black
pictures. 55 redraws a second (the usual way), 62, 60 and the screen's own clock (2.91 to 2.93's tests) all flashed. 2.94's test
redrew only 2 times a second, and that was worse: a black screen with short blinks of the picture. But its report counted about 45 redraws a
second that weren't ours. 2.95's test let
iOS 3's programs sleep, one at a time: it wasn't the Phone app or 5 others, and only SpringBoard (the home screen) and our own redrawer
have the screen open. 2.96's test found where
the black pictures come from: SpringBoard's main thread. With it asleep, they (nearly) stop. iOS 3's own animations and our drawing helper
both run in that thread. So 2.97's test (`gpuprobe pace`) changes one thing in it at a time, 3 seconds each, and keeps the change that stops
them. That hasn't been tried on a phone yet, and the screen can still flash.

## What you need

- An iPhone 4 GSM (iPhone3,1), jailbroken, on **iOS 4.1**. Other phones and versions aren't supported.
- Or, as a first test, a jailbroken iPod touch 4 (iPod4,1) on iOS 4.1. Nobody has started an old iOS on one yet, so it may not
  work. If you try it, use Send report.
- Wi-Fi and a charger. Installing iOS 3 or 2 takes about 30 to 60 minutes.
- Free space: 1.5 GB for iOS 3 or iOS 2, up to 900 MB for iOS 1.
- A backup. This is a beta, and it hasn't been tested on many phones.

## Install

1. In Cydia, add this source: `http://omar-coderlegacyiphone.github.io/Cydia-repo/`
2. Install **Thr0wback Beta**.
3. Open it and follow the steps. It downloads iOS 3.1.3 from Apple on the phone and puts it in a folder.
4. Slide to start it.

For another version: Extras, New operating system. Then pick it with the button next to Extras, and slide.

In the old iOS, don't use Erase or Reset, and don't connect it to iTunes.

## Versions

You can pick any iPhone version from 1.0 to 3.1.3. Each one keeps its own folder, with its settings and apps.
One iOS 1, one iOS 2 and one iOS 3 are in use at a time. To change, pick another one in Extras, New operating system. If
it's on the phone already, there's no download. This is new in 2.84 and not tested on a phone yet.

| | Versions | Seen on a phone |
|---|---|---|
| iOS 3 | 3.0, 3.0.1, 3.1, 3.1.2, 3.1.3 | 3.1.3: home screen and apps. 3.1.2: starts, up to the activation screen |
| iOS 2 | 2.0, 2.0.1, 2.0.2, 2.1, 2.2, 2.2.1 | 2.2.1: home screen. 2.1: starts its first programs, then stops (a fix in 2.86, not tried on a phone yet) |
| iOS 1 | 1.0, 1.0.1, 1.0.2, 1.1.1, 1.1.2, 1.1.3, 1.1.4 | 1.0: lock screen |

The others can be installed, but nobody has started them on a phone yet. They may not work.

**A real iPod's own software** (3.1.1, 2004's black and white iPod) goes in a folder too. On an iPhone 4 its menus, its click wheel and the game Brick work.
Its code runs on the iPhone's own chip. Only the parts an iPhone doesn't have are pretend.
Its software skips the start of the wheel; 3.0.1's test found the step, and since 3.0.2 that's built in.
Tools has a **Buzz & sound test**. On a phone (3.0.5): short buzzes work (iOS 4's long buzz, cut off short), and so does iOS 4's keyboard click. 3.0.6 put them in the iPod: a short buzz when you press a button and when you let go (one buzz for a quick tap), and the iPod's own click as a sound. For this, iOS 4's sound program stays on while the iPod runs. On a phone, 3.0.6's buzz felt too long. 3.0.7 makes it shorter, and adds a setting (Settings, iPod buzz: Buttons, Swipe only, Both, Off). When you hold Home, the iPod now turns itself off first, so it can save its settings (it asked for its language at each start). Not tried on a phone yet.

**Linux** (6.8) is new in 3.0.8, and nobody has started it on a phone yet. It's a real Linux with a text screen and a keyboard on the glass: `ls`, `vi`, `top`, Lua, and a small game (`snake`).
It runs in a pretend computer, a program on iOS 4. The iPhone's own kernel and how the phone starts aren't changed. It comes with Thr0wback, so there's no download. Your files are on a 32 MB disk in `/private/var/linux`. Type `poweroff` or hold Home for 3 seconds to go back to iOS 4. It has no internet yet.

**Linux desktop** is new in 3.0.9, and nobody has started it on a phone yet. It's the same Linux with windows and a mouse, like on a PC. Hold the phone on its side, with Home on the right.
Slide a finger to move the arrow, tap to click, hold for the right button, and tap, then slide to drag. It has Files, a Terminal, Notes, Paint, a Calculator, Blocks, Mines, Snake, Eyes and a page that shows how busy it is.
It uses X.Org's X server and the JWM windows, built from source; the bar, the dock and the programs are our own. The text Linux is still there: you pick one of the two.

## Styles and Settings

New in 2.89 and not tried on a phone yet. Extras has a **Settings** page: the style (New, OG, Aero, Aqua, Retro, Hacker), the
slide text, the start timer, a question before starting, iOS's own top bar, and animations on or off.

## The shared folder

New in 2.88 and not tried on a phone yet. `/var/mobile/Media/Shared` is the same folder in iOS 4 and in iOS 3. Put a file there
in iOS 4 (with iFile or a computer), start iOS 3, and open the app **Shared**. For files from iOS 3, open Thr0wback again in
iOS 4. Delete a file on one side and it's gone on both. For iOS 3 only.

## What works

| | iOS 3.1.3 | iOS 2.2.1 (a test) | iOS 1.0 (a test) |
|---|---|---|---|
| Screen | Home screen | Home screen | Lock screen only |
| Touch | Yes | Yes | The slider moves, but it can get stuck |
| Apps | Safari, Settings, Calculator, Notes, Clock, Photos | Not yet | Not yet |
| Sound | Yes | Not tested | Not tested |
| Power button turns the screen dark | Yes | Not tested | New in 2.81, not tested |
| Wi-Fi | Yes, connect in iOS 4 first (iOS 3's network list is empty) | No | No |
| Phone calls, mobile data | Off on purpose | Off on purpose | Off on purpose |

Also good to know:

- The iPod: its menus, the click wheel and Brick work. The charging sign without a cable is gone (3.0.2). Sound and music don't work yet.
- Linux and its desktop: not started on a phone yet.
- iOS 1: the slider opens the emergency number screen (seen on an iPhone 4 with 3.0.10). The numbers don't show up there. The 10 second freeze after Power and Home is gone since 3.0.12 (seen on an iPhone 4): iOS 1 waited for Bluetooth. To leave a frozen iOS 1, hold Power and Home for 10 seconds.
- The screen can flash black in every old iOS (see the warning at the top).
- The main chip draws the screen, not the graphics chip, so it's slower than iOS 4.
- The phone doesn't really sleep in the old iOS, so it uses more battery.
- Import IPA (Extras) puts apps in iOS 3 or iOS 2. It's new and not tested on a phone yet.

## How it works

It isn't a normal dual boot. iOS 4's kernel keeps running, and the old iOS's own programs run on top of it in a
separate folder (a chroot). They don't always speak the same language, so a helper sits between them. In iOS 3:

- It draws iOS 3's screen on the iPhone 4's display.
- When iOS 3 asks for a part from the iPhone 3GS, it gives it the iPhone 4's.
- It tells iOS 3 that it's on an iPhone 3GS.

iOS 2 and iOS 1 have helpers of their own, and so do iOS 3.0 and 3.0.1 (they read an older file format).

The startup files, the kernel and the baseband aren't changed.

## Folders

- `tools/`: the command-line tools (Theos)
  - `ios3_boot.c`: installs and starts the old iOS, and makes the report
  - `sbhelper.c`: the helper (screen, converter, sound, Wi-Fi)
  - `pid1shim.c`: lets iOS 3's launchd run next to iOS 4's
  - `ios3_disk.c`, `ios2_disk.c`, `decrypt_rootfs.c`, `unpack_ios3.c`: the install steps
  - `sb1.c`: iOS 1's helper (screen, touch, buttons)
  - `gpuprobe.c`: shows iOS 1's picture on the screen, redraws iOS 3's (the test), tests the screen, and the buzz and sound test (3.0.3)
  - `ios2glue/`: builds the helpers for iOS 2, iOS 1 and iOS 3.0
- `app/`: the Thr0wback app
  - `styles/draw.js`: draws the styles' pictures and backgrounds
- `shared/`: Shared, the iOS 3 app that shows the shared folder
- `podos/`: PodOS, our own small iPod-style system (menu, click wheel, Brick). Not in the app yet, not tested on a phone
- `realpod/`: a real iPod's software (4th generation, black and white) in a folder, on iOS 4's kernel. `look.c` finds which steps were never done, and what kept them from it. `fast.c` runs its code on the iPhone's own chip: it's copied piece by piece with small changes, and only what asks for a missing part goes to `arm7.c`, a pretend ARM7 chip. That one also takes over if the real chip isn't allowed. Screen, wheel, disk and timers are pretend (`ipod.c`). `direct.c` tests if that kind of code can run straight on the iPhone's chip. It starts a free boot menu (iPodLinux's loader) on a computer. On a phone, Apple's iPod software starts and asks for a restart after 0.1 s `snd.c` (3.0.6): the iPod's buzz and click on the iPhone.
- `linuxbox/`: Linux in a pretend computer: its chip (RISC-V), its parts, the text screen, the keyboard and the desktop (`desk/`: its programs). `sys/build.sh` and `sys/build-gui.sh` build it all from its sources, `sys/NOTICE.txt` says whose they are
- `hfs_resize/`, `serve_file/`: small extra tools

## Build

You need [Theos](https://theos.dev). In `tools/`, run `make`, then `sh ios2glue/build.sh` for the helpers of
iOS 2, iOS 1 and iOS 3.0.
In `app/`, run `make`. The list for a new version is in `CLAUDE.md`.

## Something broke?

Hold Power and Home for 10 seconds to go back to iOS 4. Then open Thr0wback, Extras, Tools, Send report.
Read the report before you share it, and don't post it in public: it's a log from your phone.

## Credits

Made by Omar with Claude, an AI by Anthropic, which wrote much of the code.
Apple's firmware isn't in this repo. Not made or approved by Apple.

## License

GPL-3.0. Free forever. If you change it and share your copy, it has to stay free too. See `LICENSE`.

<!-- scanner test: one harmless line -->
<!-- second harmless line -->
<!-- third harmless line -->
<!-- fourth harmless line -->
<!-- fifth harmless line -->
