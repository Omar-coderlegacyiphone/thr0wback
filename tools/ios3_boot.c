/*
 * ios3_boot -- starts iOS 3 (on partition #5) from the running iOS 4.
 *
 * Why not when the phone powers on: this phone's jailbreak (greenpois0n, put on by Legacy iOS
 * Kit) works through Apple's own iOS 4 launchd. The kernel starts /sbin/launchd, launchd loads
 * the jailbreak, the jailbreak patches the kernel and starts launchd again. The unpatched kernel
 * would refuse anything else in launchd's place, and the phone would restart over and over. So
 * the phone keeps starting iOS 4 exactly as before, nothing in its startup is changed, and iOS 3
 * is started afterwards:
 *
 *   ios3_boot        read only: is iOS 3 on #5, is the prep done, what the last start did,
 *                    iOS 3's crash logs and messages. Saved to /tmp/ios3_boot.txt and shown a
 *                    page at a time: ios3_boot p2, p3 ...
 *   ios3_boot web    the same report and the logs themselves, all at once: shows a web address
 *                    to open on another phone or computer on the same Wi-Fi, with a Copy all
 *                    button. Changes nothing; stops after 15 minutes or when Return is pressed.
 *   ios3_boot prep   changes only #5, asks first:
 *                     1. moves iOS 3's phone program (CommCenter) and erase program
 *                        (obliteration) to /Thr0wback/off, so they never touch the iPhone 4's
 *                        baseband or its keys;
 *                     2. adds SpringBoard's model file for the iPhone 4 (N90AP.plist, a copy of
 *                        the 3GS's N88AP.plist);
 *                     3. has iOS 3's syslogd keep a file, /var/log/syslog;
 *                     4. puts the helper (pid1.dylib) and its test on #5 and runs the test there,
 *                        on iOS 3's own dyld and libraries.
 *   ios3_boot go     asks first. Mounts #5 and devfs on its /dev, puts this package's helper
 *                    on #5 again and tests it, and only then stops iOS 4's programs (every launchd job), makes iOS 4's /
 *                    read-only and starts iOS 3's launchd in a chroot on #5, with the helper
 *                    inserted: iOS 4's launchd has to stay process 1, and the helper lets
 *                    iOS 3's launchd work as if it were process 1. ios3_boot stays behind,
 *                    outside iOS 3, and writes which programs run to
 *                    /private/var/root/thr0wback-boot.txt (on iOS 4's disk) and the kernel's
 *                    messages to thr0wback-kmsg.txt next to it. If iOS 3's launchd ends, it
 *                    restarts the phone, into iOS 4. It does that too when iOS 3's SpringBoard
 *                    keeps crashing (started 8 times), or hasn't run for a minute after 4
 *                    minutes: 0.1.11 showed that about 5.5 minutes without a SpringBoard, the
 *                    phone's watchdog restarts it (a kernel panic, "WDT timeout"), and that
 *                    leaves #5 not closed properly.
 *                    What iOS 3's programs print (stdout, stderr: NSLog too) goes to
 *                    /var/log/thr0wback-out.txt on #5, and its syslogd writes /var/log/syslog
 *                    (0.1.15: the helper does both; 0.1.14 found that iOS 3 keeps its messages
 *                    only in memory, so SpringBoard's reason for stopping was lost).
 *                    0.1.16: 0.1.15 found it: "No window server display found", iOS 3 doesn't find
 *                    or can't use the iPhone 4's screen. go puts the SpringBoard helper
 *                    (sb.dylib) on #5 too, if iOS 3 can load it (the test tries), and the pid1
 *                    helper puts it into SpringBoard: it notes what SpringBoard asks the phone for
 *                    (which screen parts, files, services) and, when it asks for a screen part
 *                    this phone doesn't have, gives it the one it has.
 * After such a crash #5 won't mount read-only (its journal has to be replayed first): the report
 * then mounts it read-write for a moment, which replays the journal as every start after a crash
 * does (fsck_hfs if even that fails), and says so. Only #5 is touched.
 * ios3_boot web also shows the SpringBoard helper's notes, SpringBoard's crashes with the names of the
 * code they went through (read from SpringBoard and iOS 3's libraries on #5), the kernel's screen and
 * graphics parts as iOS 4 sees them, and the files iOS 3 changed anywhere on #5 (0.1.16).
 * 0.1.17: the chat takes at most 20,000 letters a message, so the web page comes in parts of up to 15,000,
 * each with its own Copy button, the most important first (SpringBoard's crashes with names, its crash logs,
 * the SpringBoard helper's notes). The kernel's sleep, Wi-Fi and USB messages are left out, and panic logs
 * from before the last start are one line each. dyld's code gets names too (from /usr/lib/dyld on #5), and
 * the registers pc and lr of the crashed thread.
 * 0.1.18: it updates itself. ios3_boot, ios3_boot web, prep and go first ask the Cydia repo (the one in
 * Cydia's sources with omar-coderlegacyiphone in its address) for a newer version, with apt-get and only that
 * repo, and if there is one, install it and start it in their place: no more updating by hand in Cydia.
 * ios3_boot update does only that. What apt-get said is kept in /private/var/root/thr0wback-update.txt (in
 * the web report too). And the SpringBoard helper is fixed: 0.1.17's report showed that it made SpringBoard
 * crash before it started (see sbhelper.c).
 * 0.1.19: backups. For the update: the repo's address is built in too (if Cydia's sources don't have it), https
 * is tried if http fails, a copy of each version's .deb is kept in /private/var/root/thr0wback-backup (dpkg -i
 * one to go back, and touch /private/var/root/thr0wback-noupdate to stop updates), and if anything goes wrong
 * it goes on with the version it is. For the screen: the SpringBoard helper also swaps the screen part when
 * iOS 3 asks for it by its name in the kernel's list, or with a matching list it made by hand.
 * 0.1.20: the screen, again. 0.1.19's report showed that the helper saw none of what iOS 3's libraries asked the
 * kernel: they ask with messages, not through the functions the helper had. Now the helper changes those
 * messages on their way (see sbhelper.c). The report shows the helper's notes before SpringBoard's crash logs,
 * and at its end, plan B: the names in iOS 3's screen libraries that look like the kernel's parts.
 * 0.1.21: every way iOS 3 talks to the phone's parts, checked: all of iOS 3's libraries and programs are read (read
 * only, from #5) for the parts of the kernel (IOKit classes), device files (/dev) and kernel settings (sysctl)
 * they name, and the report lists the ones iOS 4 doesn't have, with where they are. The helper also goes into
 * mediaserverd (sound, video; it's told it's on a 3GS, the phones it knows), and notes every call to a part with
 * its sizes and where it came from, which the report names: what iOS 3 sends, to compare with what iOS 4 sends.
 * 0.1.22: SpringBoard never asked the kernel for a screen in 0.1.21: iOS 3's graphics code looked for the
 * simulator's screen (PurpleFBServer) instead, and stopped with "No window server display found". The helper now
 * tells SpringBoard too that it's on a 3GS (sysctl, uname, and the phone's own properties and name), and notes
 * who asked for the model, the services that aren't there with 12 callers, and each exception's reason with
 * what iOS 3's window server has. The report shows those callers (beyond the first 3 on their own lines), C++
 * names readably, the right program for each uncaught exception, mediaserverd's notes as notes, and at its end
 * the names in iOS 3's window server code (QuartzCore) and screen libraries.
 * 0.1.23: 0.1.22 didn't start: its helper test said "out 0". The test read the end of iOS 3's output file as
 * text, and the phone's last restart had left zero bytes in it, which hid the test's own line. The test now
 * looks only at what it added and says why when it fails, and that part (it's only about saving the programs'
 * output) no longer stops the start. The report skips zero bytes in every file it reads and says how much
 * room is left on #5, and before the restart the newest lines of iOS 3's output file and syslog are saved.
 * 0.1.24: 0.1.23's report stopped with "Symbol not found: _strnlen": iOS 4.1 doesn't have it (iOS 4.3 does), and
 * the code that makes C++ names readable (0.1.22) used it. And now the build stops on anything iOS 4.1 hasn't.
 * 0.1.25: 0.1.24's run showed that iOS 3's window server runs in SpringBoard but has no screens, and never even
 * looks for one. Where it decides that is in its code, so "ios3_boot map" reads it (from #5, on this phone) and
 * writes down, for the functions that start the window server and open screens (QuartzCore's CAWindowServer and
 * CA::WindowServer, GraphicsServices' screen size, IOMobileFramebuffer), what each calls, the strings it uses and
 * the Objective-C messages it sends, in order; who calls them; and where UIKit and SpringBoard use the window
 * server. Names and words only, never the code itself. A few parts to send, and no need to start iOS 3 for it.
 * 0.1.26: the map showed that the window server looks for its screens in -[CAWindowServer _detectDisplays], four
 * ways (AppleH1CLCD, AppleH1TVOut, AppleM2CLCD, AppleM2TVOut), and on this phone it never did. The SpringBoard helper
 * now watches that (UIKit's start of the window server, who makes it, each look and what it finds), has it look when
 * it has no screen, and swaps only the 3GS's display controller (AppleM2CLCD: its window server can use OpenGL; the
 * H1 one is for the older graphics chip). The report is shorter: the lists of iOS 3's names are in "ios3_boot map"
 * now (the plan B names at its end), and the report's summary shows up to 10 of the helper's screen notes. Lines
 * aren't hidden any more for a device word inside a longer word (frameID has no MEID in it).
 * 0.1.27: 0.1.26 showed the window server looking for its screens but trying none of its four ways. The helper now
 * reads QuartzCore's own names in memory, watches the screen finder's list of ways, and if it tries none, opens the
 * 3GS's screen itself and gives it to the window server. And if SpringBoard gets stuck instead of crashing, the
 * helper notes where SpringBoard's main thread is (20, 60 and 150 s after it starts). The summary shows up to 18
 * of the helper's screen notes (the graphics ones too: IOSurface, SGX), and where the main thread was. The update
 * from here can't reach the repo on this phone (an https error, -9836) while Cydia can: that's Cydia's job, so the
 * summary doesn't call it a problem any more.
 * 0.1.28: 0.1.27 showed the window server trying all four of its screen ways, each finding nothing, and no IOKit
 * call of iOS 3's own libraries ever reaching the helper's converter. The helper now swaps the 3GS's display
 * controller a step earlier too (when SpringBoard's libraries make the matching list), sets the pointers to those
 * IOKit functions and to mach_msg by hand in every library, traces what happens in each screen way the first time,
 * and looks for the 3GS's screen itself if none is found. The summary shows how many pointers it set.
 * 0.1.29: 0.1.28 showed iOS 3 finding its screen, and iOS 4's kernel refusing iOS 3's graphics driver ("Mismatched
 * client version"). The helper writes down iOS 3's graphics chip calls word by word, and the report puts iOS 4's
 * own driver's (gpuprobe, run then) next to them, with both drivers' versions and files.
 * 0.1.29.1: Copy all in 1: the chat takes 20,000 letters a message, so the report is packed (gzip, then base64) with
 * its sections in order of how much they help, as many as fit; the parts are still there. The drivers' versions
 * are read right (a binary Info.plist lost its zero bytes).
 * 0.1.30: the report showed iOS 3's graphics driver telling the kernel it's version 2, where iOS 4's own driver says
 * 7 (the same call otherwise): the helper now changes that one number. The summary has the graphics chip's notes
 * (the version, then what the chip's part answered); the report has up to 160 of its lines, and iOS 4's own
 * driver's words come later in the all-in-1 (they're known now). The texts say "the chat", not a name.
 * 0.1.30.1: ios3_boot space, for the app's wheel: the size of the phone's disk and of iOS 3's part (#5). It only
 * reads those two sizes (disks opened for reading only, nothing mounted).
 * 0.1.31: 0.1.30's version change worked, and iOS 3's graphics driver got to its drawing context, which iOS 4's
 * kernel wants another way: the helper sends it that way now (sbhelper.c). SpringBoard's crash wasn't in the
 * report: iOS 3's crash log folder was full (100 logs: "Could not save crash report to disk!"), so the crash was
 * only in iOS 3's syslog. Now go puts the older crash logs in a folder of their own there (Thr0wback-old; the
 * newest 10 stay) and notes how long the syslog was when it started: the report reads the syslog from there on
 * (the last start only), and shows SpringBoard's newest crash from it (why, and the thread that crashed).
 * 0.1.31.1: the helper sends the drawing context to the shared part (opened with type 2), where iOS 4's own driver
 * sends it; 0.1.31 sent it to the context itself (type 0), which takes 8 bytes there.
 * 0.1.32: the picture memory (IOSurfaceRoot, IOCoreSurfaceRoot in iOS 3) is next after the drawing context: the
 * helper notes iOS 3's messages to it word by word, and gpuprobe iOS 4's own (a 16x16 one), in a section of its own
 * that the all in 1 keeps. The graphics lines of SpringBoard's later starts that are the same as one above aren't
 * shown again (they used up the room).
 * 0.1.32 (2): iOS 3's CoreAnimation said "need two or more texture units" and drew nothing, and nothing opened the
 * screen. So the helper draws SpringBoard's windows on the screen itself, with the main chip, when nothing has
 * opened it 25 s after SpringBoard started; its notes ("screen: ") are in the summary and in a section of their own.
 * go empties the helper's screen mark (a SpringBoard that stopped while it drew isn't drawn again until then).
 * gpuprobe also writes OpenGL ES's limits and iOS 4's own way to the screen (its size and format only).
 * 0.1.33: the screen stayed black: iOS 3's IOMobileFramebuffer gave the helper no picture memory. So the helper finds
 * it the iOS 4 way (the screen's call 3, then IOSurfaceRoot's call 6), draws there, and shows it with iOS 4's own
 * swap: go runs "gpuprobe swap" first, while iOS 4 runs, which writes the calls iOS 4's swap makes to the screen
 * (held back: none gets to the kernel, iOS 4's screen doesn't change) in iOS 3's /private/var/log/thr0wback-swap.txt,
 * and the helper sends the same calls in iOS 3 (the same kernel: the picture memory has the same number). The
 * report shows what was recorded. The helper's mark says "swap" while it swaps: a SpringBoard that stops in it
 * doesn't swap again in that start (" noswap").
 * 0.1.34: 0.1.33's swap was ok and the screen stayed black, without even the glow of a lit black screen: its light
 * was off (a phone's own start leaves it on from the Apple logo; the switch doesn't). So after the first swap the
 * helper turns it on to the level iOS 4 had at go ("gpuprobe swap" writes it, read only, with the screen parts'
 * power states), checks it again at pictures 5, 10, 20 and 40, and notes iOS 3's own property sets (MIG 2828; iOS
 * 3 sets the light that way). It also looks at its own picture: how much of it isn't black and its average color,
 * and how much of it got to the screen's memory; while SpringBoard's windows draw nothing (all black) it shows
 * color bars instead, so a lit screen shows something. Its mark says "light" while it sets it: a SpringBoard that
 * stops in it leaves the light alone in that start (" nolight").
 * 0.1.35: 0.1.34's light set said ok, but the light stayed at 0 with its power state off: iOS 3's own SpringBoard
 * turns it on with brightness, backlight-level 255 and FadePeriod 0 in one set, so the helper does that too. Every
 * set of the light by iOS 3 is noted (40 more after the first 40 sets), to see what turns it off, and the color bars
 * show while the helper's picture is almost all black (under 10% isn't), not only all black.
 * 0.1.36: 0.1.35's report showed iOS 3's own SpringBoard turning the light off (brightness 0) 8 seconds after
 * it turned it on (its lock screen dims); after that nothing turned it on again. So the helper changes a
 * brightness-0 set of the light into the last level iOS 3 set, the way iOS 3 turns it on: the light stays on.
 * 0.1.37: 0.1.36 kept the level at 154, and the light's power state was still 0, and the screen black. The helper
 * now watches the light every 2 s for SpringBoard's first 60 s (its level and power state when they change, and its
 * power management once, and when its power state first reads 0), read only, to see when its power goes off.
 * 0.1.38: the light's power went off at the moment iOS 3's SpringBoard turned it off (26 s), even with its level
 * kept. The helper keeps SpringBoard's last 128 IOKit messages and, when the light's power goes off, notes the
 * newest of the 8 s before (what each was, to which part, the kernel's answer), to find what turned it off.
 * 0.1.39: right after the light's off-set came one call to a connection the helper couldn't name; each call in
 * those notes now says which library and function sent it.
 * 0.1.40: that call was only a sensor closing. Just before the light's off-set, iOS 3 tells the sensors and
 * buttons the display is off (DisplayBrightnessFactor 0): the helper tells them it's on (1) instead.
 * 0.1.41: the light still went off at about 26 s, so the helper draws 6 s after SpringBoard starts (was 25),
 * while the light is still on.
 * 0.1.42: the color bars showed. SpringBoard's own windows drew almost nothing: the helper notes each window
 * it draws (its class, place, layer and first views) at pictures 1 and 20.
 * 0.1.43: they're there (the status bar draws; the rest is empty): the helper notes every view in them, 6 deep.
 * 0.1.44: the home screen is there (its icons have pictures), but iOS 3 thinks the screen is 640 points wide, and the
 *         helper drew it twice too big (only a corner showed): now it draws it to fit; scroll views note where they show from.
 * 0.1.45: it fit, but the icons were still under 10% of the picture (iOS 3's home screen is black behind them), so
 *         color bars covered it: now bars only when nothing at all shows under the status bar.
 * 0.1.46: iOS 3 showed (its activation screen), but tiny: it laid itself out for a screen 640 points wide. Now where
 *         it asks the screen's size it gets a 3GS's, 320x480, and the helper draws it 2x, to fill the screen.
 * 0.1.47: the screen showed for a few seconds only: iOS 3's lock screen dims it about 8 s after it shows, and the
 *         light goes off with it. The helper skips that dimming, and notes the lock screen's dim and lock ways.
 * 0.1.48: it stayed on longer, then went black at about a minute: an iPhone that isn't activated dims to black instead
 *         of locking. The helper skips that too, and notes the windows again when the picture goes black.
 * 0.1.49: iOS 3's picture stayed in the screen's memory, but the screen showed it for about 2 s only: each picture is
 *         swapped now, as iOS 4 does (only the first was).
 * 0.1.50: each swap showed it for a quarter of a second, then black: between pictures it's swapped again, every 0.1 s.
 * 0.1.51: still black about 0.7 s while each picture was drawn: the swaps on a thread of their own, every 50 ms.
 * 0.1.52: still blinked (faster): swapped about 120 times a second, the swap file read once.
 * 0.1.53: pictures drawn at half size then made 2x2 (about 4 times faster); a copy and a swap never at once.
 * 0.1.54: when nothing moves, the picture drawn once more at full size (sharp), kept until something changes.
 * 0.1.55: no sharp redraw (it lagged); the stretch mixes the dots between (smooth, not blocky); the swap thread first.
 * 0.1.56: full size again; a new picture only when a layer changed (or each second); images made bigger the quick way.
 * 0.1.57: the helper goes into apps too; whichever program is in front draws the screen, so apps show, not just the home screen.
 * 0.1.58: fixed 0.1.57's flashing: SpringBoard alone says who draws, so a closed app can't draw over the home screen.
 * 0.1.59: the helper in every app made apps slow and crashed some: back to SpringBoard only (home screen) while a lighter app way is made.
 * 0.1.60: the light app way: the helper is in apps again but stays idle until SpringBoard names the front app, which then draws itself.
 * 0.1.61: iOS 3 has no "am I active" call: apps say they are in front in a second file, SpringBoard checks they are alive and names them.
 * 0.1.62: those two files are made at go (SpringBoard and apps run as mobile and couldn't make them), so apps can draw.
 * 0.1.63: faster: drawn at a 3GS's size (a quarter of the work), then made big and smooth straight into the screen.
 * 0.1.64: made big off the screen first, then copied at once, so it isn't seen being drawn.
 * 0.1.65: no color bars while an app opens or closes: the last picture stays; an app drawing only black lets SpringBoard draw.
 * 0.1.66: graphics chip test: SpringBoard asks iOS 3's own OpenGL ES how many texture units it sees (iOS 4's says 8).
 * 0.1.67: graphics chip test: what OpenGL ES says with no drawing context current, and EAGLContext's ways to be made current.
 * 0.1.68: graphics chip test: the chip clears a small picture of the helper's own, and the helper reads it back.
 * 0.1.69: graphics chip test: iOS 3's call for a picture's memory (call 8) sent the iOS 4 way, in the helper's test only.
 * 0.1.70: the update from here runs apt-get with MobileSubstrate in it, as Cydia does, so TLS fix works for it too.
 * 0.1.71: the report page's Copy buttons work on iPad too (and leave the text selected if copying isn't allowed).
 * 0.1.72: graphics chip test: the chip's memories after the picture is made, in iOS 3 (helper) and iOS 4 (gpuprobe).
 * 0.1.73: graphics chip test: the picture's call with its fourth word 1, as iOS 4's; the update's apt-get lines in the summary.
 * 0.1.74: the update from here inserts TLS fix itself (and MobileSubstrate's loader wherever it is); the chip's clear test is off.
 * 0.1.75: faster and easier on the battery: the helper built optimized (it was a debug build), it waits longer while
 *         nothing on the screen moves, and it notes how much of the main chip SpringBoard uses.
 * 0.1.76: animations: while one runs (an app opening or closing, a page sliding) the helper draws it on its way, and
 *         SpringBoard keeps the screen while an app's opening zoom runs.
 * 0.1.77: faster: only the part of the screen that changed is made big and copied (the clock ticking: a thin strip,
 *         not the whole screen).
 * 0.1.86: it was iOS 4's launchd (pid 1), about 300,000 mach calls a second, iOS 3's own launchd quiet (0.1.85): which
 *         other programs make the most mach calls then (who keeps it busy)
 * 0.1.85: launchd used most of the main chip (0.1.84): which one (pids in the CPU lines), what it does (its calls a
 *         second), and iOS 3's launchd's own count of its loop (the shim, LOOP3), in the report
 * 0.1.84: how much of the main chip each program uses, while iOS 3 runs (go's watcher, from iOS 4), in the report;
 *         the camera app quits 6 s after you leave it (it kept running, and the phone lagged)
 * 0.1.83: the swipe trick: the helper saves the home screen's pages as one long picture while it's still, and while
 *         they slide makes each picture from it (checked against a real picture first); the report has its notes
 * 0.1.82: the chip test also tries drawing straight into picture memory, and then (on its own: it may stop) what the
 *         chip's context asks of a drawable ("gpuprobe gputest drawable").
 * 0.1.81: a test of the graphics chip while iOS 3 runs: 40 s after iOS 3's home screen is up, go's watcher (iOS 4)
 *         runs "gpuprobe gputest": iOS 4's own OpenGL ES draws in pictures of its own (nothing on the screen), and how
 *         fast it is goes in the report. If it works, the chip can do the helper's heavy part.
 * 0.1.80: all in one: one package (Thr0wback: the app and these tools), and iOS 3's space made from the app
 *         ("make": ios3_disk make; "status" says whether it can be).
 * 0.1.79: smoother: the helper makes the picture big with the chip's NEON part (checked against the old way first),
 *         isn't held to 10 pictures a second any more, and its speed notes come first in the report.
 * 0.1.78: install and erase from the app: "install" gets iOS 3 from Apple, unpacks it and puts it on #5 (each step
 *         resumes if stopped); "erase" empties #5 and keeps its 1 GB; "status" says whether iOS 3 is in.
 * Back to iOS 4 at any time: hold Power + Home for 10 seconds.
 *
 * Device numbers (serial, ECID, IMEI, UDID, MAC addresses, ...) are never shown: lines with
 * them are hidden and long hex numbers masked.
 * For testing on a computer: build with -DTEST, then
 *   ios3_boot <work dir> [prep | go | web | map | space | pN]     (<work dir>/mnt stands for #5, mounted)
 */
#ifdef TEST
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <sys/statvfs.h>
#include <sys/file.h>
#include <dlfcn.h>
#include <zlib.h> /* (its z_stream only: zlib itself is opened with dlopen, not linked) */
#ifndef TEST
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <sys/ioctl.h>
#include <mach/mach.h>
#ifndef DKIOCGETBLOCKSIZE
#define DKIOCGETBLOCKSIZE  _IOR('d', 24, uint32_t)
#endif
#ifndef DKIOCGETBLOCKCOUNT
#define DKIOCGETBLOCKCOUNT _IOR('d', 25, uint64_t)
#endif

/* launchd's message API (in libSystem; the SDK has no header for it) */
typedef struct _launch_data *launch_data_t;
#define LD_DICT    1
#define LD_INTEGER 4
#define LD_ERRNO   9
extern launch_data_t launch_data_alloc(int);
extern launch_data_t launch_data_new_string(const char *);
extern int launch_data_get_type(const launch_data_t);
extern void launch_data_free(launch_data_t);
extern bool launch_data_dict_insert(launch_data_t, const launch_data_t, const char *);
extern launch_data_t launch_data_dict_lookup(const launch_data_t, const char *);
extern void launch_data_dict_iterate(const launch_data_t, void (*)(const launch_data_t, const char *, void *), void *);
extern long long launch_data_get_integer(const launch_data_t);
extern int launch_data_get_errno(const launch_data_t);
extern launch_data_t launch_msg(const launch_data_t);
/* weak: a missing one can't stop the tool from starting */
extern int proc_kmsgbuf(void *buffer, uint32_t buffersize) __attribute__((weak_import));
#endif

#define VERSION   "0.1.182"
#define PAGE      18                          /* report lines per screen */
#define W         40                          /* screen width */
#define SHIM_IN   "/usr/lib/thr0wback-pid1.dylib" /* in iOS 3 */
#define TEST_IN   "/usr/libexec/thr0wback-pidtest"
#define SB_IN     "/usr/lib/thr0wback-sb.dylib"   /* in iOS 3: the SpringBoard helper (0.1.16) */
#define OUT3      "/private/var/log/thr0wback-out.txt" /* in iOS 3: what its programs print (the helper) */
#define LOOP3     "/private/var/log/thr0wback-launchd.txt" /* in iOS 3: what keeps its launchd busy (the shim, 0.1.85) */
#define SCR_MARK  "/private/var/log/thr0wback-screen.txt" /* in iOS 3: the helper's mark while it draws the screen (0.1.32) */
#define SCR_SWAP  "/private/var/log/thr0wback-swap.txt"   /* in iOS 3: iOS 4's swap, recorded at go (0.1.33) */
#define SCR_FRONT "/private/var/log/thr0wback-front.txt"  /* in iOS 3: who draws, SpringBoard says (0.1.58) */
#define SB1_NOTES "/private/var/log/thr0wback-sb1.txt" /* in iOS 1: its drawing helper's notes (sb1.c, 0.1.146) */
#define SB1_STUCK "/private/var/log/thr0wback-stuck.txt" /* in iOS 1: made by its helper when SpringBoard stands still (0.1.153) */
#define SB1_PIC   "/private/var/log/thr0wback-pic.raw" /* in iOS 1: its picture; gpuprobe show puts it on the screen */
#define SB1_TOUCH "/private/var/log/thr0wback-touch.fifo" /* to iOS 1: the finger and the buttons (a pipe, 0.1.147) */
#define SCR_APP   "/private/var/log/thr0wback-app.txt"    /* in iOS 3: the app that's in front says so (0.1.61) */
#define OFF_DIR   "/Thr0wback/off"
#define PREP_FILE "/Thr0wback/prep.txt"
#define SB_DIR    "/System/Library/CoreServices/SpringBoard.app"
#define LOG_MAX   (256u << 10)
#define SZOMB_    5                           /* a zombie, in kinfo_proc's p_stat */

static const char *mnt = "/private/var/mnt/ios3"; /* where #5 is mounted */
static const char *report = "/tmp/ios3_boot.txt";
static const char *step2_file = "/private/var/root/thr0wback-step2.txt";
static const char *s2_dev = "/dev/rdisk0s5"; /* (0.1.91: step2_ok's volume: #6 for iOS 2) */
/* (0.1.93) iOS 2: go2 and prep2 work in its folder (/private/var/ios2) as go and prep do on #5: nothing to mount */
static int os2;
static int os1; /* (0.1.135) iOS 1.0, in a folder too (os2 is set with it): installed, tested, started (go1, 0.1.141) */
static int os3f; /* (0.1.148) iOS 3 in a folder too (/private/var/ios3), not on #5: new installs, and one moved there (move) */
static const char *delay_file = "/private/var/root/thr0wback-delay.txt"; /* (0.1.150) seconds from the slide's checks to the start */
static int delay_get(void) { /* 0 to 10; 5 if it was never set */
	char b[16] = "";
	int fd = open(delay_file, O_RDONLY), n = 0, i;
	if (fd < 0) return 5;
	if (read(fd, b, sizeof b - 1) < 0) b[0] = 0;
	close(fd);
	for (i = 0; b[i] >= '0' && b[i] <= '9' && i < 3; i++) n = n * 10 + b[i] - '0';
	return i && n <= 10 ? n : 5;
}
/* (0.1.161) the old iOS's screen can flash black (the cause isn't known yet). A weaker light makes a flash weaker: on,
 * unless it was turned off (calm0) */
static const char *calm_file = "/private/var/root/thr0wback-calm.txt";
static int calm_get(void) {
	char b = '1';
	int fd = open(calm_file, O_RDONLY);
	if (fd < 0) return 1;
	if (read(fd, &b, 1) != 1) b = '1';
	close(fd);
	return b != '0';
}
/* (0.1.162) videos of iOS 3, picture by picture: single black pictures. The helper redraws 55 times a second, the screen shows
 * about 60. 62 a second (0.1.162), 60 (0.1.163) and the screen's own clock (0.1.164) blinked too, and 2 a second (0.1.165) was black
 * with short blinks of the picture: that report counted 45 swaps a second that weren't ours, whose take the picture off.
 * So (0.1.166) with this on, gpuprobe ("pace", an iOS 4 program) does the usual 55 a second and finds out whose the others
 * are (0.1.166: only SpringBoard and gpuprobe have the screen open; 0.1.167: it's SpringBoard's main thread; 0.1.168: what of it: one thing changed at a time); iOS 3's helper, the same one as always, only draws (its mark says "noswap" from the start). A test: off, unless it
 * was turned on (fast1), for iOS 3.1 to 3.1.3 on the iPhone 4 only */
static const char *fast_file = "/private/var/root/thr0wback-fast.txt";
static int fast_get(void) {
	char b = '0';
	int fd = open(fast_file, O_RDONLY);
	if (fd < 0) return 0;
	if (read(fd, &b, 1) != 1) b = '0';
	close(fd);
	return b == '1';
}
/* (0.1.176) the iPod's buzz, from Settings: 0 off, 1 the buttons (as in 3.0.6), 2 the wheel only (a swipe), 3 both */
static const char *vib_file = "/private/var/root/thr0wback-vib.txt";
static int vib_get(void) {
	char b = '1';
	int fd = open(vib_file, O_RDONLY);
	if (fd < 0) return 1;
	if (read(fd, &b, 1) != 1) b = '1';
	close(fd);
	return b >= '0' && b <= '3' ? b - '0' : 1;
}
/* the light in iOS 4 at go, gpuprobe's line: the helper starts iOS 2 and 3 with it. Calm: a fifth of what it can be at
 * most (over an eighth, or the helper takes its own). 1: made less */
static int calm_light(char *buf, size_t cap) {
	static const char key[] = "backlight: AppleARMBacklight brightness ";
	char *p = strstr(buf, key), *e, t[24];
	long v, mn, mx, to;
	size_t was, now;
	if (!p || (p > buf && p[-1] != '\n')) return 0;
	p += sizeof key - 1;
	v = strtol(p, &e, 10), was = (size_t)(e - p);
	if (e == p || sscanf(e, " (min %ld, max %ld)", &mn, &mx) != 2 || mx <= mn || mx > 1000000 || mn < 0) return 0;
	to = mn + (long)(((unsigned)(mx - mn) * 3277u) >> 14); /* (a fifth; a real division needs libgcc_s, which iOS 4 lacks) */
	if (v <= to) return 0;
	now = (size_t)snprintf(t, sizeof t, "%ld", to);
	if (strlen(buf) + now + 1 > cap) return 0;
	memmove(p + now, p + was, strlen(p + was) + 1), memcpy(p, t, now);
	return 1;
}
static const char *dyld_now; /* (0.1.99) the loader in iOS 2's folder */
static int vmx_ok; /* (0.1.101) the memory translator runs */
static int bind_now; /* (0.1.98) iOS 2: DYLD_BIND_AT_LAUNCH=1 (everything bound before main, as iOS 2's own prebound programs) */
static int os_ok(void);
static const char *ios1go = "/private/var/root/thr0wback-ios1-go.txt"; /* (0.1.141) iOS 1's last start: its crashes */
static const char *ios2go = "/private/var/root/thr0wback-ios2-go.txt"; /* (0.1.157) iOS 2's last start: its crashes */
static int catch2; /* (0.1.157) iOS 2 before 2.2.1: its crashes come here first, as iOS 1's (2.2.1 works without) */
static pid_t show_pid; /* (0.1.146) gpuprobe show: iOS 1's picture on the screen */
static const char *showlog = "/private/var/root/thr0wback-show.txt"; /* (0.1.146) what gpuprobe show said */
static pid_t pace_pid; /* (0.1.164) gpuprobe pace: iOS 3's redraws */
static int sb_pace;    /* (0.1.164) this start's redraws are gpuprobe's */
static const char *pacelog = "/private/var/root/thr0wback-pace.txt"; /* (0.1.164) what gpuprobe pace said */
static const char *gpuprobe_bin;
/* (0.1.159) which phone this is (its model, the same for all of them) and its iOS 4's number, for the status and the report.
 * The iPod touch 4 (iPod4,1, N81AP) has the iPhone 4's chip and screen: a first test, in folders only */
static const char *dev_ask(const char *k, char *b, size_t n) {
	size_t l = n;
	b[0] = 0;
#ifdef TEST
	const char *e = getenv(!strcmp(k, "hw.machine") ? "TEST_MODEL" : "TEST_BUILD");
	(void)l;
	snprintf(b, n, "%s", e ? e : !strcmp(k, "hw.machine") ? "iPhone3,1" : "8B117");
#else
	if (sysctlbyname(k, b, &l, NULL, 0)) b[0] = 0;
	b[n - 1] = 0;
#endif
	return b[0] ? b : "?";
}
static const char *dev_name(void) { static char b[32]; return dev_ask("hw.machine", b, sizeof b); }
static const char *dev_build(void) { static char b[32]; return dev_ask("kern.osversion", b, sizeof b); }
static int is_ipod(void) { return !strcmp(dev_name(), "iPod4,1"); }
#define MODEL_FILE (is_ipod() ? SB_DIR "/N81AP.plist" : SB_DIR "/N90AP.plist")
static time_t t0;
static const char *last_os = "/private/var/root/thr0wback-last-os.txt"; /* which iOS go started last: the report's */
static const char *os_name = "iOS 3", *os_full = "iOS 3.1.3", *os_part = "#5", *os_room = "1 GB", *os_cmd = "";
static const char *model_src = "N88AP.plist"; /* SpringBoard's model file copied for the iPhone 4: the 3GS's (iOS 2: the 3G's) */
static const char *bootlog = "/private/var/root/thr0wback-boot.txt";
static const char *bootlog_old = "/private/var/root/thr0wback-boot.old.txt";
static const char *kmsglog = "/private/var/root/thr0wback-kmsg.txt";
static const char *gpulog = "/private/var/root/thr0wback-gpu.txt"; /* (0.1.81) the graphics chip test, while iOS 3 ran */
static const char *shim_src = "/usr/libexec/thr0wback/pid1.dylib";
static const char *test_src = "/usr/libexec/thr0wback/pidtest";
static const char *sb_src = "/usr/libexec/thr0wback/sb.dylib";
/* update (0.1.18) */
static const char *self_bin = "/usr/bin/ios3_boot";
static const char *apt_bin = "/usr/bin/apt-get";
/* (0.1.74) where MobileSubstrate's loader can be: see ins_list() */
static const char *const sub_loaders[] = {"/Library/MobileSubstrate/MobileSubstrate.dylib",
	"/Library/Frameworks/CydiaSubstrate.framework/Libraries/SubstrateLoader.dylib", "/usr/lib/substrate/SubstrateLoader.dylib", NULL};
static const char *apt_parts = "/etc/apt/sources.list.d";
static const char *apt_list = "/etc/apt/sources.list";
static const char *dpkg_status = "/var/lib/dpkg/status";
static const char *upd_dir = "/tmp/thr0wback-update";
static const char *upd_log = "/private/var/root/thr0wback-update.txt"; /* (declared above too, 0.1.73) */
static const char *backup_dir = "/private/var/root/thr0wback-backup"; /* a copy of each version's .deb */
static const char *no_update = "/private/var/root/thr0wback-noupdate"; /* if it's there: no updates */
static const char *cydia_debs = "/var/cache/apt/archives";
__attribute__((unused)) static const char *const mount_at[] = {"/sbin/mount_hfs", "/usr/sbin/mount_hfs", NULL};
static const char *const need3[] = {"/sbin/launchd", "/bin/launchctl", "/usr/lib/dyld", SB_DIR "/SpringBoard", NULL};
/* iOS 3's libraries: since iOS 3.1 they are only inside dyld's shared cache, there is no
 * libSystem.B.dylib file (0.1.9 looked for one). Any one of these will do. */
#define CACHE3 "/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv"
static const char *const libs3[] = {CACHE3 "7", CACHE3 "6", "/usr/lib/libSystem.B.dylib", NULL};
static const char *const ld_dirs[] = {"/System/Library/LaunchDaemons", "/Library/LaunchDaemons", NULL};
static const char *const crash_dirs[] = {"/private/var/mobile/Library/Logs/CrashReporter", "/private/var/logs/CrashReporter", NULL};

/* ---------- report ---------- */

static char rep[24576], sum[1536];
static size_t rep_len, sum_len;
static int bad;

static void vadd(char *buf, size_t cap, size_t *len, const char *fmt, va_list ap) {
	int n;
	if (*len >= cap - 1) return;
	n = vsnprintf(buf + *len, cap - *len, fmt, ap);
	if (n > 0) *len += (size_t)n;
	if (*len > cap - 1) *len = cap - 1;
}

static void P(const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vadd(rep, sizeof rep, &rep_len, fmt, ap);
	va_end(ap);
}

static void S(const char *mark, const char *fmt, ...);
static const char *upd_log;

/* (0.1.73) the last update's own lines that say what happened: whether apt-get had MobileSubstrate (for TLS fix), its
 * errors (the first 3), the result */
static void upd_lines(void) {
	static char b[16384];
	char *s, *e;
	int fd = open(upd_log, O_RDONLY), errs = 0, subs = 0, runs = 0;
	ssize_t r;
	off_t sz;
	if (fd < 0) return;
	sz = lseek(fd, 0, SEEK_END);
	lseek(fd, sz > (off_t)sizeof b - 1 ? sz - (off_t)(sizeof b - 1) : 0, SEEK_SET);
	r = read(fd, b, sizeof b - 1);
	close(fd);
	if (r <= 0) return;
	b[r] = 0;
	s = b;
	for (e = b; (e = strstr(e, " update, ")); e++) { /* the last update only: from its first line */
		char *ls = e;
		while (ls > b && ls[-1] != '\n') ls--;
		if (!strncmp(ls, "ios3_boot ", 10)) s = ls;
	}
	for (; s && *s; s = e ? e + 1 : NULL) {
		e = strchr(s, '\n');
		if (e) *e = 0;
		if (s[0] == '$') {
			char *w = strstr(s, "(inserted, for TLS fix: ");
			runs++, subs += w != NULL;
			if (w && subs == 1) S("--", "update: apt-get %.130s", w + 1);
		}
		else if ((!strncmp(s, "Err", 3) || !strncmp(s, "W:", 2) || !strncmp(s, "E:", 2)) && errs++ < 3) S("--", "update said: %.120s", s);
		if (e) *e = '\n';
	}
	S("--", "update: apt-get ran %d times, %d with TLS fix inserted (0.1.74)", runs, subs);
}

/* (0.1.72) the update's TLS error: what TLS fix is made of (its MobileSubstrate parts, and the programs each is for, from
 * its .plist), and apt's ways to download, so the update from here can be made to use it as Cydia does. Names only */
static void tls_lines(void) {
	static const char *const dl = "/Library/MobileSubstrate/DynamicLibraries", *const am = "/usr/lib/apt/methods";
	char line[200], p[400], f[2048], c[150];
	struct dirent *e;
	size_t l = 0;
	int n = 0;
	DIR *d = opendir(dl);
	if (!d) S("--", "TLS fix: no MobileSubstrate parts here");
	else {
		while ((e = readdir(d))) {
			const char *x = e->d_name;
			if (!strcasestr(x, "tls") && !strcasestr(x, "ssl")) continue;
			n++;
			snprintf(p, sizeof p, "%s/%s", dl, x);
			if (strlen(x) > 6 && !strcmp(x + strlen(x) - 6, ".plist")) {
				int fd = open(p, O_RDONLY), k = 0, tag = 0;
				ssize_t r = fd >= 0 ? read(fd, f, sizeof f - 1) : -1;
				size_t i, o = 0;
				if (fd >= 0) close(fd);
				for (i = 0; r > 0 && i < (size_t)r && o < sizeof c - 1; i++) { /* the plist's words, its tags and spaces left out */
					char ch = f[i];
					if (ch == '<') tag = 1;
					else if (ch == '>') tag = 0, k = 1;
					else if (!tag && ch > ' ' && ch < 127) {
						if (k && o && c[o - 1] != ' ') c[o++] = ' ';
						c[o++] = ch, k = 0;
					} else if (!tag) k = 1;
				}
				c[o] = 0;
				S("--", "TLS fix part: %.40s: %.110s", x, r > 0 ? c : "(can't read)");
			} else
				S("--", "TLS fix part: %.60s", x);
		}
		closedir(d);
		if (!n) S("--", "TLS fix: no part with TLS or SSL in its name");
	}
	{ /* (0.1.74) where MobileSubstrate's loader is */
		int k;
		for (k = 0; sub_loaders[k]; k++) S("--", "loader %.90s: %s", sub_loaders[k], access(sub_loaders[k], R_OK) ? strerror(errno) : "here");
	}
	if ((d = opendir(am))) {
		line[0] = 0;
		while ((e = readdir(d)) && l < sizeof line - 30)
			if (e->d_name[0] != '.') l += (size_t)snprintf(line + l, sizeof line - l, "%s%s", l ? " " : "", e->d_name);
		closedir(d);
		S("--", "apt's ways: %.140s", line);
	}
}

static void S(const char *mark, const char *fmt, ...) { /* a summary line: "ok", "!!", "??" or "--" */
	va_list ap;
	char line[160];
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	if (!strcmp(mark, "!!")) bad = 1;
	if (sum_len < sizeof sum - 1) {
		int n = snprintf(sum + sum_len, sizeof sum - sum_len, " %s %s\n", mark, line);
		if (n > 0) sum_len += (size_t)n;
		if (sum_len > sizeof sum - 1) sum_len = sizeof sum - 1;
	}
}

/* text wrapped to the screen (at spaces when it can), at most max lines */
static void PW(const char *s, int max) {
	size_t n = strlen(s), w = W;
	int lines = 0;
	while (n && lines < max) {
		size_t take = n > w ? w : n;
		if (take < n) {
			size_t k = take;
			while (k > 12 && s[k] != ' ') k--;
			if (k > 12) take = k;
		}
		P("%s%.*s\n", lines ? " " : "", (int)take, s);
		s += take, n -= take;
		while (n && *s == ' ') s++, n--;
		lines++;
		w = W - 1;
	}
}

/* ---------- small things ---------- */

__attribute__((unused)) static uint32_t be32(const unsigned char *p) {
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static unsigned long long mb(unsigned long long b) { return (b + (1u << 19)) >> 20; }

static int in3(char *out, size_t sz, const char *rel) { /* a path inside iOS 3 */
	int n = snprintf(out, sz, "%s%s", mnt, rel);
	return n < 0 || (size_t)n >= sz ? -1 : 0;
}

static int write_all(int fd, const void *b, size_t n) {
	const char *p = b;
	while (n) {
		ssize_t w = write(fd, p, n);
		if (w < 0 && errno == EINTR) continue;
		if (w <= 0) return -1;
		p += w, n -= (size_t)w;
	}
	return 0;
}

/* the whole file (or its first cap-1 bytes), NUL-terminated; -1 if it can't be read */
static long nul_bytes; /* zero bytes the last read_file or read_tail left out (0.1.23) */

/* a file the phone was writing when it crashed or restarted can hold zero bytes where its newest lines should
 * have been: each run of them becomes one line break, so the string functions see what comes after (0.1.23) */
static size_t no_nuls(char *buf, size_t n) {
	size_t i, o = 0;
	nul_bytes = 0;
	for (i = 0; i < n; i++) {
		if (buf[i]) buf[o++] = buf[i];
		else {
			nul_bytes++;
			if (o && buf[o - 1] != '\n') buf[o++] = '\n';
		}
	}
	buf[o] = 0;
	return o;
}

static long read_file(const char *path, char *buf, size_t cap) {
	int fd = open(path, O_RDONLY);
	size_t got = 0;
	if (fd < 0) return -1;
	while (got < cap - 1) {
		ssize_t r = read(fd, buf + got, cap - 1 - got);
		if (r < 0 && errno == EINTR) continue;
		if (r <= 0) break;
		got += (size_t)r;
	}
	close(fd);
	buf[got] = 0;
	return (long)no_nuls(buf, got);
}

/* the last cap-1 bytes of a file, from the start of a line */
static long read_tail(const char *path, char *buf, size_t cap) {
	struct stat st;
	int fd = open(path, O_RDONLY);
	off_t from = 0;
	ssize_t r;
	char *nl;
	if (fd < 0) return -1;
	if (fstat(fd, &st) == 0 && st.st_size > (off_t)(cap - 1)) from = st.st_size - (off_t)(cap - 1);
	r = pread(fd, buf, cap - 1, from);
	close(fd);
	if (r < 0) return -1;
	r = (ssize_t)no_nuls(buf, (size_t)r);
	if (from && (nl = strchr(buf, '\n'))) {
		memmove(buf, nl + 1, (size_t)(buf + r - nl));
		r -= nl + 1 - buf;
	}
	return (long)r;
}

/* a file from byte off on (0.1.31: the part of iOS 3's syslog since the last start), its last cap-1 bytes at most,
 * from the start of a line; the file's end as read_tail has it if off isn't known (0) or the file is shorter now */
static long read_since(const char *path, long long off, char *buf, size_t cap) {
	struct stat st;
	int fd;
	off_t from;
	ssize_t r;
	char *nl;
	if (off <= 0 || stat(path, &st) || st.st_size < (off_t)off) return read_tail(path, buf, cap);
	if ((fd = open(path, O_RDONLY)) < 0) return -1;
	from = (off_t)off;
	if (st.st_size - from > (off_t)(cap - 1)) from = st.st_size - (off_t)(cap - 1);
	r = pread(fd, buf, cap - 1, from);
	close(fd);
	if (r < 0) return -1;
	r = (ssize_t)no_nuls(buf, (size_t)r);
	if (from > (off_t)off && (nl = strchr(buf, '\n'))) { /* (a line cut in two: from the next one) */
		memmove(buf, nl + 1, (size_t)(buf + r - nl));
		r -= nl + 1 - buf;
	}
	return (long)r;
}

/* copies a file through a temporary name, then gives it its mode and owner */
static int copy_file(const char *src, const char *dst, mode_t mode, uid_t uid, gid_t gid) {
	static unsigned char b[65536];
	char tmp[1200];
	int in, out = -1, r = -1, e = 0;
	ssize_t n;
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", dst) >= (int)sizeof tmp) return errno = ENAMETOOLONG, -1;
	if ((in = open(src, O_RDONLY)) < 0) return -1;
	unlink(tmp);
	if ((out = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto done;
	while ((n = read(in, b, sizeof b)) > 0)
		if (write_all(out, b, (size_t)n)) goto done;
	if (n < 0 || fchown(out, uid, gid) || fchmod(out, mode) || fsync(out)) goto done;
	n = close(out);
	out = -1;
	if (n || rename(tmp, dst)) goto done;
	r = 0;
done:
	e = errno;
	if (out >= 0) close(out);
	close(in);
	if (r) unlink(tmp);
	errno = e;
	return r;
}

static int auto_yes_set(void);
static int ask_yes(void) {
	char line[64];
	if (auto_yes_set()) return 1; /* (0.1.78: install asked once) */
	printf("Type yes and press return to start: ");
	if (!fgets(line, sizeof line, stdin)) return 0;
	line[strcspn(line, "\r\n")] = 0;
	return (line[0] == 'y' || line[0] == 'Y') && (line[1] == 'e' || line[1] == 'E') &&
	       (line[2] == 's' || line[2] == 'S') && !line[3];
}

static void stamp(char *out, size_t sz, time_t t) {
	struct tm tm;
	localtime_r(&t, &tm);
	strftime(out, sz, "%Y-%m-%d %H:%M:%S", &tm);
}

/* ---------- hiding device numbers ---------- */

/* (^: only where a word starts, not inside one: frameID has no MEID. Their numbers are masked anyway) */
static const char *const secret_words[] = {"serial", "^ecid", "^imei", "^meid", "udid", "uuid", "^iccid", "^imsi",
                                           "mac addr", "macaddr", "^ether", "hostname", "host name", "wifi addr",
                                           "bluetooth addr", "bt addr", "devicename", "device name",
                                           "computername", "computer name",
                                           "ssid", "join", NULL}; /* ssid, join: Wi-Fi network names */

static int hexc(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

/* the word w (any case) in line, where a word starts: after no letter, or at a capital (InfoIMEI, Ethernet; but
 * frameID has no meid, TimeID no imei, whether no ether) */
static int word_at(const char *line, const char *w) {
	const char *p;
	for (p = line; (p = strcasestr(p, w)); p++)
		if (p == line || !((p[-1] | 0x20) >= 'a' && (p[-1] | 0x20) <= 'z') || (*p >= 'A' && *p <= 'Z')) return 1;
	return 0;
}

/* (0.1.131) an IPv6 address others on the internet could know this phone by, or one made from its MAC: how long it
 * is at p, 0 if it isn't one. (::1, times like 12:34:56 and MAC addresses aren't) */
static size_t is_ip6(const char *p, size_t n) {
	size_t i, d = 0;
	int c = 0, two = 0;
	if (n < 6 || !strchr("23fF", p[0])) return 0;
	for (i = 0; i < n && (hexc((unsigned char)p[i]) || p[i] == ':'); i++) {
		if (p[i] == ':') {
			if (!c && d != 4) return 0; /* 2001:, fe80:, fd12: */
			if (i && p[i - 1] == ':') two = 1;
			c++, d = 0;
		} else if (++d > 4) return 0;
	}
	return c == 7 || (two && c >= 2) ? i : 0;
}

static int is_mac(const char *p) {
	int k;
	for (k = 0; k < 6; k++)
		if (!hexc(p[3 * k]) || !hexc(p[3 * k + 1]) || (k < 5 && p[3 * k + 2] != ':')) return 0;
	return 1;
}

/* copies text, hiding lines that name a device number and masking MAC addresses and long hex numbers */
static size_t scrub(const char *in, size_t n, char *out, size_t cap) {
	size_t i = 0, o = 0;
	while (i < n && o + 1 < cap) {
		size_t e = i, j, l;
		char line[1024];
		int hide = 0, w;
		while (e < n && in[e] != '\n') e++;
		l = e - i < sizeof line - 1 ? e - i : sizeof line - 1;
		memcpy(line, in + i, l);
		line[l] = 0;
		for (j = 0; j < l; j++)
			if (!line[j]) line[j] = ' ';
		for (w = 0; secret_words[w] && !hide; w++)
			if (secret_words[w][0] == '^' ? word_at(line, secret_words[w] + 1) : strcasestr(line, secret_words[w]) != NULL)
				hide = 1;
		if (hide) {
			const char *h = "(line hidden)";
			for (; *h && o + 1 < cap; h++) out[o++] = *h;
		} else
			for (j = i; j < e && o + 1 < cap;) {
				size_t r = j;
				if (e - j >= 17 && is_mac(in + j)) {
					const char *x = "xx:xx:xx:xx:xx:xx";
					for (; *x && o + 1 < cap; x++) out[o++] = *x;
					j += 17;
					continue;
				}
				if ((j == i || (!hexc((unsigned char)in[j - 1]) && in[j - 1] != ':')) && (l = is_ip6(in + j, e - j))) { /* (0.1.131) */
					const char *x = "(IPv6)";
					for (; *x && o + 1 < cap; x++) out[o++] = *x;
					j += l;
					continue;
				}
				while (r < e && hexc((unsigned char)in[r])) r++;
				if (r - j >= 12) {
					for (; j < r && o + 1 < cap; j++) out[o++] = '*';
					continue;
				}
				if (r == j) r = j + 1;
				for (; j < r && o + 1 < cap; j++) out[o++] = in[j] ? in[j] : ' ';
			}
		if (e < n && o + 1 < cap) out[o++] = '\n';
		i = e + 1;
	}
	out[o] = 0;
	return o;
}

/* tabs and runs of spaces become one space (crash logs pad their columns) */
static void squeeze(char *s) {
	char *o = s, *start = s;
	int sp = 0;
	for (; *s; s++) {
		if (*s == ' ' || *s == '\t') {
			sp = 1;
			continue;
		}
		if (sp && o != start) *o++ = ' ';
		sp = 0;
		*o++ = *s;
	}
	*o = 0;
}

/* ---------- #5 ---------- */

static int s2_ok;
static unsigned long long s2_files, s2_bytes;
static char s2_why[200];
static int we_mounted, dev_we_mounted;
static int repaired5; /* 1: #5's journal was replayed, 2: fsck_hfs repaired it */
static char shim_out[1024];
static char sb_res[400] = "not tested"; /* the test's sb line: ok, no: <why>, none */
#define OK_LINE "pid 1 ppid 1 list 1 env 1 out 1"
#define NO_OUT  "pid 1 ppid 1 list 1 env 1 out 0" /* all but the output: iOS 3 starts, with a warning (0.1.23) */
static char out_warn[300]; /* then: why the programs' output may not be saved (the test's "out: <why>") */

/* the helper test's output (in shim_out) and exit status: 1 if the helper works, else shim_out says why */
static int shim_verdict(int st) {
	const char *l;
	int i;
	/* the answer can come after a warning from dyld (stderr isn't buffered, the answer is) */
	out_warn[0] = 0;
	for (l = shim_out; WIFEXITED(st) && WEXITSTATUS(st) == 0 && l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
		if (!strncmp(l, OK_LINE, strlen(OK_LINE)) && strchr("\r\n", l[strlen(OK_LINE)])) {
			snprintf(shim_out, sizeof shim_out, "%s", OK_LINE);
			return 1;
		}
	for (l = shim_out; WIFEXITED(st) && WEXITSTATUS(st) == 0 && l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
		if (!strncmp(l, NO_OUT, strlen(NO_OUT)) && strchr("\r\n", l[strlen(NO_OUT)])) {
			const char *w = strstr(shim_out, "\nout: ");
			char t[sizeof out_warn];
			snprintf(t, sizeof t, "%.*s", w ? (int)strcspn(w + 6, "\r\n") : 1, w ? w + 6 : "?");
			scrub(t, strlen(t), out_warn, sizeof out_warn); /* it can show what the file got */
			out_warn[strcspn(out_warn, "\r\n")] = 0;
			snprintf(shim_out, sizeof shim_out, "%s", NO_OUT);
			return 1;
		}
	/* all of it on one line: what dyld says when it can't start a program spans 3 */
	for (i = 0; shim_out[i]; i++)
		if (shim_out[i] == '\r' || shim_out[i] == '\n') shim_out[i] = ' ';
	squeeze(shim_out);
	if (WIFEXITED(st) && WEXITSTATUS(st) == 120) snprintf(shim_out, sizeof shim_out, "chroot failed");
	else if (WIFEXITED(st) && WEXITSTATUS(st) == 121) snprintf(shim_out, sizeof shim_out, "can't start the test (exec)");
	else if (WIFSIGNALED(st)) { /* keep what it said: dyld's message comes before its crash */
		char t[sizeof shim_out];
		snprintf(t, sizeof t, "%s", shim_out);
		snprintf(shim_out, sizeof shim_out, "crashed (signal %d)%s%.360s", WTERMSIG(st), t[0] ? ": " : "", t);
	} else if (!shim_out[0]) snprintf(shim_out, sizeof shim_out, "exit %d, no output", WEXITSTATUS(st));
	return 0;
}


/* ---------- (0.1.101) iOS 2's memory requests, translated ---------- */
/* (0.1.145) iOS 1's drawing library writes small pieces of code into plain memory and runs them. The first iPhone let
 * any memory run; iOS 4 stops the program ("Bus error": SpringBoard, 18 times in 3 minutes). An iOS 1 program that
 * stops like that gets that page made runnable and goes on. What a stop asks for: 1 run, 2 write, 0 a real crash.
 * prot, maxp: the memory's, now and at most (1 read, 2 write, 4 run); mine: a page changed here before */
__attribute__((unused)) static int nx_want(int kind, int code, uint32_t pc, uint32_t at, int prot, int maxp, int mine) {
	pc &= ~1u;
	if (kind != 1 || code != 2) return 0; /* (EXC_BAD_ACCESS, KERN_PROTECTION_FAILURE) */
	if (at >= pc && at - pc < 4 && !(prot & 4) && (prot & 1) && (maxp & 4)) return 1;
	if (mine && !(prot & 2) && (maxp & 2)) return 2;
	return 0;
}
/* the same instruction again and again: no use (1: stop trying) */
__attribute__((unused)) static int nx_same(int pid, uint32_t pc) {
	static int lp, n;
	static uint32_t lpc;
	if (pid != lp || pc != lpc) {
		lp = pid, lpc = pc, n = 0;
		return 0;
	}
	return ++n > 8;
}
static unsigned long nx_runs, nx_writes, nx_no; /* pages made runnable, writable again, couldn't */
static int nx_both = -1;                       /* the kernel lets a page be both: 1 yes, 0 no, -1 not known */

/* iOS 2's libraries and its loader (dyld) ask the kernel for memory (vm_allocate, vm_protect, ...) with the old
 * 32-bit messages (3800-3899). iOS 4's kernel has no 32-bit set any more (xnu's VM32_SUPPORT is off on the phone):
 * it answers "bad message ID". So iOS 2's loader can't place a library that isn't in its shared cache (the helper:
 * "mkstringf, out of memory"). A newer loader can, but it doesn't keep r9, which iOS 2 uses for the thread.
 * So: an iOS 2 program started from here gets, as its own task port (what mach_task_self() gives it), a port of
 * ours. This thread answers the old memory messages itself by doing the same with iOS 4's calls on the real task,
 * and passes every other message on to the real task port unchanged, so the kernel answers those. Set before exec
 * (a task's "kernel port" stays across exec but for set-uid programs); forks get their real port back.
 * Nothing of iOS 4's changes: only programs this starts in iOS 2. */
#ifdef TEST
static int vmx_start(void) { return 0; }
static unsigned long vmx_done[3], vmx_adopted, vmx_nadopt, vmx_selfs;
static char vmx_lastfail[64];
static int vmx_clron;
__attribute__((unused)) static void vmx_exec(const char *path, char *const argv[], char *const env[]) { execve(path, argv, env); }
__attribute__((unused)) static void vmx_adopt(pid_t pid) { (void)pid; }
static const char *vmx_note(void) { return getenv("TEST_VMX_NOTE") ? getenv("TEST_VMX_NOTE") : "c0 s0 kept a0 p0"; }
#else
#include <pthread.h>
#define VMX_MAX 64
#define VMX_HELLO 0x7468 /* a child's hello: its real task port in, its port of ours back */
#define VMX_ADOPT 0x7469 /* (0.1.103) from iOS 2's launchd's copies: "I start a program, stopped: take it" (its pid) */
#define VMX_SELF 0x7473  /* (0.1.114) on a program's own port of ours: its real task port back (IOKit needs it) */
static unsigned long vmx_selfs;
#include <spawn.h>
#include <sys/mman.h>
static struct { mach_port_t ours, real; unsigned long ans, pass; pid_t pid; int cleared; } vmx_t[VMX_MAX];
static void L(const char *fmt, ...);
static pid_t vmx_guard;                   /* (0.1.111) the guard's pid */
static kern_return_t vmx_clr;             /* (0.1.139) the last time the libraries' place was emptied */
static unsigned long vmx_nclr;
static volatile int vmx_clron;          /* only while iOS 1's own loader runs (a newer one has libraries there) */
static unsigned long vmx_refused, vmx_wrong; /* (0.1.111) task ports refused (not an iOS 2 program's), names that changed */
/* (0.1.111) the pid of an iOS 2 program's task port; -1 if it isn't one (not a task, ios3_boot itself, the guard, pid 0 or 1) */
static pid_t vmx_task_pid(mach_port_t t) {
	int p = -1;
	if (!t || pid_for_task(t, &p) || p <= 1 || p == getpid() || (vmx_guard && p == vmx_guard)) return -1;
	return p;
}
static void vmx_bad(const char *what, int p) {
	if (vmx_refused + vmx_wrong <= 4) L("translator: %s (pid %d): left alone (0.1.111)\n", what, p);
}
static int vmx_last = -1;    /* (0.1.102) the newest child's place */
static volatile int *vmx_sh; /* (0.1.102) shared with the children: [0] the hello (0 ok, else where it failed), [1] posix_spawn's error, [2] about to start */
static char vmx_how[64];     /* (0.1.102) what the parent found after the start */
static pthread_mutex_t vmx_mu = PTHREAD_MUTEX_INITIALIZER; /* (0.1.103) the table: the translator, the adopters */
/* (0.1.158) 2.1's start: this process crashed at 8 s, in a kernel call's own code (it couldn't find the thread's own memory, as
 * 0.1.108's and 0.1.109's), and with it went the answers for all of iOS 2. So a crash in one of the three threads that
 * answer doesn't end it any more: it's written down, the thread gives back what it had locked, and goes round again */
#include <setjmp.h>
static volatile mach_port_t vmx_mu_by, xc_mu_by; /* the thread that has it */
static pthread_mutex_t xc_mu = PTHREAD_MUTEX_INITIALIZER; /* (0.1.145) the text being written: the stops' thread, the watch */
static void vmx_lock(void) { pthread_mutex_lock(&vmx_mu), vmx_mu_by = mach_thread_self(); }
static void vmx_unlock(void) { vmx_mu_by = MACH_PORT_NULL, pthread_mutex_unlock(&vmx_mu); }
static void xc_lock(void) { pthread_mutex_lock(&xc_mu), xc_mu_by = mach_thread_self(); }
static void xc_unlock(void) { xc_mu_by = MACH_PORT_NULL, pthread_mutex_unlock(&xc_mu); }
#define HEAL_N 3
static struct { const char *name; mach_port_t th; uint32_t tls; volatile int on; jmp_buf jb; } heal[HEAL_N] = {
	{.name = "translator's"}, {.name = "starts'"}, {.name = "crashes'"}};
static volatile int heals;  /* times a thread went round again */
static int heal_most = 200; /* then no more: something is really wrong */
#ifdef __arm__
static uint32_t tls_now(void) { /* where the thread's own memory is (the chip's register; its two low bits are the kernel's) */
	uint32_t v;
	__asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(v));
	return v & ~3u;
}
static void tls_put(uint32_t v) { /* what libSystem does when a thread starts */
	register uint32_t a __asm__("r0") = v;
	register uint32_t c __asm__("r3") = 2;
	register uint32_t n __asm__("r12") = 0x80000000u;
	__asm__ volatile("svc #0x80" : "+r"(a), "+r"(c), "+r"(n) : : "r1", "r2", "lr", "memory", "cc");
}
#else
static uint32_t tls_now(void) { return 0; }
static void tls_put(uint32_t v) { (void)v; }
#endif
/* the thread's first words: from here a crash in it comes back to HEAL_HERE */
static void heal_in(int i) { heal[i].tls = tls_now(), heal[i].th = mach_thread_self(); }
#define HEAL_HERE(i) (_setjmp(heal[i].jb) ? (void)heals++ : (void)0, heal[i].on = 1)
/* which of the three this thread is; -1: another one */
static int heal_who(void) {
	mach_port_t me = mach_thread_self();
	int i;
	for (i = 0; i < HEAL_N; i++)
		if (heal[i].th && heal[i].th == me) return i;
	return -1;
}
static void heal_back(int i, int sig) { /* (not back if it can't) */
	sigset_t s;
	if (i < 0 || !heal[i].on || heals >= heal_most) return;
	if (vmx_mu_by && vmx_mu_by == heal[i].th) vmx_unlock();
	if (xc_mu_by && xc_mu_by == heal[i].th) xc_unlock();
	sigemptyset(&s), sigaddset(&s, sig);
	(void)pthread_sigmask(SIG_UNBLOCK, &s, NULL);
	heal[i].on = 0;
	_longjmp(heal[i].jb, 1);
}
static unsigned long vmx_adopted, vmx_nadopt;              /* (0.1.103) launchd's programs taken, not taken */
static mach_port_t vmx_hello = MACH_PORT_NULL, vmx_set = MACH_PORT_NULL;
static pid_t vmx_pid;
static unsigned long vmx_done[3]; /* translated, passed on, not known (answered "bad message ID") */

typedef struct { mach_msg_header_t h; NDR_record_t ndr; kern_return_t ret; } vmx_rep0;
typedef struct { mach_msg_header_t h; NDR_record_t ndr; kern_return_t ret; uint32_t v; } vmx_rep1;

static void vmx_free(int i) {
	if (vmx_t[i].ours) (void)mach_port_mod_refs(mach_task_self(), vmx_t[i].ours, MACH_PORT_RIGHT_RECEIVE, -1);
	if (vmx_t[i].real) (void)mach_port_deallocate(mach_task_self(), vmx_t[i].real);
	vmx_t[i].ours = vmx_t[i].real = MACH_PORT_NULL;
}

/* a new child: its port of ours (receive here, a send right made in the answer) */
static void vmx_new(mach_msg_header_t *m) {
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; } *in = (void *)m;
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; } out;
	mach_port_t ours = MACH_PORT_NULL, nm;
	mach_port_type_t ty;
	int i, f = -1;
	pid_t tp;
	if (!(m->msgh_bits & MACH_MSGH_BITS_COMPLEX) || m->msgh_size < sizeof *in || in->b.msgh_descriptor_count != 1 ||
	    in->p.type != MACH_MSG_PORT_DESCRIPTOR || !m->msgh_remote_port) {
		mach_msg_destroy(m);
		return;
	}
	vmx_lock();
	for (i = 0; i < VMX_MAX; i++) { /* tasks that ended: their places back */
		if (vmx_t[i].real && (mach_port_type(mach_task_self(), vmx_t[i].real, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME))) vmx_free(i);
		if (!vmx_t[i].ours && f < 0) f = i;
	}
	nm = in->p.name;
	if ((tp = vmx_task_pid(nm)) < 0) vmx_refused++, vmx_bad("a hello with a port that isn't an iOS 2 program's", tp), f = -1;
	if (f < 0 || mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &ours) ||
	    mach_port_move_member(mach_task_self(), ours, vmx_set)) {
		if (ours) (void)mach_port_mod_refs(mach_task_self(), ours, MACH_PORT_RIGHT_RECEIVE, -1);
		(void)mach_port_deallocate(mach_task_self(), nm);
		ours = MACH_PORT_NULL;
	} else
		vmx_t[f].ours = ours, vmx_t[f].real = nm, vmx_t[f].pid = tp, vmx_t[f].ans = vmx_t[f].pass = 0, vmx_t[f].cleared = 0, vmx_last = f;
	vmx_unlock();
	memset(&out, 0, sizeof out);
	out.h.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m->msgh_bits), 0) | MACH_MSGH_BITS_COMPLEX;
	out.h.msgh_size = sizeof out;
	out.h.msgh_remote_port = m->msgh_remote_port;
	out.h.msgh_id = VMX_HELLO + 100;
	out.b.msgh_descriptor_count = 1;
	out.p.name = ours;
	out.p.disposition = MACH_MSG_TYPE_MAKE_SEND;
	out.p.type = MACH_MSG_PORT_DESCRIPTOR;
	if (mach_msg(&out.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof out, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL))
		(void)mach_port_deallocate(mach_task_self(), m->msgh_remote_port);
}

/* an old memory message on the real task t: the answer in r (its size), 0 if this one isn't known */
static mach_msg_size_t vmx_do(mach_port_t t, mach_msg_header_t *m, char *r) {
	uint32_t *a = (uint32_t *)((char *)m + sizeof(mach_msg_header_t) + sizeof(NDR_record_t)); /* the words after NDR */
	mach_msg_size_t need, sz = sizeof(vmx_rep0);
	vmx_rep1 *o = (vmx_rep1 *)r;
	kern_return_t k;
	int cplx = (m->msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	switch (m->msgh_id) {
	case 3801: need = 12; break; /* vm_allocate: address, size, flags */
	case 3802: need = 8; break;  /* vm_deallocate: address, size */
	case 3803: need = 16; break; /* vm_protect: address, size, set_maximum, new_protection */
	case 3804: case 3808: case 3809: case 3810: case 3811: need = 12; break;
	case 3805: need = 8; break;  /* vm_read: address, size */
	case 3800: case 3824: need = 12; break; /* vm_region(_64): address, flavor, infoCnt */
	case 3807: need = 0; break;  /* vm_write: its data comes as a descriptor */
	default: return 0;
	}
	if (m->msgh_id != 3807 && (cplx || m->msgh_size < sizeof(mach_msg_header_t) + sizeof(NDR_record_t) + need)) return 0;
	memset(r, 0, sizeof(vmx_rep1));
	switch (m->msgh_id) {
	case 3801: {
		vm_address_t ad = a[0];
		k = vm_allocate(t, &ad, a[1], (int)a[2]);
		if (!k) o->v = (uint32_t)ad, sz = sizeof(vmx_rep1);
		break;
	}
	case 3802: k = vm_deallocate(t, a[0], a[1]); break;
	case 3803: k = vm_protect(t, a[0], a[1], (boolean_t)a[2], (vm_prot_t)a[3]); break;
	case 3804: k = vm_inherit(t, a[0], a[1], (vm_inherit_t)a[2]); break;
	case 3808: k = vm_copy(t, a[0], a[1], a[2]); break;
	case 3809: {
		vm_size_t got = 0;
		k = vm_read_overwrite(t, a[0], a[1], a[2], &got);
		if (!k) o->v = (uint32_t)got, sz = sizeof(vmx_rep1);
		break;
	}
	case 3810: k = vm_msync(t, a[0], a[1], (vm_sync_t)a[2]); break;
	case 3811: k = vm_behavior_set(t, a[0], a[1], (vm_behavior_t)a[2]); break;
	case 3805: { /* vm_read: the data goes back as a descriptor (ours, freed by the send) */
		struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_ool_descriptor_t d; NDR_record_t ndr; uint32_t cnt; } *x = (void *)r;
		vm_offset_t data = 0;
		mach_msg_type_number_t cnt = 0;
		k = vm_read(t, a[0], a[1], &data, &cnt);
		if (k) break;
		memset(x, 0, sizeof *x);
		x->h.msgh_bits = MACH_MSGH_BITS_COMPLEX;
		x->b.msgh_descriptor_count = 1;
		x->d.address = (void *)data, x->d.size = cnt, x->d.deallocate = TRUE;
		x->d.copy = MACH_MSG_VIRTUAL_COPY, x->d.type = MACH_MSG_OOL_DESCRIPTOR;
		x->ndr = NDR_record, x->cnt = cnt;
		return sizeof *x;
	}
	case 3800: case 3824: { /* vm_region(_64): object name (none), address, size, info */
		struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; NDR_record_t ndr;
		         uint32_t ad, size, cnt, info[16]; } *x = (void *)r;
		vm_address_t ad = a[0];
		vm_size_t size = 0;
		mach_msg_type_number_t cnt = a[2] > 16 ? 16 : a[2];
		mach_port_t on = MACH_PORT_NULL;
		uint32_t info[16];
		memset(info, 0, sizeof info);
		k = m->msgh_id == 3800 ? vm_region(t, &ad, &size, (vm_region_flavor_t)a[1], (vm_region_info_t)info, &cnt, &on)
		                       : vm_region_64(t, &ad, &size, (vm_region_flavor_t)a[1], (vm_region_info_t)info, &cnt, &on);
		if (k) break;
		if (cnt > 16) cnt = 16;
		memset(x, 0, sizeof *x);
		x->h.msgh_bits = MACH_MSGH_BITS_COMPLEX;
		x->b.msgh_descriptor_count = 1;
		x->p.name = on, x->p.disposition = MACH_MSG_TYPE_MOVE_SEND, x->p.type = MACH_MSG_PORT_DESCRIPTOR;
		x->ndr = NDR_record, x->ad = (uint32_t)ad, x->size = (uint32_t)size, x->cnt = cnt;
		memcpy(x->info, info, cnt * 4);
		return (mach_msg_size_t)(sizeof *x - (16 - cnt) * 4);
	}
	case 3807: { /* vm_write: descriptor (data), NDR, address, dataCnt */
		struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_ool_descriptor_t d; NDR_record_t ndr; uint32_t ad, cnt; } *x = (void *)m;
		if (!cplx || m->msgh_size < sizeof *x || x->b.msgh_descriptor_count != 1 || x->d.type != MACH_MSG_OOL_DESCRIPTOR) return 0;
		k = vm_write(t, x->ad, (vm_offset_t)x->d.address, x->d.size);
		if (x->d.address && x->d.size) (void)vm_deallocate(mach_task_self(), (vm_address_t)x->d.address, x->d.size);
		x->b.msgh_descriptor_count = 0; /* (freed) */
		break;
	}
	default: return 0;
	}
	o->ret = k;
	return sz;
}

static int vmx_enqueue(pid_t pid);
static void *vmx_qrun(void *arg);
#define VMX_QN 64
static struct { pid_t pid; int tries; } vmx_q[VMX_QN]; /* (0.1.112) launchd's programs to take */
static mach_port_t vmx_thr; /* (0.1.106) the translator's thread, for the stall watcher */
/* (0.1.158) a message whose answer was never sent (this thread crashed on it): "the server died", so the asker doesn't wait
 * for ever */
static struct { mach_port_t to; mach_msg_bits_t b; mach_msg_id_t id; } vmx_owed;
static void vmx_sorry(void) {
	vmx_rep0 z;
	mach_port_t to = vmx_owed.to;
	vmx_owed.to = MACH_PORT_NULL;
	if (!to) return;
	memset(&z, 0, sizeof z);
	z.h.msgh_bits = MACH_MSGH_BITS(vmx_owed.b, 0), z.h.msgh_size = sizeof z;
	z.h.msgh_remote_port = to, z.h.msgh_id = vmx_owed.id + 100;
	z.ndr = NDR_record, z.ret = MIG_SERVER_DIED;
	(void)mach_msg(&z.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof z, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
}
static void *vmx_main(void *arg) {
	static char rbuf[16384 + 512];
	static char ans[512];
	static char *buf = rbuf; /* (0.1.158: static, a crash in here goes round again) */
	static mach_msg_size_t cap = sizeof rbuf;
	(void)arg;
	vmx_thr = mach_thread_self();
	heal_in(0);
	HEAL_HERE(0);
	vmx_sorry();
	for (;;) {
		mach_msg_header_t *m = (mach_msg_header_t *)buf;
		mach_msg_return_t r = mach_msg(m, MACH_RCV_MSG | MACH_RCV_LARGE, 0, cap, vmx_set, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
		mach_port_t real = MACH_PORT_NULL;
		int i, e = -1, rp = -1;
		vmx_owed.to = MACH_PORT_NULL;
		if (!r) vmx_owed.b = MACH_MSGH_BITS_REMOTE(m->msgh_bits), vmx_owed.id = m->msgh_id, vmx_owed.to = m->msgh_remote_port;
		if (r == MACH_RCV_TOO_LARGE) { /* a big one: room for it, then again */
			mach_msg_size_t want = m->msgh_size + 512;
			char *nb = want > cap ? malloc(want) : NULL;
			if (nb) {
				if (buf != rbuf) free(buf);
				buf = nb, cap = want;
			}
			if (!nb) {
				(void)mach_msg(m, MACH_RCV_MSG, 0, cap, vmx_set, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL); /* (dropped) */
				mach_msg_destroy(m);
			}
			continue;
		}
		if (r) {
			usleep(10000);
			continue;
		}
		if (m->msgh_local_port == vmx_hello) {
			if (m->msgh_id == VMX_HELLO) vmx_new(m);
			else if (m->msgh_id == VMX_ADOPT && !(m->msgh_bits & MACH_MSGH_BITS_COMPLEX) &&
			         m->msgh_size >= sizeof(mach_msg_header_t) + sizeof(NDR_record_t) + 4) { /* (0.1.103) */
				int pid = *(int *)((char *)m + sizeof(mach_msg_header_t) + sizeof(NDR_record_t));
				if (pid <= 1 || !vmx_enqueue(pid)) vmx_nadopt++; /* (0.1.112: one adopter thread, a list) */
				mach_msg_destroy(m);
			} else
				mach_msg_destroy(m);
			continue;
		}
		vmx_lock();
		for (i = 0; i < VMX_MAX; i++)
			if (vmx_t[i].ours && vmx_t[i].ours == m->msgh_local_port) {
				real = vmx_t[i].real, e = i, rp = vmx_t[i].pid;
				break;
			}
		vmx_unlock();
		if (real) { /* (0.1.111) still the same program's task? (never ios3_boot's own, nor another one's) */
			int p = -1;
			if (pid_for_task(real, &p) || p != rp || vmx_task_pid(real) < 0) {
				vmx_wrong++, vmx_bad("a task port that changed", p);
				real = MACH_PORT_NULL;
			}
		}
		if (!real) { /* nobody to pass it to: "the server died" to the asker, so it doesn't wait for ever (0.1.111) */
			mach_port_t rq = m->msgh_remote_port;
			mach_msg_bits_t rb = MACH_MSGH_BITS_REMOTE(m->msgh_bits);
			mach_msg_id_t id = m->msgh_id;
			m->msgh_remote_port = MACH_PORT_NULL, m->msgh_bits &= ~MACH_MSGH_BITS_REMOTE_MASK;
			mach_msg_destroy(m);
			if (rq) {
				vmx_rep0 *z = (vmx_rep0 *)ans;
				memset(z, 0, sizeof *z);
				z->h.msgh_bits = MACH_MSGH_BITS(rb, 0), z->h.msgh_size = sizeof *z;
				z->h.msgh_remote_port = rq, z->h.msgh_id = id + 100;
				z->ndr = NDR_record, z->ret = MIG_SERVER_DIED;
				if (mach_msg(&z->h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof *z, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL))
					(void)mach_port_deallocate(mach_task_self(), rq);
			}
			continue;
		}
		if (m->msgh_id == VMX_SELF && !(m->msgh_bits & MACH_MSGH_BITS_COMPLEX)) { /* (0.1.114) its real task port, for IOKit */
			struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; } *z = (void *)ans;
			mach_port_t rq = m->msgh_remote_port;
			if (!rq) continue;
			memset(z, 0, sizeof *z);
			z->h.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m->msgh_bits), 0) | MACH_MSGH_BITS_COMPLEX;
			z->h.msgh_size = sizeof *z, z->h.msgh_remote_port = rq, z->h.msgh_id = m->msgh_id + 100;
			z->b.msgh_descriptor_count = 1;
			z->p.name = real, z->p.disposition = MACH_MSG_TYPE_COPY_SEND, z->p.type = MACH_MSG_PORT_DESCRIPTOR;
			if (mach_msg(&z->h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof *z, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL))
				(void)mach_port_deallocate(mach_task_self(), rq);
			else
				vmx_selfs++;
			continue;
		}
		if (m->msgh_id >= 3800 && m->msgh_id < 3900) { /* the old memory set: answered here */
			mach_msg_size_t n;
			if (vmx_clron && m->msgh_id == 3801 && !vmx_t[e].cleared && m->msgh_size >= sizeof(mach_msg_header_t) + sizeof(NDR_record_t) + 12) {
				/* (0.1.139) iOS 4's kernel keeps 30000000-40000000 for a shared cache, which iOS 1 doesn't have: iOS 1's
				 * libraries live there. Emptied once, at its first library (nothing of its own is there yet) */
				uint32_t *w = (uint32_t *)((char *)m + sizeof(mach_msg_header_t) + sizeof(NDR_record_t));
				if (!(w[2] & 1) && w[0] >= 0x30000000u && w[0] < 0x40000000u) {
					vmx_t[e].cleared = 1;
					vmx_clr = vm_deallocate(real, 0x30000000, 0x10000000);
					vmx_nclr++;
				}
			}
			n = vmx_do(real, m, ans);
			mach_msg_header_t *o = (mach_msg_header_t *)ans;
			if (!n) { /* not one of ours: what the kernel says now */
				vmx_rep0 *e = (vmx_rep0 *)ans;
				memset(e, 0, sizeof *e);
				e->ret = MIG_BAD_ID, n = sizeof *e;
				vmx_done[2]++;
			} else
				vmx_done[0]++, vmx_t[e].ans++;
			if (m->msgh_bits & MACH_MSGH_BITS_COMPLEX) mach_msg_destroy(m); /* (vm_write's data is already freed) */
			if (!m->msgh_remote_port) continue; /* nobody to answer */
			if (o->msgh_bits & MACH_MSGH_BITS_COMPLEX) /* vm_read, vm_region: their NDR is after the descriptor */
				o->msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m->msgh_bits), 0) | MACH_MSGH_BITS_COMPLEX;
			else {
				((vmx_rep0 *)ans)->ndr = NDR_record;
				o->msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m->msgh_bits), 0);
			}
			o->msgh_size = n;
			o->msgh_remote_port = m->msgh_remote_port;
			o->msgh_local_port = MACH_PORT_NULL;
			o->msgh_id = m->msgh_id + 100;
			if (mach_msg(o, MACH_SEND_MSG | MACH_SEND_TIMEOUT, n, 0, MACH_PORT_NULL, 2000, MACH_PORT_NULL)) {
				if (o->msgh_bits & MACH_MSGH_BITS_COMPLEX) mach_msg_destroy(o);
				else (void)mach_port_deallocate(mach_task_self(), m->msgh_remote_port);
			}
			continue;
		}
		{ /* everything else: on to the real task port, the answer straight back to the asker */
			mach_msg_bits_t b = m->msgh_bits;
			mach_port_t reply = m->msgh_remote_port;
			if (b & MACH_MSGH_BITS_COMPLEX) { /* what came in moves on, memory freed by the send */
				mach_msg_body_t *bd = (mach_msg_body_t *)(m + 1);
				mach_msg_descriptor_t *d = (mach_msg_descriptor_t *)(bd + 1);
				mach_msg_size_t k;
				for (k = 0; k < bd->msgh_descriptor_count; k++, d++)
					if (d->type.type == MACH_MSG_OOL_DESCRIPTOR || d->type.type == MACH_MSG_OOL_VOLATILE_DESCRIPTOR) d->out_of_line.deallocate = TRUE;
					else if (d->type.type == MACH_MSG_OOL_PORTS_DESCRIPTOR) d->ool_ports.deallocate = TRUE;
			}
			m->msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, reply ? MACH_MSGH_BITS_REMOTE(b) : 0) | (b & MACH_MSGH_BITS_COMPLEX);
			m->msgh_remote_port = real;
			m->msgh_local_port = reply;
			r = mach_msg(m, MACH_SEND_MSG | MACH_SEND_TIMEOUT, m->msgh_size, 0, MACH_PORT_NULL, 2000, MACH_PORT_NULL);
			if (r) {
				m->msgh_bits = MACH_MSGH_BITS(0, reply ? MACH_MSGH_BITS_REMOTE(b) : 0) | (b & MACH_MSGH_BITS_COMPLEX);
				m->msgh_remote_port = MACH_PORT_NULL;
				mach_msg_destroy(m);
				if (r == MACH_SEND_INVALID_DEST) {
					vmx_lock();
					for (i = 0; i < VMX_MAX; i++)
						if (vmx_t[i].real == real) vmx_free(i);
					vmx_unlock();
				}
			} else
				vmx_done[1]++, vmx_t[e].pass++;
		}
	}
	return NULL;
}

/* the translator in this process (again after a fork: ports and threads don't go across), its hello port
 * registered so children have it. 0 = running */
static int vmx_start(void) {
	pthread_t th;
	mach_port_t reg[1];
	if (vmx_pid == getpid()) return 0;
	memset(vmx_t, 0, sizeof vmx_t);
	vmx_last = -1;
	if (!vmx_sh) {
		void *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
		if (m != MAP_FAILED) vmx_sh = m;
	}
	if (vmx_sh) vmx_sh[0] = -1, vmx_sh[1] = 0, vmx_sh[2] = 0;
	vmx_hello = vmx_set = MACH_PORT_NULL;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_PORT_SET, &vmx_set) ||
	    mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &vmx_hello) ||
	    mach_port_insert_right(mach_task_self(), vmx_hello, vmx_hello, MACH_MSG_TYPE_MAKE_SEND) ||
	    mach_port_move_member(mach_task_self(), vmx_hello, vmx_set))
		return -1;
	reg[0] = vmx_hello;
	if (mach_ports_register(mach_task_self(), reg, 1)) return -1;
	if (pthread_create(&th, NULL, vmx_main, NULL)) return -1;
	pthread_detach(th);
	memset(vmx_q, 0, sizeof vmx_q); /* (0.1.112) */
	if (!pthread_create(&th, NULL, vmx_qrun, NULL)) pthread_detach(th);
	vmx_pid = getpid();
	return 0;
}

/* in a child, before it starts an iOS 2 program: its task port becomes a port of ours. 0 = done */
__attribute__((unused)) static int vmx_child(void) {
	mach_port_array_t ports = NULL;
	mach_msg_type_number_t n = 0;
	mach_port_t hello, rp = MACH_PORT_NULL, ours, x = MACH_PORT_NULL;
	mach_msg_return_t r;
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; } q;
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; mach_msg_trailer_t t; } a;
	if (mach_ports_lookup(mach_task_self(), &ports, &n) || n < 1 || !(hello = ports[0])) return 1;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp)) return 2;
	memset(&q, 0, sizeof q);
	q.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE) | MACH_MSGH_BITS_COMPLEX;
	q.h.msgh_size = sizeof q;
	q.h.msgh_remote_port = hello;
	q.h.msgh_local_port = rp;
	q.h.msgh_id = VMX_HELLO;
	q.b.msgh_descriptor_count = 1;
	q.p.name = mach_task_self(), q.p.disposition = MACH_MSG_TYPE_COPY_SEND, q.p.type = MACH_MSG_PORT_DESCRIPTOR;
	memset(&a, 0, sizeof a);
	if ((r = mach_msg(&q.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT, sizeof q, sizeof a, rp, 3000, MACH_PORT_NULL)))
		return 3;
	if (a.h.msgh_id != VMX_HELLO + 100 || !(a.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || a.b.msgh_descriptor_count != 1 || !(ours = a.p.name))
		return 4;
	if (task_set_special_port(mach_task_self(), TASK_KERNEL_PORT, ours)) return 5;
	if (task_get_special_port(mach_task_self(), TASK_KERNEL_PORT, &x) || x != ours) return 6;
	return 0;
}

/* (0.1.102) a child starts an iOS 2 program: stopped at its first instruction (posix_spawn in place), so the
 * parent can check its task port is still ours and set it if the start replaced it (iOS 4 may: its security
 * policies can count every start as a change of rights) */
static void vmx_exec(const char *path, char *const argv[], char *const env[]) {
	posix_spawnattr_t at;
	int e;
	if (vmx_sh) vmx_sh[0] = 0, vmx_sh[1] = 0; /* (0.1.103: no hello before; the parent does it all after) */
	if (!posix_spawnattr_init(&at) && !posix_spawnattr_setflags(&at, POSIX_SPAWN_SETEXEC | POSIX_SPAWN_START_SUSPENDED)) {
		if (vmx_sh) vmx_sh[2] = 1;
		e = posix_spawn(NULL, path, NULL, &at, argv, env);
		if (vmx_sh) vmx_sh[1] = e, vmx_sh[2] = 0;
	}
	execve(path, argv, env);
}

static int proc_stopped(pid_t pid) {
	struct kinfo_proc k;
	size_t n = sizeof k;
	int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
	memset(&k, 0, sizeof k);
	return !sysctl(mib, 4, &k, &n, NULL, 0) && n == sizeof k && k.kp_proc.p_stat == 4; /* SSTOP */
}

/* (0.1.110) 0.1.108 and 0.1.109 died in the adopter threads' usleep, where it sets errno: these use kernel
 * calls that don't set it */
static int proc_alive(pid_t pid) {
	struct kinfo_proc k;
	size_t n = sizeof k;
	int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
	memset(&k, 0, sizeof k);
	return !sysctl(mib, 4, &k, &n, NULL, 0) && n == sizeof k && k.kp_proc.p_pid == pid;
}
static void nap_ms(unsigned ms) {
	static uint32_t per_ms;
	if (!per_ms) {
		mach_timebase_info_data_t tb = {0, 0};
		(void)mach_timebase_info(&tb);
		per_ms = tb.numer ? (uint32_t)(1e6 * (double)tb.denom / (double)tb.numer) : 24000;
		if (!per_ms) per_ms = 24000;
	}
	(void)mach_wait_until(mach_absolute_time() + (uint64_t)per_ms * ms);
}

/* (0.1.103) a place in the table for task t (its task port, ours from now): the port of ours, NULL if none */
static mach_port_t vmx_place(mach_port_t t) {
	mach_port_t ours = MACH_PORT_NULL;
	mach_port_type_t ty;
	int i, f = -1;
	pid_t tp = vmx_task_pid(t);
	if (tp < 0) {
		vmx_refused++, vmx_bad("a program to take that isn't an iOS 2 program", tp);
		return MACH_PORT_NULL;
	}
	vmx_lock();
	for (i = 0; i < VMX_MAX; i++) { /* tasks that ended: their places back */
		if (vmx_t[i].real && (mach_port_type(mach_task_self(), vmx_t[i].real, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME))) vmx_free(i);
		if (!vmx_t[i].ours && f < 0) f = i;
	}
	if (f >= 0 && !mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &ours) &&
	    !mach_port_move_member(mach_task_self(), ours, vmx_set))
		vmx_t[f].ours = ours, vmx_t[f].real = t, vmx_t[f].pid = tp, vmx_t[f].ans = vmx_t[f].pass = 0, vmx_t[f].cleared = 0, vmx_last = f;
	else {
		if (ours) (void)mach_port_mod_refs(mach_task_self(), ours, MACH_PORT_RIGHT_RECEIVE, -1);
		ours = MACH_PORT_NULL;
	}
	vmx_unlock();
	return ours;
}

/* (0.1.145) a stop's task port is the program's own one, so a port of ours: the real one and its pid */
__attribute__((unused)) static mach_port_t vmx_real(mach_port_t x, int *pid) {
	mach_port_t t = MACH_PORT_NULL;
	int i;
	vmx_lock();
	for (i = 0; i < VMX_MAX && !t; i++)
		if (x && vmx_t[i].ours && (vmx_t[i].ours == x || vmx_t[i].real == x)) t = vmx_t[i].real, *pid = vmx_t[i].pid;
	vmx_unlock();
	return t;
}
static int vmx_ours(mach_port_t x) {
	int i, r = 0;
	vmx_lock();
	for (i = 0; i < VMX_MAX && !r; i++) r = x && vmx_t[i].ours == x;
	vmx_unlock();
	return r;
}

/* (0.1.102) wait for the child to stop at its start, make sure its task port is ours, let it go. flagged: a child
 * of this process (it says in vmx_sh when it is about to start); else one of iOS 2's launchd's (0.1.103). 1 = ours */
static int vmx_settle(pid_t pid, mach_port_t t, char *how, size_t hsz);
static int vmx_take(pid_t pid, int flagged, char *how, size_t hsz) {
	mach_port_t t = MACH_PORT_NULL;
	kern_return_t k = 0;
	int i, tfp = 1, stopped = 0;
	snprintf(how, hsz, "not stopped");
	for (i = 0; i < 3000; i++) { /* (3 s) */
		struct task_basic_info bi;
		mach_msg_type_number_t n = TASK_BASIC_INFO_COUNT;
		if (!proc_alive(pid)) {
			snprintf(how, hsz, "ended first");
			return 0;
		}
		if (!flagged || (vmx_sh && vmx_sh[2])) {
			if (tfp && (k = task_for_pid(mach_task_self(), pid, &t))) tfp = 0;
			if (tfp) {
				if (!task_info(t, TASK_BASIC_INFO, (task_info_t)&bi, &n) && bi.suspend_count > 0) {
					stopped = 1;
					break;
				}
				(void)mach_port_deallocate(mach_task_self(), t), t = MACH_PORT_NULL;
			} else if (proc_stopped(pid)) {
				stopped = 1;
				break;
			}
		}
		nap_ms(1);
	}
	if (!stopped) { /* (never left stopped) */
		(void)kill(pid, SIGCONT);
		return 0;
	}
	if (!tfp) {
		snprintf(how, hsz, "no task_for_pid (%x)", k);
		(void)kill(pid, SIGCONT);
		return 0;
	}
	return vmx_settle(pid, t, how, hsz);
}

/* (0.1.112) a program stopped at its start, its task port t (ours to keep or give back): its task port made ours, let go */
static void xc_adopt(mach_port_t t);
static int vmx_settle(pid_t pid, mach_port_t t, char *how, size_t hsz) {
	mach_port_t x = MACH_PORT_NULL;
	kern_return_t k;
	int ok = 0;
	xc_adopt(t); /* (0.1.144) */
	if (!task_get_special_port(t, TASK_KERNEL_PORT, &x) && vmx_ours(x)) {
		int i;
		snprintf(how, hsz, "kept");
		vmx_lock();
		for (i = 0; i < VMX_MAX; i++)
			if (vmx_t[i].ours == x) vmx_t[i].cleared = 0; /* (0.1.141) another program now: its libraries' place again */
		vmx_unlock();
		(void)mach_port_deallocate(mach_task_self(), x);
		(void)mach_port_deallocate(mach_task_self(), t);
		ok = 1;
	} else {
		mach_port_t ours;
		if (x) (void)mach_port_deallocate(mach_task_self(), x);
		if (!(ours = vmx_place(t)) || mach_port_insert_right(mach_task_self(), ours, ours, MACH_MSG_TYPE_MAKE_SEND)) {
			snprintf(how, hsz, "no port");
			if (!ours) (void)mach_port_deallocate(mach_task_self(), t); /* (else the table has it) */
		} else {
			k = task_set_special_port(t, TASK_KERNEL_PORT, ours);
			(void)mach_port_deallocate(mach_task_self(), ours); /* (our extra send right) */
			snprintf(how, hsz, k ? "set after start failed (%x)" : "set after start", k);
			ok = !k;
		}
	}
	(void)kill(pid, SIGCONT);
	return ok;
}

static void vmx_adopt(pid_t pid) {
	(void)vmx_take(pid, 1, vmx_how, sizeof vmx_how);
	if (vmx_sh) vmx_sh[2] = 0;
}

static char vmx_lastfail[64]; /* (0.1.103) why the last of launchd's programs wasn't taken */

/* (0.1.112) launchd's programs to take: one thread for all of them (0.1.103-0.1.111 made a thread for each, and
 * one of those threads kept crashing at 12-14 s) */
static int vmx_enqueue(pid_t pid) {
	int i, ok = 0;
	vmx_lock();
	for (i = 0; i < VMX_QN && !ok; i++)
		if (!vmx_q[i].pid) vmx_q[i].pid = pid, vmx_q[i].tries = 0, ok = 1;
	vmx_unlock();
	return ok;
}
static void vmx_fail(const char *how) {
	vmx_nadopt++;
	snprintf(vmx_lastfail, sizeof vmx_lastfail, "%s", how);
}
/* one look at a program: 1 = done with it */
static int vmx_qstep(pid_t pid, int *tries) {
	struct task_basic_info bi;
	mach_msg_type_number_t n = TASK_BASIC_INFO_COUNT;
	mach_port_t t = MACH_PORT_NULL;
	kern_return_t k;
	char how[64];
	if (!proc_alive(pid)) {
		vmx_fail("ended first");
		return 1;
	}
	if (++*tries > 3000) { /* (about 3 s) */
		(void)kill(pid, SIGCONT);
		vmx_fail("not stopped");
		return 1;
	}
	if ((k = task_for_pid(mach_task_self(), pid, &t))) {
		if (!proc_stopped(pid)) return 0;
		snprintf(how, sizeof how, "no task_for_pid (%x)", k);
		(void)kill(pid, SIGCONT);
		vmx_fail(how);
		return 1;
	}
	if (task_info(t, TASK_BASIC_INFO, (task_info_t)&bi, &n) || bi.suspend_count <= 0) {
		(void)mach_port_deallocate(mach_task_self(), t);
		return 0;
	}
	if (vmx_settle(pid, t, how, sizeof how)) vmx_adopted++;
	else vmx_fail(how);
	return 1;
}
static void *vmx_qrun(void *arg) {
	(void)arg;
	heal_in(1);
	HEAL_HERE(1);
	for (;;) {
		int i, busy = 0;
		for (i = 0; i < VMX_QN; i++) {
			pid_t pid;
			vmx_lock();
			pid = vmx_q[i].pid;
			vmx_unlock();
			if (!pid) continue;
			busy = 1;
			if (vmx_qstep(pid, &vmx_q[i].tries)) {
				vmx_lock();
				vmx_q[i].pid = 0;
				vmx_unlock();
			}
		}
		nap_ms(busy ? 1 : 5);
	}
	return NULL;
}

static const char *vmx_note(void) {
	static char b[300];
	int f = vmx_last, bl;
	bl = snprintf(b, sizeof b, "hello %d, spawn %d, %s, answered %lu, passed %lu, refused %lu, changed %lu", vmx_sh ? vmx_sh[0] : -1,
	         vmx_sh ? vmx_sh[1] : -1, vmx_how, f >= 0 ? vmx_t[f].ans : 0, f >= 0 ? vmx_t[f].pass : 0, vmx_refused, vmx_wrong);
	if (os1 && bl > 0 && bl < (int)sizeof b) snprintf(b + bl, sizeof b - (size_t)bl, ", libraries' place emptied %lu (%x)", vmx_nclr, vmx_clr);
	return b;
}
#endif

#ifdef TEST
static int step2_ok(void) {
	s2_files = 16192, s2_bytes = 507510784;
	if (getenv("TEST_BAD_P5")) return 0;
	if (getenv("TEST_NO_STEP2") && access(step2_file, F_OK)) { /* (0.1.78: until install's made-up step 2 writes it) */
		snprintf(s2_why, sizeof s2_why, "no step 2 record");
		return 0;
	}
	return 1;
}
static int tdirty = -1; /* TEST_DIRTY: #5 wasn't closed properly, until a read-write mount or fsck */
static int mount5(int rw, char *err, size_t esz) {
	if (os2 || os3f) { /* (0.1.93) iOS 2's folder (0.1.148: iOS 3's): nothing to mount */
		char p[1100];
		struct stat st;
		(void)rw;
		if (in3(p, sizeof p, "/sbin/launchd") || stat(p, &st)) return snprintf(err, esz, "%s's folder isn't there: install it", os_name), -1;
		return 0;
	}
	if (tdirty < 0) tdirty = getenv("TEST_DIRTY") != NULL;
	if (getenv("TEST_MOUNT_FAIL") || (tdirty && (!rw || getenv("TEST_RW_FAIL"))))
		return snprintf(err, esz, "mount_hfs: exit 1"), -1;
	if (rw) tdirty = 0;
	if (mkdir(mnt, 0755) && errno != EEXIST) return snprintf(err, esz, "mkdir %s: %s", mnt, strerror(errno)), -1;
	we_mounted = 1;
	return 0;
}
static void unmount5(void) { we_mounted = 0; }
static int space5(unsigned long long *fr, unsigned long long *all) { /* TEST_FREE_MB: made-up room on #5 */
	*fr = (getenv("TEST_FREE_MB") ? strtoull(getenv("TEST_FREE_MB"), NULL, 10) : 61ull) << 20;
	*all = 600ull << 20;
	return 0;
}
static int fsck5(void) {
	if (getenv("TEST_FSCK_FAIL")) return 8;
	tdirty = 0;
	return 0;
}
static int dev_up(char *err, size_t esz) {
	if (getenv("TEST_DEV_FAIL")) return snprintf(err, esz, "devfs on iOS 3's /dev: test"), -1;
	dev_we_mounted = 1;
	return 0;
}
static void dev_down(void) { dev_we_mounted = 0; }
static int shim_test(void) {
	char p[1100];
	if (in3(p, sizeof p, SHIM_IN) || access(p, F_OK) || in3(p, sizeof p, TEST_IN) || access(p, F_OK)) {
		snprintf(shim_out, sizeof shim_out, "exit 121: can't start the test");
		return 0;
	}
	if (getenv("TEST_CHIP")) { /* a loader like 2.1's: only its programs with this phone's chip */
		unsigned char h[12] = {0};
		int fd = open(p, O_RDONLY);
		if (fd >= 0) (void)!read(fd, h, 12), close(fd);
		if (h[8] != 9) return snprintf(shim_out, sizeof shim_out, "dyld: main executable not a known format"), shim_verdict(5);
	}
	if (getenv("TEST_SHIM_OUT") && !(bind_now && getenv("TEST_BIND_OK")) && !(getenv("TEST_DYLD_OK") && dyld_now && strstr(dyld_now, getenv("TEST_DYLD_OK")))) { /* TEST_DYLD_OK: passes with that loader */ /* made-up output; TEST_SHIM_ST: the wait status (a signal number = killed by it); TEST_BIND_OK: passes when bound at start */
		snprintf(shim_out, sizeof shim_out, "%s", getenv("TEST_SHIM_OUT"));
		return shim_verdict(getenv("TEST_SHIM_ST") ? atoi(getenv("TEST_SHIM_ST")) : 0);
	}
	{
		char p[1100];
		snprintf(sb_res, sizeof sb_res, "%s", in3(p, sizeof p, SB_IN) || access(p, R_OK) ? "none" : getenv("TEST_SB") ? getenv("TEST_SB") : "ok");
	}
	snprintf(shim_out, sizeof shim_out, "%s", getenv("TEST_SHIM_FAIL") ? "pid 1 ppid 0 list 0 env 1 out 0" : OK_LINE);
	return !getenv("TEST_SHIM_FAIL");
}
#else
static int run(const char *const argv[]) {
	int st;
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}

static const char *find_tool(const char *const *at) {
	for (; *at; at++)
		if (access(*at, X_OK) == 0) return *at;
	return NULL;
}

/* step 2 filled #5: its record names #5's volume by its creation date */
static int step2_ok(void) {
	FILE *f = fopen(step2_file, "r");
	unsigned long created = 0;
	unsigned char *b = NULL;
	int n = 0, fd, ok = 0;
	if (f) {
		n = fscanf(f, "created %lx files %llu bytes %llu", &created, &s2_files, &s2_bytes);
		fclose(f);
	}
	if (n != 3) {
		snprintf(s2_why, sizeof s2_why, "no step 2 record");
		return 0;
	}
	if ((fd = open(s2_dev, O_RDONLY)) < 0) {
		snprintf(s2_why, sizeof s2_why, "can't open %s: %s", s2_dev + 6, strerror(errno));
		return 0;
	}
	if (posix_memalign((void **)&b, 16384, 8192) == 0 && pread(fd, b, 8192, 0) == 8192 && b[1024] == 'H' &&
	    b[1025] == 'X' && be32(b + 1024 + 16) == (uint32_t)created)
		ok = 1;
	else
		snprintf(s2_why, sizeof s2_why, "%s isn't the volume step 2 filled", s2_dev + 6);
	free(b);
	close(fd);
	return ok;
}

static int mounted_on(const char *dev, char *on, size_t sz, int *ro) {
	struct statfs *m;
	int n = getfsstat(NULL, 0, MNT_NOWAIT), i, found = 0;
	if (n <= 0 || !(m = calloc((size_t)n + 8, sizeof *m))) return 0;
	n = getfsstat(m, (n + 8) * (int)sizeof *m, MNT_NOWAIT);
	for (i = 0; i < n && !found; i++)
		if (!strcmp(m[i].f_mntfromname, dev)) {
			snprintf(on, sz, "%s", m[i].f_mntonname);
			*ro = (m[i].f_flags & MNT_RDONLY) != 0;
			found = 1;
		}
	free(m);
	return found;
}

static int at_mnt_is_5(void) {
	struct statfs f;
	return statfs(mnt, &f) == 0 && !strcmp(f.f_mntfromname, "/dev/disk0s5") && !strcmp(f.f_fstypename, "hfs");
}

/* mounts #5 on mnt: read-write for prep and go, read-only for the report. 0 = it is there */
static int mount5(int rw, char *err, size_t esz) {
	char on[1024];
	int ro = 0, r;
	const char *tool = find_tool(mount_at);
	if (os2 || os3f) { /* (0.1.93) iOS 2's folder (0.1.148: iOS 3's): nothing to mount */
		char p[1100];
		struct stat st;
		if (in3(p, sizeof p, "/sbin/launchd") || stat(p, &st)) return snprintf(err, esz, "%s's folder isn't there: install it", os_name), -1;
		return 0;
	}
	if (mounted_on("/dev/disk0s5", on, sizeof on, &ro)) {
		if (strcmp(on, mnt)) return snprintf(err, esz, "disk0s5 is mounted on %s", on), -1;
		if (!rw || !ro) return 0;
		if (unmount(mnt, 0)) return snprintf(err, esz, "can't remount #5 read-write: %s", strerror(errno)), -1;
	}
	if (!tool) return snprintf(err, esz, "mount_hfs not found"), -1;
	(void)mkdir("/private/var/mnt", 0755);
	if (mkdir(mnt, 0755) && errno != EEXIST) return snprintf(err, esz, "mkdir %s: %s", mnt, strerror(errno)), -1;
	{
		const char *a_rw[] = {tool, "/dev/disk0s5", mnt, NULL};
		const char *a_ro[] = {tool, "-o", "rdonly", "/dev/disk0s5", mnt, NULL};
		r = run(rw ? a_rw : a_ro);
	}
	if (r) return snprintf(err, esz, "mount_hfs: exit %d", r), -1;
	we_mounted = 1;
	if (!at_mnt_is_5()) return snprintf(err, esz, "%s is not #5", mnt), -1;
	return 0;
}

static void unmount5(void) {
	if (we_mounted && unmount(mnt, 0) == 0) we_mounted = 0;
}

/* the room left on #5 (mounted), and its size, in bytes (0.1.23) */
static int space5(unsigned long long *fr, unsigned long long *all) {
	struct statfs f;
	if (statfs(mnt, &f)) return -1;
	*fr = (unsigned long long)f.f_bavail * f.f_bsize;
	*all = (unsigned long long)f.f_blocks * f.f_bsize;
	return 0;
}

static const char *const fsck_at[] = {"/sbin/fsck_hfs", "/usr/sbin/fsck_hfs", NULL};

/* fsck_hfs -fy on #5: its exit status, -1 without fsck_hfs, -2 if #5 is mounted (never then) */
static int fsck5(void) {
	char on[1024];
	int ro;
	const char *tool = find_tool(fsck_at);
	if (!tool) return -1;
	if (mounted_on("/dev/disk0s5", on, sizeof on, &ro)) return -2;
	{
		const char *a[] = {tool, "-fy", "/dev/rdisk0s5", NULL};
		return run(a);
	}
}

/* devfs on iOS 3's /dev: every exec opens /dev/null there (found by try_ios3 0.1.4) */
static int dev_up(char *err, size_t esz) {
	char d[1100];
	struct statfs f;
	if (in3(d, sizeof d, "/dev")) return snprintf(err, esz, "path too long"), -1;
	if (statfs(d, &f) == 0 && !strcmp(f.f_fstypename, "devfs")) return 0;
	if (mount("devfs", d, 0, NULL)) return snprintf(err, esz, "devfs on iOS 3's /dev: %s", strerror(errno)), -1;
	dev_we_mounted = 1;
	return 0;
}

static void dev_down(void) {
	char d[1100];
	if (dev_we_mounted && !in3(d, sizeof d, "/dev") && (unmount(d, 0) == 0 || unmount(d, MNT_FORCE) == 0))
		dev_we_mounted = 0;
}

/* runs the test in iOS 3 the way go starts iOS 3's launchd: chroot, no bootstrap port, the helper inserted */
static int shim_test(void) {
	int p[2], st = 0, n = 0, i;
	pid_t c;
	time_t t0;
	shim_out[0] = 0;
	if (pipe(p)) return snprintf(shim_out, sizeof shim_out, "pipe: %s", strerror(errno)), 0;
	if ((c = fork()) < 0) {
		snprintf(shim_out, sizeof shim_out, "fork: %s", strerror(errno));
		close(p[0]), close(p[1]);
		return 0;
	}
	if (c == 0) {
		char *argv[] = {TEST_IN, NULL};
		/* (0.1.97) iOS 2's loader can't swap functions: the helper's own come first in a flat namespace */
		char *env[4];
		int k = 0;
		env[k++] = "DYLD_INSERT_LIBRARIES=" SHIM_IN;
		if (os2) env[k++] = "DYLD_FORCE_FLAT_NAMESPACE=1";
		if (bind_now) env[k++] = "DYLD_BIND_AT_LAUNCH=1";
		env[k] = NULL;
		dup2(p[1], 1), dup2(p[1], 2);
		close(p[0]), close(p[1]);
		task_set_bootstrap_port(mach_task_self(), MACH_PORT_NULL);
		if (chroot(mnt) || chdir("/")) _exit(120);
		if (os2) vmx_exec(TEST_IN, argv, env); /* (0.1.102) */
		execve(TEST_IN, argv, env);
		_exit(121);
	}
	close(p[1]);
	if (os2) vmx_adopt(c); /* (0.1.102) */
	t0 = time(NULL);
	while (n < (int)sizeof shim_out - 1 && time(NULL) - t0 < 10) {
		struct pollfd pf = {p[0], POLLIN, 0};
		ssize_t got;
		if (poll(&pf, 1, 1000) <= 0) continue;
		if ((got = read(p[0], shim_out + n, sizeof shim_out - 1 - (size_t)n)) <= 0) break;
		n += (int)got;
	}
	shim_out[n] = 0;
	close(p[0]);
	for (i = 0; i < 20 && waitpid(c, &st, WNOHANG) == 0; i++) usleep(100000);
	if (i == 20) {
		kill(c, SIGKILL);
		waitpid(c, &st, 0);
		snprintf(shim_out, sizeof shim_out, "no answer in 10 s");
		return 0;
	}
	{
		const char *l;
		for (l = shim_out; l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL)
			if (!strncmp(l, "sb ", 3)) {
				snprintf(sb_res, sizeof sb_res, "%.*s", (int)strcspn(l + 3, "\r\n"), l + 3);
				break;
			}
	}
	return shim_verdict(st);
}
#endif

/* (0.1.94) iOS 2's tests. When the helper test fails in iOS 2, these say whether iOS 2's own loader (dyld)
 * starts anything here at all, ours, and with the helper, and how far it gets (its own notes: the libraries it
 * loads). Each runs in iOS 2's folder the way the helper test does; nothing is changed */
static const char *ios2test = "/private/var/root/thr0wback-ios2-test.txt";
#ifdef TEST
static char xcd[8] = "";
static int probe_exec(const char *path, char *const argv[], char *const env[], char *out, size_t cap) {
	char p[1100], k[64];
	int i;
	(void)argv, (void)env;
	if (in3(p, sizeof p, path) || access(p, F_OK)) return -3;
	for (i = 0; env[i]; i++) ;
	snprintf(k, sizeof k, "TEST_PROBE%d", i);
	snprintf(out, cap, "%s", getenv(k) ? getenv(k) : getenv("TEST_PROBE") ? getenv("TEST_PROBE") : "said 9 cf 0\n");
	return getenv("TEST_PROBE_ST") ? atoi(getenv("TEST_PROBE_ST")) : 0;
}
#else
/* (0.1.136) the name nearest below address a in the program or library at path (a full path here): its own list of
 * names. 1 found */
static uint32_t x32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int sym_near(const char *path, uint32_t a, char *out, size_t cap) {
	unsigned char *h = malloc(32768), *sy = NULL;
	char *str = NULL;
	uint32_t nc, i, at = 28, so = 0, sn = 0, to = 0, ts = 0, best = 0, bx = 0;
	int fd = open(path, O_RDONLY), r = 0;
	ssize_t n = 0;
	if (!h || fd < 0 || (n = pread(fd, h, 32768, 0)) < 28 || x32(h) != 0xfeedfaceu) goto out;
	for (nc = x32(h + 16), i = 0; i < nc && at + 24 <= (uint32_t)n; i++) {
		uint32_t l = x32(h + at + 4);
		if (x32(h + at) == 2) so = x32(h + at + 8), sn = x32(h + at + 12), to = x32(h + at + 16), ts = x32(h + at + 20);
		if (l < 8 || l > 32768) break;
		at += l;
	}
	if (!sn || sn > 200000 || !ts || ts > (8u << 20) || !(sy = malloc(sn * 12)) || !(str = malloc(ts + 1))) goto out;
	if (pread(fd, sy, sn * 12, (off_t)so) != (ssize_t)(sn * 12) || pread(fd, str, ts, (off_t)to) != (ssize_t)ts) goto out;
	str[ts] = 0;
	for (i = 0; i < sn; i++) {
		const unsigned char *s = sy + 12 * i;
		uint32_t v = x32(s + 8), x = x32(s);
		if ((s[4] & 0xe0) || (s[4] & 0x0e) != 0x0e || !x || x >= ts || v > a || (bx && v < best)) continue;
		best = v, bx = x;
	}
	if (bx) snprintf(out, cap, "%.70s + %lu", str + bx, (unsigned long)(a - best)), r = 1;
out:
	if (fd >= 0) close(fd);
	free(h), free(sy), free(str);
	return r;
}
/* (0.1.136) where a tested iOS 1 program crashes or waits: its crashes come to a port here first (then go on as
 * always), its threads are read when it doesn't answer. Only programs these tests start */
static char xcd[6000];
static size_t xcn;
static mach_port_t xc_port;
static const char *xc_prog;
static void X(const char *fmt, ...) {
	va_list ap;
	int k;
	if (xcn >= sizeof xcd - 1) return;
	va_start(ap, fmt);
	k = vsnprintf(xcd + xcn, sizeof xcd - xcn, fmt, ap);
	va_end(ap);
	if (k > 0) xcn += (size_t)k;
	if (xcn > sizeof xcd - 1) xcn = sizeof xcd - 1;
}
static int xc_read(task_t t, uint32_t a, void *to, uint32_t n) {
	vm_size_t got = 0;
	return !vm_read_overwrite(t, a, n, (vm_address_t)to, &got) && got == n;
}
/* an address in it: the file it's in and the name nearest */
static void xc_addr(task_t t, const char *what, uint32_t a) {
	static unsigned char h[16384];
	uint32_t p = a & ~0xfffu, i, at = 28, nc, w = 0, tv = 0;
	char nm[200], full[1100], sy[100];
	for (i = 0; i < 2048; i++, p -= 0x1000) {
		if (!xc_read(t, p, &w, 4)) {
			X("    %s %x: %s\n", what, a, i ? "in no file" : "nothing there");
			return;
		}
		if (w == 0xfeedfaceu || p < 0x1000) break;
	}
	if (w != 0xfeedfaceu || (!xc_read(t, p, h, sizeof h) && !xc_read(t, p, h, 4096))) {
		X("    %s %x: in no file\n", what, a);
		return;
	}
	i = x32(h + 12);
	snprintf(nm, sizeof nm, "%s", i == 7 ? "/usr/lib/dyld" : i == 2 ? xc_prog : "?");
	for (nc = x32(h + 16), i = 0; i < nc && at + 64 <= sizeof h; i++) {
		uint32_t c = x32(h + at), l = x32(h + at + 4);
		if (l < 8 || l > sizeof h - at) break;
		if (c == 0xd && l > 24 && x32(h + at + 8) < l) snprintf(nm, sizeof nm, "%.*s", (int)(l - x32(h + at + 8)), (char *)h + at + x32(h + at + 8));
		if (c == 1 && !strncmp((char *)h + at + 8, "__TEXT", 16)) tv = x32(h + at + 24);
		at += l;
	}
	sy[0] = 0;
	if (nm[0] == '/' && !in3(full, sizeof full, nm)) (void)sym_near(full, a - p + tv, sy, sizeof sy);
	X("    %s %x: %s + %lx %s\n", what, a, strrchr(nm, '/') ? strrchr(nm, '/') + 1 : nm, (unsigned long)(a - p), sy);
}
static void xc_thread(task_t t, thread_act_t th) {
	arm_thread_state_t s;
	arm_exception_state_t e;
	mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT, m = ARM_EXCEPTION_STATE_COUNT;
	uint32_t fp, pc, w[6];
	int k;
	if (thread_get_state(th, ARM_THREAD_STATE, (thread_state_t)&s, &n)) {
		X("    can't read its thread\n");
		return;
	}
	memset(&e, 0, sizeof e);
	(void)thread_get_state(th, ARM_EXCEPTION_STATE, (thread_state_t)&e, &m);
	X("    r0-12:");
	for (k = 0; k < 13; k++) X(" %x", s.__r[k]);
	X("\n    sp %x cpsr %x far %x fsr %x\n", s.__sp, s.__cpsr, e.__far, e.__fsr);
	pc = s.__pc & ~3u;
	if (pc >= 12 && xc_read(t, pc - 12, w, sizeof w)) X("    code: %x %x %x [%x] %x %x\n", w[0], w[1], w[2], w[3], w[4], w[5]);
	xc_addr(t, "at", s.__pc);
	xc_addr(t, "from", s.__lr & ~1u);
	for (fp = s.__r[7], k = 0; fp && !(fp & 3) && k < (catch2 || os1 ? 20 : 8) && fp >= s.__sp && fp - s.__sp <= (1u << 20); k++) {
		uint32_t f[2];
		if (!xc_read(t, fp, f, 8) || !f[1]) break;
		xc_addr(t, "from", f[1] & ~1u);
		if (f[0] <= fp) break;
		fp = f[0];
	}
}
static void xc_region(task_t t, uint32_t a) {
	vm_address_t ad = a;
	vm_size_t sz = 0;
	struct vm_region_basic_info_64 bi;
	mach_msg_type_number_t n = VM_REGION_BASIC_INFO_COUNT_64;
	mach_port_t on = MACH_PORT_NULL;
	if (vm_region_64(t, &ad, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&bi, &n, &on) || ad > a) X("    %x: no memory there\n", a);
	else X("    %x: memory %lx-%lx, may %s%s%s, at most %s%s%s\n", a, (unsigned long)ad, (unsigned long)(ad + sz), bi.protection & 1 ? "r" : "-",
	       bi.protection & 2 ? "w" : "-", bi.protection & 4 ? "x" : "-", bi.max_protection & 1 ? "r" : "-", bi.max_protection & 2 ? "w" : "-",
	       bi.max_protection & 4 ? "x" : "-");
}
/* (0.1.141) iOS 1 running: a program's file by its (short) name, and what stopped it or where it waits, into one
 * file for the report. At most 2 of each program, 24 in all */
static int xc_going, xc_said;
static struct { char n[20]; int c; } xc_seen[32];
static const char *xc_file(const char *name) {
	static char f[300];
	static const char *const at[] = {"/usr/sbin", "/usr/libexec", "/sbin", "/usr/bin", "/bin", SB_DIR, "/System/Library/CoreServices", NULL};
	int i;
	char q[1100];
	for (i = 0; at[i]; i++) {
		snprintf(f, sizeof f, "%s/%.17s", at[i], name);
		if (!in3(q, sizeof q, f) && !access(q, F_OK)) return f;
	}
	snprintf(f, sizeof f, "%.17s", name);
	return f;
}
static void xc_save(const char *head) {
	int fd = open(os1 ? ios1go : ios2go, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd < 0) return;
	(void)write_all(fd, head, strlen(head));
	(void)write_all(fd, xcd, strlen(xcd));
	(void)fsync(fd);
	close(fd);
}
static int xc_name(task_t t, int known, char *nm, size_t cap) { /* the program's name; its number */
	struct kinfo_proc k;
	size_t n = sizeof k;
	int pid = -1, mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, 0};
	snprintf(nm, cap, "?");
	if (known > 0) pid = known;
	else if (pid_for_task(t, &pid)) return -1;
	mib[3] = pid;
	memset(&k, 0, sizeof k);
	if (!sysctl(mib, 4, &k, &n, NULL, 0) && n == sizeof k) snprintf(nm, cap, "%.17s", k.kp_proc.p_comm);
	return pid;
}
static int xc_new(const char *nm) { /* 1: written down */
	int i;
	if (xc_said >= 24) return 0;
	for (i = 0; i < 32 && xc_seen[i].c && strcmp(xc_seen[i].n, nm); i++)
		;
	if (i == 32 || xc_seen[i].c >= 2) return 0;
	snprintf(xc_seen[i].n, sizeof xc_seen[i].n, "%s", nm);
	xc_seen[i].c++, xc_said++;
	return 1;
}
/* (0.1.145) 1: the page is right now, the program goes on */
static struct { int pid; uint32_t page; } nx_t[256];
static int nx_n;
static int nx_fix(task_t t, int pid, thread_act_t th, int kind, int code, uint32_t at) {
	arm_thread_state_t s;
	mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT, c = VM_REGION_BASIC_INFO_COUNT_64;
	struct vm_region_basic_info_64 bi;
	vm_address_t ad = at;
	vm_size_t sz = 0, len = 0x1000;
	mach_port_t on = MACH_PORT_NULL;
	uint32_t page = at & ~0xfffu;
	int w, i, mine = 0;
	if (thread_get_state(th, ARM_THREAD_STATE, (thread_state_t)&s, &n)) return 0;
	if (vm_region_64(t, &ad, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&bi, &c, &on) || ad > at) return 0;
	for (i = 0; i < nx_n && !mine; i++) mine = nx_t[i].pid == pid && nx_t[i].page == page;
	if (!(w = nx_want(kind, code, s.__pc, at, bi.protection, bi.max_protection, mine)) || nx_same(pid, s.__pc)) return 0;
	if (w == 2) {
		if (vm_protect(t, page, 0x1000, FALSE, VM_PROT_READ | VM_PROT_WRITE)) return nx_no++, 0;
		return nx_writes++, 1;
	}
	if ((at & 0xfff) >= 0xff0 && ad + sz >= page + 0x2000) len = 0x2000; /* (it goes on into the next page) */
	if (nx_both && (bi.protection & 2)) {
		if (!vm_protect(t, page, len, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE)) {
			ad = page, c = VM_REGION_BASIC_INFO_COUNT_64;
			if (!vm_region_64(t, &ad, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&bi, &c, &on) && ad <= page &&
			    (bi.protection & 6) == 6) {
				nx_both = 1;
				return nx_runs++, 1;
			}
		}
		if (nx_both < 0) nx_both = 0;
	}
	/* not both: runnable now, writable again when something writes there */
	for (; len; len -= 0x1000, page += 0x1000) {
		if (vm_protect(t, page, 0x1000, FALSE, VM_PROT_READ | VM_PROT_EXECUTE)) return nx_no++, 0;
		for (mine = i = 0; i < nx_n && !mine; i++) mine = nx_t[i].pid == pid && nx_t[i].page == page;
		if (!mine) { /* (full: the oldest one goes) */
			if (nx_n == 256) memmove(nx_t, nx_t + 1, sizeof nx_t - sizeof nx_t[0]), nx_n--;
			nx_t[nx_n].pid = pid, nx_t[nx_n++].page = page;
		}
	}
	return nx_runs++, 1;
}
/* (0.1.180) iOS 1's SpringBoard stopped: gpuprobe show puts its three dots on the screen till the next one's first picture */
static void sb1_gone(void) {
	char q[1100];
	uint32_t hd[16];
	int fd;
	if (in3(q, sizeof q, SB1_PIC) || (fd = open(q, O_RDWR)) < 0) return;
	if (pread(fd, hd, sizeof hd, 0) == (ssize_t)sizeof hd && hd[0] == 0x53314254u) {
		hd[7] = 2, hd[1] += 2 + (hd[1] & 1); /* (even: whole) */
		(void)pwrite(fd, hd, sizeof hd, 0);
	}
	close(fd);
}
/* a crash waiting at the port: written down (the first two), then it goes on as always */
static void xc_look(int ms) {
	static int seen;
	struct {
		mach_msg_header_t h;
		mach_msg_body_t b;
		mach_msg_port_descriptor_t th, t;
		NDR_record_t ndr;
		int32_t exc;
		uint32_t cnt;
		int32_t code[2];
		uint8_t rest[256];
	} m;
	struct { mach_msg_header_t h; NDR_record_t ndr; kern_return_t ret; } r;
	if (!xcn || xc_going) seen = 0;
	while (xc_port && !mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, xc_port, (mach_msg_timeout_t)ms, MACH_PORT_NULL)) {
		int fixed = 0, pid = 0;
		if (m.h.msgh_id == 2401 && (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.b.msgh_descriptor_count == 2 && (xc_going || seen++ < 2)) {
			char nm[40], hd[120];
			task_t rt = os1 || catch2 ? vmx_real(m.t.name, &pid) : MACH_PORT_NULL;
			if (!rt) rt = m.t.name;
			if (os1 && m.cnt > 1 && pid > 1 && nx_fix(rt, pid, m.th.name, (int)m.exc, (int)m.code[0], (uint32_t)m.code[1])) {
				fixed = 1;
				goto next;
			}
			xc_lock();
			if (xc_going) {
				pid = xc_name(rt, pid, nm, sizeof nm);
				if (os1 && !strcmp(nm, "SpringBoard")) sb1_gone();
				if (!xc_new(nm)) {
					xc_unlock();
					goto next;
				}
				xcn = 0, xcd[0] = 0, xc_prog = xc_file(nm);
			}
			X("   the crash: kind %d, code %x %x\n", (int)m.exc, m.cnt > 0 ? (unsigned)m.code[0] : 0, m.cnt > 1 ? (unsigned)m.code[1] : 0);
			if (m.cnt > 1) xc_region(rt, (uint32_t)m.code[1]);
			xc_thread(rt, m.th.name);
			if (xc_going) {
				snprintf(hd, sizeof hd, "%ld s: %s[%d] crashed:\n", (long)(time(NULL) - t0), nm, pid);
				xc_save(hd);
			}
			xc_unlock();
		}
	next:
		memset(&r, 0, sizeof r);
		r.h.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m.h.msgh_bits), 0);
		r.h.msgh_size = sizeof r, r.h.msgh_remote_port = m.h.msgh_remote_port, r.h.msgh_id = m.h.msgh_id + 100;
		r.ndr = NDR_record, r.ret = fixed ? KERN_SUCCESS : KERN_FAILURE; /* (not handled here: the next one) */
		if (m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) (void)mach_port_deallocate(mach_task_self(), m.th.name), (void)mach_port_deallocate(mach_task_self(), m.t.name);
		(void)mach_msg(&r.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof r, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL);
	}
}
/* (0.1.145) while iOS 1 runs: a thread of its own, a stopped program waits for its answer */
static int xc_thr;
static void *xc_run(void *u) {
	(void)u;
	heal_in(2);
	HEAL_HERE(2);
	for (;;) xc_look(1000);
	return NULL;
}
/* it doesn't answer: where its threads are */
static void xc_stuck(pid_t c, unsigned most) {
	task_t t = MACH_PORT_NULL;
	thread_act_array_t th = NULL;
	mach_msg_type_number_t n = 0, i;
	if (task_for_pid(mach_task_self(), c, &t)) return;
	if (!task_threads(t, &th, &n)) {
		for (i = 0; i < n; i++) {
			if (i < most) X("   it waits, thread %u of %u:\n", (unsigned)i + 1, (unsigned)n), xc_thread(t, th[i]);
			(void)mach_port_deallocate(mach_task_self(), th[i]);
		}
		(void)vm_deallocate(mach_task_self(), (vm_address_t)th, n * sizeof th[0]);
	}
	(void)mach_port_deallocate(mach_task_self(), t);
}
static void xc_waits(const char *name, pid_t c, int still) { /* (0.1.141) while iOS 1 runs: where this program is now */
	char hd[120];
	xc_lock();
	xcn = 0, xcd[0] = 0, xc_prog = xc_file(name);
	X("   (its code in plain memory: let run %lu, writable again %lu, couldn't %lu; both at once: %s)\n", nx_runs, nx_writes, nx_no,
	  nx_both < 0 ? "not tried" : nx_both ? "yes" : "no");
	xc_stuck(c, still ? 8 : 3); /* (0.1.181: all its threads only when it stands still) */
	snprintf(hd, sizeof hd, "%ld s: %s[%d] %s:\n", (long)(time(NULL) - t0), name, (int)c, still ? "stands still" : "is running");
	xc_save(hd);
	xc_unlock();
}
#define XC_MASK (EXC_MASK_BAD_ACCESS | EXC_MASK_BAD_INSTRUCTION | EXC_MASK_ARITHMETIC | EXC_MASK_SOFTWARE | EXC_MASK_BREAKPOINT)
static struct { exception_mask_t m[EXC_TYPES_COUNT]; mach_port_t p[EXC_TYPES_COUNT]; exception_behavior_t b[EXC_TYPES_COUNT]; thread_state_flavor_t f[EXC_TYPES_COUNT]; mach_msg_type_number_t n; } xc_old;
/* around the fork: the child starts with the port here, this process gets its own back at once */
static int xc_on(void) {
	if (!xc_port && (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &xc_port) ||
	                 mach_port_insert_right(mach_task_self(), xc_port, xc_port, MACH_MSG_TYPE_MAKE_SEND))) {
		xc_port = MACH_PORT_NULL;
		return 0;
	}
	xc_old.n = EXC_TYPES_COUNT;
	if (task_get_exception_ports(mach_task_self(), XC_MASK, xc_old.m, &xc_old.n, xc_old.p, xc_old.b, xc_old.f)) return 0;
	return !task_set_exception_ports(mach_task_self(), XC_MASK, xc_port, EXCEPTION_DEFAULT, 0);
}
/* (0.1.144) iOS 1 running: a program about to start: its crashes come here first */
static void xc_adopt(mach_port_t t) {
	if ((os1 || catch2) && xc_going && xc_port && t) (void)task_set_exception_ports(t, XC_MASK, xc_port, EXCEPTION_DEFAULT, 0);
}
static void xc_off(void) {
	mach_msg_type_number_t i;
	for (i = 0; i < xc_old.n; i++) (void)task_set_exception_ports(mach_task_self(), xc_old.m[i], xc_old.p[i], xc_old.b[i], xc_old.f[i]);
}
/* the wait status; -1: no answer in 10 s (killed), -2: can't run it, -3: it isn't there */
static int probe_exec(const char *path, char *const argv[], char *const env[], char *out, size_t cap) {
	int p[2], st = 0, n = 0, i, xc;
	pid_t c;
	time_t t0;
	char q[1100];
	out[0] = 0, xcn = 0, xcd[0] = 0, xc_prog = path;
	if (in3(q, sizeof q, path) || access(q, F_OK)) return -3;
	if (pipe(p)) return -2;
	xc = os1 && xc_on(); /* (0.1.136) */
	c = fork();
	if (c && xc) xc_off();
	if (c < 0) {
		close(p[0]), close(p[1]);
		return -2;
	}
	if (c == 0) {
		int z = open("/dev/null", O_RDONLY);
		if (z >= 0) dup2(z, 0);
		dup2(p[1], 1), dup2(p[1], 2);
		close(p[0]), close(p[1]);
		task_set_bootstrap_port(mach_task_self(), MACH_PORT_NULL);
		if (chroot(mnt) || chdir("/")) _exit(120);
		if (os2) vmx_exec(path, argv, env); /* (0.1.102) */
		execve(path, argv, env);
		_exit(121);
	}
	close(p[1]);
	if (os2) vmx_adopt(c); /* (0.1.102) */
	t0 = time(NULL);
	while (time(NULL) - t0 < 10) { /* (0.1.96) all of it read, its end kept: the loader's notes can be long */
		struct pollfd pf = {p[0], POLLIN, 0};
		ssize_t got;
		if ((size_t)n >= cap - 1) {
			size_t h = cap >> 1;
			memmove(out, out + ((size_t)n - h), h);
			n = (int)h;
		}
		if (os1) xc_look(0);
		if (poll(&pf, 1, os1 ? 100 : 1000) <= 0) continue;
		if ((got = read(p[0], out + n, cap - 1 - (size_t)n)) <= 0) break;
		n += (int)got;
	}
	out[n] = 0;
	close(p[0]);
	for (i = 0; i < 20 && waitpid(c, &st, WNOHANG) == 0; i++) {
		if (os1) xc_look(0);
		usleep(100000);
	}
	if (i == 20) {
		if (os1) xc_stuck(c, 3);
		kill(c, SIGKILL);
		waitpid(c, &st, 0);
		return -1;
	}
	return st;
}
#endif

/* the last lines of a test's output, on one line, at most max characters (its end kept) */
static void probe_tail(const char *in, char *out, size_t cap, int lines, size_t max) {
	char t[1600];
	const char *e = in + strlen(in), *b;
	size_t n;
	while (e > in && strchr("\r\n ", e[-1])) e--;
	for (b = e; b > in; b--)
		if (b[-1] == '\n' && --lines == 0) break;
	n = (size_t)(e - b);
	if (n > max) b = e - max, n = max;
	snprintf(t, sizeof t, "%.*s", (int)n, b);
	scrub(t, strlen(t), out, cap);
	for (n = 0; out[n]; n++)
		if (out[n] == '\r' || out[n] == '\n') out[n] = ' ';
	squeeze(out);
}

static int dyld_put(int which);
static const char *dyld_now;
/* (0.1.100) with each newer loader that could be put in the folder: the test program and iOS 2's launchctl alone,
 * then with the helper (the libraries listed). The r9 tests are gone: r9 was fine (0.1.98) */
static void ios2_probe(const int *ld, int nld) {
	static char out[8192], file[24000];
	static const struct {
		const char *name, *path, *arg, *env[4];
	} t[] = {
		{"test alone", TEST_IN, "r9", {NULL}},
		{"launchctl alone", "/bin/launchctl", "help", {NULL}},
		{"+ helper, notes", "/bin/launchctl", "help", {"DYLD_INSERT_LIBRARIES=" SHIM_IN, "DYLD_FORCE_FLAT_NAMESPACE=1", "DYLD_PRINT_LIBRARIES=1", NULL}},
	};
	size_t f = 0, i;
	int fd, j;
	printf("iOS 2 tests:\n");
	f += (size_t)snprintf(file + f, sizeof file - f, "iOS 2 tests, %s, at go2 (the helper test: %s)\n", VERSION, shim_out);
	for (j = 0; j < nld; j++) {
		if (dyld_put(ld[j])) continue;
		printf("with %s loader:\n", dyld_now);
		if (f < sizeof file) f += (size_t)snprintf(file + f, sizeof file - f, "with %s loader:\n", dyld_now);
		for (i = 0; i < sizeof t / sizeof t[0]; i++) {
			char *argv[] = {(char *)t[i].path, (char *)t[i].arg, NULL};
			char res[80], sh[200], lg[700];
			int st = probe_exec(t[i].path, argv, (char *const *)t[i].env, out, sizeof out);
			int dy = strstr(out, "dyld:") != NULL;
			if (st == -3) snprintf(res, sizeof res, "not there");
			else if (st == -2) snprintf(res, sizeof res, "can't run it");
			else if (st == -1) snprintf(res, sizeof res, "no answer in 10 s");
			else if (WIFSIGNALED(st)) snprintf(res, sizeof res, "crashed (signal %d)", WTERMSIG(st));
			else if (WEXITSTATUS(st) == 120) snprintf(res, sizeof res, "chroot failed");
			else if (WEXITSTATUS(st) == 121) snprintf(res, sizeof res, "can't start it (exec)");
			else snprintf(res, sizeof res, "%s (exit %d)", dy ? "loader error" : "ran", WEXITSTATUS(st));
			if (st < 0) out[0] = 0;
			probe_tail(out, sh, sizeof sh, 2, 44); /* short: the sheet shows only so many lines */
			probe_tail(out, lg, sizeof lg, 8, 600);
			printf(" %s: %s%s%s\n  (%s)\n", t[i].name, res, sh[0] ? ": " : "", sh, vmx_note());
			if (f < sizeof file) f += (size_t)snprintf(file + f, sizeof file - f, " %s: %s%s%s\n  (translator: %s)\n", t[i].name, res, lg[0] ? ": " : "", lg, vmx_note());
		}
	}
	(void)dyld_put(0); /* iOS 2's own back */
	if (f >= sizeof file) f = sizeof file - 1;
	if ((fd = open(ios2test, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, file, f), fsync(fd), close(fd);
}

/* (0.1.96) the SpringBoard helper in iOS 2, on its own. The helper test opens it binding everything at once, and
 * if iOS 2 lacks anything it uses, iOS 2's loader stops on the error (and, on iOS 4's kernel, can't even say
 * which: "mkstringf, out of memory"). So the helper test runs without it, and this loads it into iOS 2's
 * launchctl: the way SpringBoard would (on use), then all at once with the loader's notes, whose last ones say
 * where it stopped. If iOS 2 can't load it the usual way, it is left out: SpringBoard starts without it */
static void sb_hide(int hide) {
	static int hid;
	static char a[1100], b[1100];
	if (hide) {
		hid = 0;
		if (!in3(a, sizeof a, SB_IN) && !access(a, F_OK) && snprintf(b, sizeof b, "%s.off", a) > 0 && !rename(a, b)) hid = 1;
	} else if (hid && !rename(b, a))
		hid = 0;
}

/* (0.1.99) iOS 2's loader (dyld) asks the kernel for memory with an old message (vm_allocate) that iOS 4's kernel
 * no longer answers ("bad message ID"), so it can't place the helper (or any library not in its shared cache):
 * it gives up with "mkstringf, out of memory". Newer loaders ask the new way. So the folder gets a newer one:
 * iOS 3's (from #5, read only) or else iOS 4's own; iOS 2's is kept next to it as dyld.ios2 and comes back if
 * neither works. Only the folder's copy changes: nothing of iOS 4's. */
static const char *dyld_now = "iOS 2's";
#define DYLD2_KEEP "/usr/lib/dyld.ios2"
#ifdef TEST
static const char *inst_var;
static int dyld_src3(char *src, size_t sz, int *we) {
	*we = 0;
	if (getenv("TEST_NO_P5")) return -1;
	return snprintf(src, sz, "%s/ios3-dyld", inst_var) >= (int)sz ? -1 : 0;
}
static void dyld_src3_done(int we) { (void)we; }
static const char *dyld_src4(void) {
	static char p[1100];
	snprintf(p, sizeof p, "%s/ios4-dyld", inst_var);
	return p;
}
#else
#define DYLD3_MNT "/private/var/mnt/ios3"
/* iOS 3's dyld: #5 where it is mounted, or mounted read only for the copy. *we: we mounted it */
static int dyld_src3(char *src, size_t sz, int *we) {
	char on[1024];
	int ro = 0, r;
	const char *tool = find_tool(mount_at);
	struct stat st;
	*we = 0;
	if (stat("/dev/disk0s5", &st)) return -1;
	if (!mounted_on("/dev/disk0s5", on, sizeof on, &ro)) {
		if (!tool) return -1;
		(void)mkdir("/private/var/mnt", 0755);
		if (mkdir(DYLD3_MNT, 0755) && errno != EEXIST) return -1;
		{ /* (0.1.100) read only fails (Invalid argument) when #5's journal wasn't closed (iOS 3 ended by a
		   * restart): read-write then, the way go3 mounts it, which closes the journal */
			const char *a[] = {tool, "-o", "rdonly", "/dev/disk0s5", DYLD3_MNT, NULL};
			const char *b[] = {tool, "/dev/disk0s5", DYLD3_MNT, NULL};
			if ((r = run(a)) && (printf("(#5 read-write then)\n"), r = run(b))) return -1;
		}
		*we = 1;
		snprintf(on, sizeof on, "%s", DYLD3_MNT);
	}
	if (snprintf(src, sz, "%s/usr/lib/dyld", on) >= (int)sz || stat(src, &st) || !S_ISREG(st.st_mode)) {
		if (*we) (void)unmount(DYLD3_MNT, 0), *we = 0;
		return -1;
	}
	return 0;
}
static void dyld_src3_done(int we) {
	if (we) (void)unmount(DYLD3_MNT, 0);
}
static const char *dyld_src4(void) { return "/usr/lib/dyld"; }
#endif

/* puts a loader in the folder: 0 iOS 2's own, 3 iOS 3's, 4 iOS 4's. 0 = done */
static int dyld_put(int which) {
	char d[1100], k[1100], src[1100];
	struct stat st;
	int we = 0, r;
	if (in3(d, sizeof d, "/usr/lib/dyld") || in3(k, sizeof k, os1 ? "/usr/lib/dyld.ios1" : DYLD2_KEEP)) return -1;
	if (os1) { /* (0.1.141) iOS 1: its own (written over by ios1_fix), never another one */
		if (which || stat(k, &st) || copy_file(k, d, 0755, 0, 0)) return -1;
		dyld_now = "iOS 1's";
		return 0;
	}
	if (stat(k, &st)) { /* first time: keep iOS 2's own */
		if (stat(d, &st) || copy_file(d, k, 0755, 0, 0)) return -1;
	}
	if (which == 0) r = copy_file(k, d, 0755, 0, 0);
	else if (which == 3) {
		if (dyld_src3(src, sizeof src, &we)) return -1;
		r = copy_file(src, d, 0755, 0, 0);
		dyld_src3_done(we);
	} else
		r = copy_file(dyld_src4(), d, 0755, 0, 0);
	if (!r) dyld_now = which == 3 ? "iOS 3's" : which == 4 ? "iOS 4's" : "iOS 2's";
	return r;
}

static const char *probe_res(int st, const char *out, char *res, size_t rsz) {
	int dy = strstr(out, "dyld:") != NULL;
	if (st == -3) snprintf(res, rsz, "not there");
	else if (st == -2) snprintf(res, rsz, "can't run it");
	else if (st == -1) snprintf(res, rsz, "no answer in 10 s");
	else if (WIFSIGNALED(st)) snprintf(res, rsz, "crashed (signal %d)", WTERMSIG(st));
	else if (WEXITSTATUS(st) == 120) snprintf(res, rsz, "chroot failed");
	else if (WEXITSTATUS(st) == 121) snprintf(res, rsz, "can't start it (exec)");
	else snprintf(res, rsz, "%s (exit %d)", dy ? "loader error" : "ran", WEXITSTATUS(st));
	return res;
}

static void T1(const char *fmt, ...);
static void ios1_t1(void);
static void sb2_check(void) {
	static char out[16384], file[6000];
	char p[1100], res[80], sh[200], lg[700], last[400] = "";
	char *argv[] = {"/bin/launchctl", "help", NULL};
	char *env1[] = {"DYLD_INSERT_LIBRARIES=" SB_IN, NULL};
	char *env2[] = {"DYLD_INSERT_LIBRARIES=" SB_IN, "DYLD_BIND_AT_LAUNCH=1", "DYLD_PRINT_BINDINGS=1", NULL};
	size_t f = 0;
	int st, ok, fd;
	const char *l;
	if (in3(p, sizeof p, SB_IN) || access(p, F_OK)) return;
	f += (size_t)snprintf(file + f, sizeof file - f, "%s's SpringBoard helper, %s, at go%s\n", os_name, VERSION, os_cmd);
	st = probe_exec(argv[0], argv, env1, out, sizeof out);
	ok = st >= 0 && WIFEXITED(st) && WEXITSTATUS(st) < 120 && !strstr(out, "dyld:");
	probe_tail(out, sh, sizeof sh, 2, 80);
	probe_tail(out, lg, sizeof lg, 6, 500);
	printf("SpringBoard helper in %s: %s%s%s\n", os_name, probe_res(st, out, res, sizeof res), ok || !sh[0] ? "" : ": ", ok ? "" : sh);
	f += (size_t)snprintf(file + f, sizeof file - f, "1 loaded the usual way: %s%s%s\n", res, lg[0] ? ": " : "", lg);
	st = probe_exec(argv[0], argv, env2, out, sizeof out);
	for (l = out; (l = strstr(l, "thr0wback-sb")); l++) { /* its last binding the loader noted */
		const char *b = l, *e = l + strcspn(l, "\r\n");
		while (b > out && b[-1] != '\n') b--;
		snprintf(last, sizeof last, "%.*s", (int)(e - b), b);
	}
	probe_tail(out, lg, sizeof lg, 3, 400);
	{
		char t[400];
		snprintf(t, sizeof t, "%s", last);
		scrub(t, strlen(t), last, sizeof last);
	}
	printf("  all at once: %s\n", probe_res(st, out, res, sizeof res));
	if (last[0]) printf("  its last: %.120s\n", last);
	f += (size_t)snprintf(file + f, sizeof file - f, "2 all at once (with the loader's notes): %s%s%s\n  its last binding: %s\n", res, lg[0] ? ": " : "", lg, last[0] ? last : "(none noted)");
	if (!ok) {
		(void)unlink(p);
		snprintf(sb_res, sizeof sb_res, "no: %s", res);
		printf("  left out: SpringBoard starts without it\n");
	} else
		snprintf(sb_res, sizeof sb_res, "ok");
	f += (size_t)snprintf(file + f, sizeof file - f, "result: %s\n", ok ? "in (SpringBoard gets it)" : "left out (SpringBoard starts without it)");
	if (f >= sizeof file) f = sizeof file - 1;
	if (os1) T1("%s", file), ios1_t1(); /* (0.1.146) */
	else if ((fd = open(ios2test, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, file, f), fsync(fd), close(fd);
}

/* ---------- the prep ---------- */

/* #5 wasn't closed properly (the phone crashed while iOS 3 used it), so it won't mount read-only: its
 * journal has to be replayed first. A read-write mount does that, as at every start after a crash; if
 * even that fails, fsck_hfs. Then read-only again. Only #5 is touched. 0: it is mounted read-only */
static int repair5(char *err, size_t esz) {
	char e[600] = "";
	int r;
	printf("#5 wasn't closed properly (the phone\ncrashed): repairing it...\n");
	if (mount5(1, e, sizeof e) == 0) {
		unmount5();
		if (!we_mounted && mount5(0, err, esz) == 0) return repaired5 = 1, 0;
	}
	unmount5();
	printf("Now fsck_hfs (a minute or two)...\n");
	if ((r = fsck5()) < 0)
		return snprintf(err, esz, "can't repair #5 (%s), %s", e, r == -1 ? "no fsck_hfs" : "it is mounted"), -1;
	if (mount5(0, err, esz) == 0) return repaired5 = 2, 0;
	r = snprintf(e, sizeof e, " (after fsck_hfs: exit %d)", r);
	if (strlen(err) + (size_t)r < esz) strcat(err, e);
	return -1;
}

static int risky(const char *name) {
	if (os1 && (strcasestr(name, "btserver") || strcasestr(name, "bluetooth") || strcasestr(name, "crashreporter"))) return 1; /* (0.1.144: Bluetooth's
	                                                       * program started another one 705 times in 3 minutes, which can't run) */
	return strcasestr(name, "commcenter") || strcasestr(name, "obliterat") ||
	       (os2 && (strcasestr(name, "iapd") || strcasestr(name, "reportcrash"))); /* (0.1.109: its signals hit this process) */ /* (0.1.106) iOS 2's accessory program: crashes at once, and the boot froze after */
}

typedef struct {
	char missing[80]; /* an iOS 3 file that isn't there */
	int risky_left;   /* phone/erase programs still where launchd loads them */
	int off_cc, off_ob;
	int model, syslog, helper, record;
} prep_t;
static prep_t pr;

static void prep_status(void) {
	static char buf[65536];
	char p[1100], q[1100];
	int i;
	memset(&pr, 0, sizeof pr);
	for (i = 0; need3[i] && !pr.missing[0]; i++)
		if (in3(p, sizeof p, need3[i]) || access(p, F_OK)) snprintf(pr.missing, sizeof pr.missing, "%s", need3[i]);
	for (i = 0; libs3[i] && !pr.missing[0]; i++)
		if (!in3(p, sizeof p, libs3[i]) && access(p, F_OK) == 0) break;
	if (!pr.missing[0] && !libs3[i]) snprintf(pr.missing, sizeof pr.missing, "dyld_shared_cache_armv7");
	for (i = 0; ld_dirs[i]; i++) {
		DIR *d;
		struct dirent *e;
		if (in3(p, sizeof p, ld_dirs[i]) || !(d = opendir(p))) continue;
		while ((e = readdir(d)))
			if (e->d_name[0] != '.' && risky(e->d_name)) pr.risky_left++;
		closedir(d);
	}
	if (!in3(p, sizeof p, OFF_DIR)) {
		DIR *d = opendir(p);
		struct dirent *e;
		while (d && (e = readdir(d))) {
			if (strcasestr(e->d_name, "commcenter")) pr.off_cc++;
			if (strcasestr(e->d_name, "obliterat")) pr.off_ob++;
		}
		if (d) closedir(d);
	}
	pr.model = !in3(p, sizeof p, MODEL_FILE) && access(p, F_OK) == 0;
	pr.syslog = !in3(p, sizeof p, "/private/etc/syslog.conf") && read_file(p, buf, sizeof buf) >= 0 && strstr(buf, "/var/log/syslog");
	pr.helper = !in3(p, sizeof p, SHIM_IN) && access(p, F_OK) == 0 && !in3(q, sizeof q, TEST_IN) && access(q, F_OK) == 0;
	if (!in3(p, sizeof p, PREP_FILE) && read_file(p, buf, sizeof buf) > 0)
		pr.record = !strncmp(buf, "prep ", 5) && strstr(buf, " ok") != NULL;
}

/* 1. phone and erase programs: out of launchd's folders, into /Thr0wback/off */
static int turn_off(char *err, size_t esz) {
	static char names[16][256];
	int which[16];
	char d[1100], off[1100], a[1400], b[1400];
	int n = 0, i;
	if (in3(off, sizeof off, "/Thr0wback") || (mkdir(off, 0755) && errno != EEXIST) || in3(off, sizeof off, OFF_DIR) ||
	    (mkdir(off, 0755) && errno != EEXIST))
		return snprintf(err, esz, "can't make %s: %s", OFF_DIR, strerror(errno)), -1;
	for (i = 0; ld_dirs[i]; i++) { /* first the names, then the moves: not while reading the folder */
		DIR *dh;
		struct dirent *e;
		if (in3(d, sizeof d, ld_dirs[i]) || !(dh = opendir(d))) continue;
		while ((e = readdir(dh)) && n < 16)
			if (e->d_name[0] != '.' && risky(e->d_name)) {
				snprintf(names[n], sizeof names[n], "%s", e->d_name);
				which[n++] = i;
			}
		closedir(dh);
	}
	for (i = 0; i < n; i++) {
		if (in3(d, sizeof d, ld_dirs[which[i]])) return snprintf(err, esz, "path too long"), -1;
		snprintf(a, sizeof a, "%s/%s", d, names[i]);
		snprintf(b, sizeof b, "%s/%s", off, names[i]);
		if (rename(a, b)) return snprintf(err, esz, "move %s: %s", names[i], strerror(errno)), -1;
		printf("   moved %s\n", names[i]);
	}
	return n;
}

/* 2. SpringBoard's model file for the iPhone 4 (N90), from the 3GS's (N88). 1: no 3GS file */
static int model_file(char *err, size_t esz) {
	char a[1100], b[1100];
	struct stat st;
	char rel[200];
	snprintf(rel, sizeof rel, SB_DIR "/%s", model_src);
	if (in3(a, sizeof a, MODEL_FILE) || in3(b, sizeof b, rel)) return snprintf(err, esz, "path too long"), -1;
	if (access(a, F_OK) == 0) return 0;
	if (stat(b, &st)) return 1;
	if (copy_file(b, a, st.st_mode & 07777, st.st_uid, st.st_gid)) return snprintf(err, esz, "copy %s: %s", model_src, strerror(errno)), -1;
	return 0;
}

/* 3. iOS 3's syslogd writes everything to /var/log/syslog too (the old syslog.conf is kept) */
static int syslog_on(char *err, size_t esz) {
	static char buf[65536];
	char conf[1100], orig[1100], dir[1100], logf[1100];
	struct stat st;
	long n;
	int fd;
	if (in3(conf, sizeof conf, "/private/etc/syslog.conf") || in3(orig, sizeof orig, "/Thr0wback/syslog.conf.orig") ||
	    in3(dir, sizeof dir, "/private/var/log") || in3(logf, sizeof logf, "/private/var/log/syslog"))
		return snprintf(err, esz, "path too long"), -1;
	n = read_file(conf, buf, sizeof buf);
	if (n < 0 || !strstr(buf, "/var/log/syslog")) {
		const char *add = n > 0 && buf[n - 1] != '\n' ? "\n*.* /var/log/syslog\n" : "*.* /var/log/syslog\n";
		if (n >= 0 && stat(orig, &st) && stat(conf, &st) == 0 &&
		    copy_file(conf, orig, st.st_mode & 07777, st.st_uid, st.st_gid))
			return snprintf(err, esz, "keep syslog.conf: %s", strerror(errno)), -1;
		if ((fd = open(conf, O_WRONLY | O_APPEND | O_CREAT, 0644)) < 0 || write_all(fd, add, strlen(add)) || fsync(fd)) {
			snprintf(err, esz, "syslog.conf: %s", strerror(errno));
			if (fd >= 0) close(fd);
			return -1;
		}
		close(fd);
	}
	if (mkdir(dir, 0755) && errno != EEXIST) return snprintf(err, esz, "mkdir /var/log: %s", strerror(errno)), -1;
	if (stat(logf, &st)) {
		if ((fd = open(logf, O_WRONLY | O_CREAT, 0644)) < 0) return snprintf(err, esz, "make /var/log/syslog: %s", strerror(errno)), -1;
		close(fd);
	}
	return 0;
}

/* 4. the helper and its test, from this package onto #5 */
static int helper_put(char *err, size_t esz) {
	char a[1100], pod[1200];
	const char *sb = sb_src;
	if (in3(a, sizeof a, SHIM_IN) || copy_file(shim_src, a, 0755, 0, 0))
		return snprintf(err, esz, "copy %s: %s", shim_src, strerror(errno)), -1;
	if (in3(a, sizeof a, TEST_IN) || copy_file(test_src, a, 0755, 0, 0))
		return snprintf(err, esz, "copy %s: %s", test_src, strerror(errno)), -1;
	/* (0.1.159) the iPod touch 4's own one is next to it (sb-ipod.dylib): the iPhone 4 keeps the one seen working */
	snprintf(pod, sizeof pod, "%.*s-ipod.dylib", (int)(strlen(sb_src) - 6), sb_src);
	if (is_ipod() && !access(pod, F_OK)) sb = pod;
	/* (0.1.164) only with the helper of iOS 3.1 to 3.1.3 (iOS 3.0's: ios30/sb.dylib) */
	sb_pace = !os1 && !os2 && !is_ipod() && fast_get() && !strstr(sb_src, "/ios30") && !access(gpuprobe_bin, X_OK);
	if (!in3(a, sizeof a, SB_IN) && copy_file(sb, a, 0755, 0, 0)) unlink(a); /* SpringBoard runs without it */
	return 0;
}

/* (0.1.131) for the helper in iOS 3's configd: iOS 4's DNS servers (its resolv.conf, IPv4 only), while iOS 4 is
 * still there; and its try mark off, so this start tries it */
static void L(const char *fmt, ...);
static int on_wifi(void) { /* en0 has an IPv4 address, not one it made up (169.254...) */
	struct ifaddrs *ifa, *i;
	int on = 0;
	if (getifaddrs(&ifa)) return 0;
	for (i = ifa; i && !on; i = i->ifa_next)
		if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !strcmp(i->ifa_name, "en0") && (i->ifa_flags & IFF_UP)) {
			const unsigned char *a = (const unsigned char *)&((struct sockaddr_in *)(void *)i->ifa_addr)->sin_addr;
			on = a[0] && !(a[0] == 169 && a[1] == 254);
		}
	freeifaddrs(ifa);
	return on;
}
static void net_ready(void) {
	const char *conf = "/private/var/run/resolv.conf";
	char p[1100], b[2048], out[128] = "";
	size_t l = 0;
	char *s;
	int fd, n = -1, k = 0;
#ifdef TEST
	conf = getenv("TEST_RESOLV") ? getenv("TEST_RESOLV") : "/nonexistent";
#endif
	if (!in3(p, sizeof p, "/private/var/log/thr0wback-net.try")) (void)unlink(p);
	if ((fd = open(conf, O_RDONLY)) >= 0) n = (int)read(fd, b, sizeof b - 1), close(fd);
	b[n > 0 ? n : 0] = 0;
	for (s = strtok(b, "\r\n"); s && k < 3; s = strtok(NULL, "\r\n")) {
		unsigned a[4];
		int e = 0;
		if (sscanf(s, "nameserver %u.%u.%u.%u%n", &a[0], &a[1], &a[2], &a[3], &e) != 4 || !e || (s[e] && s[e] != ' ')) continue;
		if (a[0] > 255 || a[1] > 255 || a[2] > 255 || a[3] > 255 || !a[0] || a[0] == 127) continue;
		l += (size_t)snprintf(out + l, sizeof out - l, "%u.%u.%u.%u\n", a[0], a[1], a[2], a[3]), k++;
	}
	if (in3(p, sizeof p, "/private/var/log/thr0wback-dns.txt")) return;
	(void)unlink(p); /* (never an old network's) */
	if (l && (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, out, l), close(fd);
	/* (0.1.133: iOS 4 keeps no resolv.conf, so "0 DNS servers" said nothing: whether it has an address on Wi-Fi) */
	L("Wi-Fi: iOS 4 %s (0.1.133)\n", on_wifi() ? "is connected" : "isn't connected");
}

/* after the test: the SpringBoard helper stays on #5 (so SpringBoard gets it) only if iOS 3 could load it */
static void sb_keep(void) {
	char p[1100], t[sizeof sb_res];
	if (!strcmp(sb_res, "ok")) {
		snprintf(sb_res, sizeof sb_res, "in");
		return;
	}
	if (!in3(p, sizeof p, SB_IN)) unlink(p);
	if (!strcmp(sb_res, "none")) snprintf(t, sizeof t, "not used (not in %s)", os_name);
	else if (!strncmp(sb_res, "no: ", 4)) snprintf(t, sizeof t, "not used (%s can't load it: %.340s)", os_name, sb_res + 4);
	else snprintf(t, sizeof t, "not used (%.380s)", sb_res);
	snprintf(sb_res, sizeof sb_res, "%s", t);
}

static int write_record(void) {
	char p[1100], line[64];
	int fd, n = snprintf(line, sizeof line, "prep %s ok\n", VERSION), r = -1;
	if (in3(p, sizeof p, PREP_FILE) || (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return -1;
	if (!write_all(fd, line, (size_t)n) && !fsync(fd)) r = 0;
	close(fd);
	return r;
}

static int check_files(char *err, size_t esz) {
	prep_status();
	if (pr.missing[0]) return snprintf(err, esz, "iOS 3 file missing: %s", pr.missing), -1;
	return 0;
}

/* 0.1.30.1: for the app's wheel: how big the phone's disk is, and iOS 3's part (#5). Reads two sizes, nothing else:
 * the disks are opened for reading only (only a writer's close makes the system read the partition table again). */
#ifdef TEST
static uint64_t disk_size(const char *dev) { /* TEST_DISK_MB, TEST_P5_MB (none: no #5) */
	const char *e = getenv(strcmp(dev, "/dev/rdisk0") ? "TEST_P5_MB" : "TEST_DISK_MB");
	return e ? strtoull(e, NULL, 10) << 20 : 0;
}
#else
static uint64_t disk_size(const char *dev) {
	uint32_t bs = 0;
	uint64_t n = 0;
	int fd = open(dev, O_RDONLY), ok;
	if (fd < 0) return 0;
	ok = !ioctl(fd, DKIOCGETBLOCKSIZE, &bs) && !ioctl(fd, DKIOCGETBLOCKCOUNT, &n);
	close(fd);
	return ok && bs && !(bs & (bs - 1)) ? n * bs : 0;
}
#endif

static int space(void) {
	uint64_t d = disk_size("/dev/rdisk0"), p = d && !os3f ? disk_size("/dev/rdisk0s5") : 0;
	if (!d) {
		printf("Can't read the disk's size.\n");
		return 1;
	}
	printf("space: phone %llu MB, iOS 3 ", (unsigned long long)(d >> 20));
	if (os3f && s2_ok) printf("folder\n"); /* (0.1.148) */
	else if (!p) printf("none\n");
	else printf("%llu MB%s\n", (unsigned long long)(p >> 20), os3f || step2_ok() ? "" : " (not filled yet)");
	return 0;
}

static int prep(void) {
	char err[1200] = "";
	int r = 1, n;
	printf("ios3_boot %s prep%s\n", VERSION, os_cmd);
	if (!(s2_ok = os_ok())) {
		if (os2) printf("NOT STARTED: %s isn't installed.\nFirst: Extras, New operating system.\n", os_name);
		else printf("NOT STARTED: %s.\nFirst: ios3_disk install\n", s2_why);
		return 1;
	}
	if (os2) printf("This changes only iOS 2's folder:\n"
	                " 1. moves iOS 2's phone program and\n    erase program to /Thr0wback/off\n"
	                " 2. adds this phone's model file\n    (copy of the 3G one)\n"
	                " 3. saves iOS 2's messages to a file\n"
	                " 4. puts the helper in, tests it\n"
	                "iOS 4 is not changed.\n");
	else if (os3f) printf("Getting iOS 3 ready, in its folder:\nits phone and erase programs are put\naside, the helper goes in, then a test.\niOS 4 is not changed.\n");
	else printf("This changes only #5 (iOS 3):\n"
	       " 1. moves iOS 3's phone program\n    (CommCenter) and erase program\n"
	       "    (obliteration) to /Thr0wback/off\n"
	       " 2. adds this phone's model file\n    (copy of the 3GS one)\n"
	       " 3. saves iOS 3's messages to a file\n"
	       " 4. puts the helper on #5, tests it\n"
	       "iOS 4 is not changed.\n");
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	if (!os2 && !os3f) printf("mounting #5...\n");
	if (mount5(1, err, sizeof err) || check_files(err, sizeof err)) goto out;
	printf("1. phone and erase programs\n");
	if ((n = turn_off(err, sizeof err)) < 0) goto out;
	prep_status();
	if (pr.risky_left) {
		snprintf(err, sizeof err, "%d phone/erase programs still on", pr.risky_left);
		goto out;
	}
	printf("   off: CommCenter %s, obliteration %s\n", pr.off_cc ? "yes" : "(none found)", pr.off_ob ? "yes" : "(none found)");
	printf("2. model file\n");
	if ((n = model_file(err, sizeof err)) < 0) goto out;
	printf("   %s%s\n", n ? "?? no model file to copy: " : is_ipod() ? "N81AP.plist is there" : "N90AP.plist is there", n ? model_src : "");
	printf("3. syslog file\n");
	if (syslog_on(err, sizeof err)) goto out;
	printf("   on\n4. helper\n");
	if (helper_put(err, sizeof err) || dev_up(err, sizeof err)) goto out;
	n = shim_test();
	printf("   test: %s\n", shim_out);
	if (out_warn[0]) printf("   (output may not be saved: %s)\n", out_warn);
	if (!n) {
		snprintf(err, sizeof err, "the helper doesn't work in %s", os_name);
		goto out;
	}
	if (write_record()) {
		snprintf(err, sizeof err, "can't write %s: %s", PREP_FILE, strerror(errno));
		goto out;
	}
	r = 0;
out:
	dev_down();
	sync();
	unmount5();
	if (r) printf("PREP NOT DONE: %s\nNothing on iOS 4 was changed.\nSend me a photo of this.\n", err);
	else printf("PREP DONE. Next: ios3_boot go%s\n(read what it says first)\n", os_cmd);
	return r;
}

/* ---------- go: the processes ---------- */

/* (0.1.175) the iPod: iOS 4's sound program and the one it needs stay on, for the iPod's buzz and click (nothing in them is changed) */
static int pod_sound;
static int pod_keeps(const char *name) { return pod_sound && (!strcmp(name, "mediaserverd") || !strcmp(name, "notifyd")); }
typedef struct {
	int pid;
	char name[17];
} proc_t_;

static int logfd = -1, log_full;
static size_t log_size;

static void L(const char *fmt, ...) { /* to the boot log */
	char b[600];
	va_list ap;
	int n;
	if (logfd < 0) return;
	va_start(ap, fmt);
	n = vsnprintf(b, sizeof b, fmt, ap);
	va_end(ap);
	if (n <= 0) return;
	if (n >= (int)sizeof b) n = (int)sizeof b - 1;
	if (log_size + (size_t)n > LOG_MAX && !strstr(b, " end: ") && strncmp(b, "restart", 7)) {
		if (!log_full) {
			log_full = 1;
			(void)write_all(logfd, "log full\n", 9);
		}
		return;
	}
	if (!write_all(logfd, b, (size_t)n)) log_size += (size_t)n;
}

typedef struct {
	char label[256];
	long long pid;
} job_t;
static job_t jobs[600]; /* iOS 4's launchd jobs, from get_jobs() */
static int njobs;

#ifdef TEST
static FILE *tprocs;
static int tdone, texit;
static int snap(proc_t_ *out, int max) { /* one line of TEST_PROCS: pid:name ... or "exit N" */
	char line[2048], *s;
	int m = 0;
	if (!tprocs || !fgets(line, sizeof line, tprocs)) return tdone = 1, 0;
	if (!strncmp(line, "exit ", 5)) return texit = atoi(line + 5), tdone = 2, -1;
	for (s = strtok(line, " \n"); s && m < max; s = strtok(NULL, " \n")) {
		char *c = strchr(s, ':');
		if (!c) continue;
		*c = 0;
		out[m].pid = atoi(s);
		snprintf(out[m].name, sizeof out[m].name, "%s", c + 1);
		m++;
	}
	return m;
}
static long tfake; /* the test's clock */
/* a pretend iOS 4 launchd for stop_ios4. TEST_JOBS can hold: "phone" = SpringBoard starts the Phone app again
 * when it ends (0.1.10 on the phone), "sbslow" = SpringBoard only ends when killed, "stuck" = a job launchd
 * won't remove, "slow" = a program that only ends when killed */
typedef struct {
	char label[96];
	int pid, alive, gone, pending;
} tjob_t;
static tjob_t tj[32];
static int ntj, tpid = 500;
static int tscen(const char *w) { return getenv("TEST_JOBS") && strstr(getenv("TEST_JOBS"), w); }
static void tj_add(const char *label, int alive) {
	if (ntj >= 32) return;
	memset(&tj[ntj], 0, sizeof tj[ntj]);
	snprintf(tj[ntj].label, sizeof tj[ntj].label, "%s", label);
	tj[ntj].pid = tpid++;
	tj[ntj++].alive = alive;
}
static void tj_setup(void) {
	if (ntj) return;
	tj_add("com.apple.syslogd", 1);
	tj_add("UIKitApplication:com.apple.mobilephone[0x7b29]", 1); /* GetJobs can list it before SpringBoard */
	tj_add("com.apple.mediaserverd", 1);
	tj_add("com.apple.SpringBoard", 1);
	tj_add("com.apple.notifyd", 0); /* loaded, not running */
	tj_add("com.openssh.sshd", 0); /* (0.1.89: left alone) */
	tj_add("0x1a2b3c.anonymous.sh", 1);
	if (tscen("stuck")) tj_add("com.example.stuck", 1);
	if (tscen("slow")) tj_add("com.example.slow", 1);
}
static tjob_t *tj_find(const char *label) {
	int i;
	for (i = 0; i < ntj; i++)
		if (!tj[i].gone && !strcmp(tj[i].label, label)) return &tj[i];
	return NULL;
}
static int tj_tough(const tjob_t *j) { /* ends only when killed */
	return (strstr(j->label, "SpringBoard") && tscen("sbslow")) || strstr(j->label, "slow");
}
static int get_jobs(void) {
	int i;
	tj_setup();
	if (getenv("TEST_NO_LAUNCHD")) return -1;
	njobs = 0;
	for (i = 0; i < ntj; i++)
		if (!tj[i].gone) {
			snprintf(jobs[njobs].label, sizeof jobs[njobs].label, "%s", tj[i].label);
			jobs[njobs++].pid = tj[i].alive ? tj[i].pid : 0;
		}
	return njobs;
}
static int remove_job(const char *label) { /* as launchd: a job being removed is gone for RemoveJob (ESRCH) */
	tjob_t *j = tj_find(label), *sb = tj_find("com.apple.SpringBoard");
	if (!j || j->pending) return ESRCH;
	if (strstr(label, "stuck")) return EPERM;
	if (!strcmp(label, "com.openssh.sshd")) printf("TEST BAD: sshd removed\n");
	if (j->alive && tj_tough(j)) {
		j->pending = 1;
		return 0;
	}
	j->gone = 1, j->alive = 0;
	if (strstr(label, "mobilephone") && sb && sb->alive && tscen("phone"))
		tj_add("UIKitApplication:com.apple.mobilephone[0x7c01]", 0); /* a new job, not running yet */
	return 0;
}
static int others(char *names, size_t sz, int sig) {
	int i, c = 0;
	size_t l = 0;
	tj_setup();
	if (names && sz) names[0] = 0;
	for (i = 0; i < ntj; i++) {
		tjob_t *j = &tj[i];
		const char *nm = strrchr(j->label, '.') ? strrchr(j->label, '.') + 1 : j->label;
		if (!j->alive || pod_keeps(nm)) continue;
		c++;
		if (names && l + strlen(nm) + 2 < sz) l += (size_t)snprintf(names + l, sz - l, "%s%s", l ? "," : "", nm);
		if (sig == SIGKILL || (sig == SIGTERM && !tj_tough(j))) {
			j->alive = 0;
			if (j->pending || strstr(j->label, "anonymous")) j->gone = 1; /* launchd lets go of those */
		}
	}
	return c;
}
static int alive(long long pid) {
	int i;
	for (i = 0; i < ntj; i++)
		if (tj[i].pid == pid && tj[i].alive) return 1;
	return 0;
}
static long tnap_us;
static void nap_us(unsigned us) { tnap_us += us; }
static void remount_ro(void) { L("iOS 4 /: read-only\n"); }
static pid_t start_ios3(void) { return 4242; }
static void xc_waits(const char *name, pid_t c, int still) { L("(test: where %s[%d] waits%s)\n", name, (int)c, still ? ", still" : ""); }
static pid_t wait_ios3(pid_t p, int *st) {
	(void)p;
	if (tdone == 2) return *st = texit << 8, 4242;
	if (tdone == 1) return *st = 9, 4242; /* ran out: as if killed */
	return 0;
}
static void save_kmsg(void) {
	const char *k = "AppleBCMWLAN: MAC address 00:11:22:33:44:55\nSandbox: launchd(1) deny mach-lookup x\n"
	                "AMFI: no code signature 0123456789abcdef0123\nIOSurface: failed to create\nsome ECID line\n";
	static char out[4096];
	size_t n = scrub(k, strlen(k), out, sizeof out);
	int fd = open(kmsglog, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0) (void)write_all(fd, out, n), close(fd);
}
static void nap(long el) { tfake += el < 180 ? 2 : el < 1800 ? 10 : 60; }
static void restart(void) {
	save_kmsg();
	if (os2) L("iOS 2 memory translator: %lu answered, %lu passed on, %lu unknown\n", vmx_done[0], vmx_done[1], vmx_done[2]);
	if (os1) L("iOS 1: code in plain memory (0.1.145): let run %lu, writable again %lu, couldn't %lu, both at once %s\n", nx_runs, nx_writes, nx_no,
	           nx_both < 0 ? "not tried" : nx_both ? "yes" : "no");
	L("restart: in 5 s\n");
	printf("REBOOT\n");
	exit(0);
}
#else
static int snap(proc_t_ *out, int max) { /* the running processes, without zombies */
	int mib[3] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL}, m = 0, tries;
	size_t len = 0, left;
	struct kinfo_proc *k = NULL, *p;
	for (tries = 0; tries < 3; tries++) {
		if (sysctl(mib, 3, NULL, &len, NULL, 0)) return -1;
		len += 32 * sizeof *k;
		if (!(k = malloc(len))) return -1;
		if (sysctl(mib, 3, k, &len, NULL, 0) == 0) break;
		free(k);
		k = NULL;
		if (errno != ENOMEM) return -1;
	}
	if (!k) return -1;
	for (p = k, left = len; left >= sizeof *p && m < max; left -= sizeof *p, p++) {
		if (p->kp_proc.p_stat == SZOMB_) continue;
		out[m].pid = p->kp_proc.p_pid;
		snprintf(out[m].name, sizeof out[m].name, "%s", p->kp_proc.p_comm);
		m++;
	}
	free(k);
	return m;
}

static void job_cb(const launch_data_t v, const char *key, void *ctx) {
	launch_data_t p;
	(void)ctx;
	if (njobs >= 600) return;
	snprintf(jobs[njobs].label, sizeof jobs[njobs].label, "%s", key);
	jobs[njobs].pid = 0;
	if (launch_data_get_type(v) == LD_DICT && (p = launch_data_dict_lookup(v, "PID")) && launch_data_get_type(p) == LD_INTEGER)
		jobs[njobs].pid = launch_data_get_integer(p);
	njobs++;
}

/* iOS 4's launchd jobs into jobs[]: how many, or -1 */
static int get_jobs(void) {
	launch_data_t m = launch_data_new_string("GetJobs"), r;
	if (!m) return -1;
	r = launch_msg(m);
	launch_data_free(m);
	if (!r) return -1;
	njobs = 0;
	if (launch_data_get_type(r) == LD_DICT) launch_data_dict_iterate(r, job_cb, NULL);
	else njobs = -1;
	launch_data_free(r);
	return njobs;
}

static int remove_job(const char *label) { /* 0, or an errno */
	launch_data_t m = launch_data_alloc(LD_DICT), s, r;
	int e = EINVAL;
	if (!m) return ENOMEM;
	if (!(s = launch_data_new_string(label)) || !launch_data_dict_insert(m, s, "RemoveJob")) {
		launch_data_free(m);
		return ENOMEM;
	}
	if ((r = launch_msg(m))) {
		if (launch_data_get_type(r) == LD_ERRNO) e = launch_data_get_errno(r);
		launch_data_free(r);
	} else
		e = errno ? errno : EIO;
	launch_data_free(m);
	return e;
}

/* processes other than the kernel, launchd and us: how many, their names into names */
static int others(char *names, size_t sz, int sig) {
	static proc_t_ p[1024];
	int n = snap(p, 1024), i, c = 0;
	size_t l = 0;
	pid_t self = getpid();
	if (names && sz) names[0] = 0;
	for (i = 0; i < n; i++) {
		if (p[i].pid <= 1 || p[i].pid == self || pod_keeps(p[i].name)) continue;
		c++;
		if (sig) kill(p[i].pid, sig);
		if (names && l + strlen(p[i].name) + 2 < sz) l += (size_t)snprintf(names + l, sz - l, "%s%s", l ? "," : "", p[i].name);
	}
	return n < 0 ? -1 : c;
}

static int alive(long long pid) { return pid > 0 && kill((pid_t)pid, 0) == 0; }

static void nap_us(unsigned us) { /* no division: armv7 would need a helper that iOS 4 may not have */
	for (; us >= 1000000; us -= 1000000) sleep(1);
	if (us) usleep(us);
}

static void remount_ro(void) {
	const char *a[] = {"/sbin/mount", "-u", "-r", "/", NULL};
	int r;
	sync();
	r = access(a[0], X_OK) ? -1 : run(a);
	if (r) L("iOS 4 /: still read-write (mount -ur: %d)\n", r);
	else L("iOS 4 /: read-only\n");
}

/* iOS 3's launchd: in a chroot on #5, with no bootstrap port (as process 1 has none) and the helper. Its
 * own output goes to OUT3 too; THR0WBACK_T0 tells the helper when this start began */
static pid_t start_ios3(void) {
	int i, nul, out, top, xc = (os1 || catch2) && xc_on(); /* (0.1.141: iOS 1's programs' crashes come here first) */
	pid_t c = fork();
	sigset_t s;
	if (c && xc) xc_off();
	if (c && (os1 || (catch2 && xc))) {
		pthread_t th;
		xc_going = 1;
		if (!pthread_create(&th, NULL, xc_run, NULL)) pthread_detach(th), xc_thr = 1; /* (0.1.145) */
	}
	if (c) {
		if (c > 0 && os2) vmx_adopt(c); /* (0.1.102) */
		return c;
	}
	for (i = 1; i < NSIG; i++) signal(i, SIG_DFL);
	sigemptyset(&s);
	sigprocmask(SIG_SETMASK, &s, NULL);
	task_set_bootstrap_port(mach_task_self(), MACH_PORT_NULL);
	if (os2) (void)setsid(); /* (0.1.107) a session of its own: its group's stop signals can't stop this process */
	if (chroot(mnt) || chdir("/")) _exit(120);
	umask(022);
	if ((nul = open("/dev/null", O_RDWR)) >= 0) dup2(nul, 0), dup2(nul, 1), dup2(nul, 2);
	if ((out = open(OUT3, O_WRONLY | O_APPEND | O_CREAT, 0644)) >= 0) dup2(out, 1), dup2(out, 2);
	top = getdtablesize();
	for (i = 3; i < top; i++) close(i);
	{
		char t[48];
		char *argv[] = {"/sbin/launchd", NULL};
		char *env[8];
		int k = 0;
		env[k++] = "DYLD_INSERT_LIBRARIES=" SHIM_IN, env[k++] = t;
		if (os1) env[k++] = "THR0WBACK_BOSS=1"; /* (0.1.143) only here, with iOS 4's programs stopped */
		if (os2) env[k++] = "DYLD_FORCE_FLAT_NAMESPACE=1"; /* (0.1.97) */
		if (bind_now) env[k++] = "DYLD_BIND_AT_LAUNCH=1";  /* (0.1.98) */
		if (catch2) env[k++] = "THR0WBACK_COPIES=1"; /* (0.1.158) launchd's copies say hello right away */
		env[k] = NULL;
		snprintf(t, sizeof t, "THR0WBACK_T0=%ld", (long)t0);
		if (os2) vmx_exec(argv[0], argv, env); /* (0.1.102) */
		execve(argv[0], argv, env);
	}
	_exit(121);
}

static pid_t wait_ios3(pid_t p, int *st) { return waitpid(p, st, WNOHANG); }

static void save_kmsg(void) {
	static char raw[65537], clean[70000];
	int n, fd;
	size_t m;
	if (!proc_kmsgbuf || (n = proc_kmsgbuf(raw, 65536)) <= 0) return;
	if (n > 65536) n = 65536;
	m = scrub(raw, (size_t)n, clean, sizeof clean);
	if ((fd = open(kmsglog, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) {
		(void)write_all(fd, clean, m);
		fsync(fd);
		close(fd);
	}
}

static void nap(long el) {
	if (os1) { /* (0.1.141) */
		int i;
		for (i = 0; i < 20; i++) {
			if (!xc_thr) xc_look(0);
			nap_ms(100);
		}
		return;
	}
	sleep(el < 180 ? 2 : el < 1800 ? 10 : 60);
}

/* the newest lines of a file iOS 3's programs write, on the disk now: a restart can lose them (0.1.23) */
static void fsync_in3(const char *path) {
	char p[1100];
	int fd;
	if (in3(p, sizeof p, path) || (fd = open(p, O_RDONLY)) < 0) return;
	(void)fsync(fd);
	close(fd);
}

static void restart(void) {
	save_kmsg();
	fsync_in3(OUT3);
	fsync_in3("/private/var/log/syslog");
	if (os1) {
		int sf = open(showlog, O_RDONLY);
		if (show_pid > 1) (void)kill(show_pid, SIGTERM), usleep(300000);
		if (sf >= 0) (void)fsync(sf), close(sf);
	}
	if (pace_pid > 1) (void)kill(pace_pid, SIGTERM); /* (0.1.164) */
	if (os2) L("iOS 2 memory translator: %lu answered, %lu passed on, %lu unknown\n", vmx_done[0], vmx_done[1], vmx_done[2]);
	if (os1) L("iOS 1: code in plain memory (0.1.145): let run %lu, writable again %lu, couldn't %lu, both at once %s\n", nx_runs, nx_writes, nx_no,
	           nx_both < 0 ? "not tried" : nx_both ? "yes" : "no");
	L("restart: in 5 s\n");
	if (logfd >= 0) fsync(logfd);
	sync();
	sleep(5);
	sync();
	reboot(0);
	L("restart failed: %s\n", strerror(errno));
	if (logfd >= 0) fsync(logfd);
	_exit(1);
}
#endif

/* ---------- go: room for iOS 3's crash logs (0.1.31) ---------- */

/* iOS 3's ReportCrash saves no more crash logs once its folder has 100 ("Could not save crash report to disk!"):
 * SpringBoard's crashes are only in iOS 3's syslog then. So before a start, when a folder has 40 or more, the older
 * ones go into a folder of their own in it (Thr0wback-old) and the newest 10 stay. Only iOS 3's own folders, on #5.
 * How many were moved; -1 if none could be (errno) */
#define OLD_CRASH "Thr0wback-old"
static int crash_room(void) {
	static struct {
		char name[256];
		time_t t;
	} f[512];
	static int ix[512];
	int d, moved = 0, err = 0;
	for (d = 0; crash_dirs[d]; d++) {
		char dir[1100], from[1400], to[1400], od[1200];
		int n = 0, i, j;
		DIR *dh;
		struct dirent *e;
		if (in3(dir, sizeof dir, crash_dirs[d]) || !(dh = opendir(dir))) continue;
		while ((e = readdir(dh)) && n < 512) {
			struct stat st;
			if (e->d_name[0] == '.' || strlen(e->d_name) > 255) continue;
			snprintf(from, sizeof from, "%s/%s", dir, e->d_name);
			if (lstat(from, &st) || !S_ISREG(st.st_mode)) continue;
			snprintf(f[n].name, sizeof f[n].name, "%s", e->d_name);
			f[n].t = st.st_mtime;
			ix[n] = n;
			n++;
		}
		closedir(dh);
		if (n < 40) continue;
		for (i = 1; i < n; i++) /* the newest first */
			for (j = i; j > 0 && f[ix[j]].t > f[ix[j - 1]].t; j--) {
				int t = ix[j];
				ix[j] = ix[j - 1], ix[j - 1] = t;
			}
		if (snprintf(od, sizeof od, "%s/%s", dir, OLD_CRASH) >= (int)sizeof od || (mkdir(od, 0755) && errno != EEXIST)) {
			err = errno;
			continue;
		}
		for (i = 10; i < n; i++) {
			snprintf(from, sizeof from, "%s/%s", dir, f[ix[i]].name);
			snprintf(to, sizeof to, "%s/%s", od, f[ix[i]].name);
			if (rename(from, to) == 0) moved++;
			else err = errno;
		}
	}
	if (!moved && err) return errno = err, -1;
	return moved;
}

/* ---------- go: stopping iOS 4 ---------- */

/* (0.1.89) jobs left alone: removing OpenSSH's (it waits for connections on port 22, sshd runs only for one) made
 * iOS 4's launchd busy for good, 400,000 mach calls a second (0.1.88): that was iOS 3's lag. Left there, it only
 * starts sshd if someone connects. */
static int kept(const char *label) { return !strcmp(label, "com.openssh.sshd") || (pod_sound && (!strcmp(label, "com.apple.mediaserverd") || !strcmp(label, "com.apple.notifyd"))); }

static int real_jobs(char *names, size_t sz) { /* launchd jobs still there, not counting anonymous ones */
	int i, c = 0;
	size_t l = 0;
	names[0] = 0;
	if (get_jobs() < 0) return -1;
	for (i = 0; i < njobs; i++)
		if (!strstr(jobs[i].label, "anonymous") && !kept(jobs[i].label)) {
			c++;
			if (l + strlen(jobs[i].label) + 2 < sz) l += (size_t)snprintf(names + l, sz - l, "%s%s", l ? "," : "", jobs[i].label);
		}
	return c;
}

/* (0.1.88) iOS 4's launchd's mach calls a second, over ms (-1: can't tell). 0.1.87: it was quiet while iOS 4 ran, and
 * 98% busy (408,000 mach calls a second) once iOS 4 was stopped: which step sets it off? */
static double pid1_rate(unsigned ms);
static int p1_busy; /* (it got busy: said once) */
static void p1_step(const char *what) {
	double r;
	if (p1_busy) return;
	r = pid1_rate(150);
	if (r > 20000) {
		p1_busy = 1;
		L("launchd[1] got busy after: %s (%d mach calls a second) (0.1.88)\n", what, (int)r);
	}
}

/* removes the jobs in jobs[] (only: just that one), not anonymous ones (programs launchd didn't start, like
 * us). How many; failures are logged. ESRCH is no failure: launchd is already removing that one. */
static int remove_jobs(const char *only, int *failed) {
	int i, e, removed = 0;
	for (i = 0; i < njobs; i++) {
		if (strstr(jobs[i].label, "anonymous") || jobs[i].pid == (long long)getpid() || kept(jobs[i].label)) continue;
		if (only && strcmp(jobs[i].label, only)) continue;
		e = remove_job(jobs[i].label); /* (0.1.90: no look at launchd after each one: that took 30 s) */
		if (!e) removed++;
		else if (e != ESRCH) {
			(*failed)++;
			L("iOS 4: can't remove %.80s (%d)\n", jobs[i].label, e);
		}
	}
	return removed;
}

/* waits up to secs for the other programs to end, then ends them: SIGTERM, then SIGKILL */
static void end_others(int secs) {
	char names[400];
	int left = 0, w;
	for (w = 0; w < secs * 2; w++) {
		if ((left = others(NULL, 0, 0)) <= 0) return;
		nap_us(500000);
	}
	others(names, sizeof names, 0);
	L("iOS 4: %d left after %d s: %s\n", left, secs, names);
	others(NULL, 0, SIGTERM);
	nap_us(2000000);
	L("iOS 4: killed %d\n", others(NULL, 0, SIGKILL));
	nap_us(1000000);
}

/* 0: only the kernel, launchd and we are left. -1: nothing was stopped. -2: iOS 4 is half stopped */
static int stop_ios4(void) {
	int n, i, removed = 0, failed = 0, w, round;
	long long sb = 0;
	char names[400];
#ifdef TEST
	if (getenv("TEST_STOP")) {
		L("iOS 4: jobs still there (1): com.apple.SpringBoard\n");
		return atoi(getenv("TEST_STOP"));
	}
#endif
	if ((n = get_jobs()) <= 0) {
		L("iOS 4: can't list its jobs (%d): nothing stopped\n", n);
		return -1;
	}
	/* SpringBoard first, and wait until it has ended: while it runs, it starts apps again when they end
	 * (0.1.10: it started the Phone app again, and that job stayed) */
	for (i = 0; i < njobs; i++)
		if (!strcmp(jobs[i].label, "com.apple.SpringBoard")) sb = jobs[i].pid;
	removed += remove_jobs("com.apple.SpringBoard", &failed);
	for (w = 0; w < 20 && alive(sb); w++) nap_us(500000);
	if (alive(sb)) L("iOS 4: SpringBoard still running after 10 s\n");
	removed += remove_jobs(NULL, &failed);
	L("iOS 4: %d jobs, %d removed, %d failed\n", n, removed, failed);
	for (i = 0; i < njobs; i++)
		if (kept(jobs[i].label)) L("iOS 4: left alone: %s (0.1.89)\n", jobs[i].label);
	p1_step("all jobs removed");
	end_others(20);
	p1_step("the other programs ended");
	/* jobs added while it stopped: remove them too, a few rounds */
	for (round = 0; round < 5 && (n = real_jobs(names, sizeof names)) > 0; round++) {
		i = remove_jobs(NULL, &failed);
		L("iOS 4: %d jobs again, %d removed: %s\n", n, i, names);
		end_others(5);
		nap_us(500000);
		if (!i) break; /* nothing new could be removed: more rounds won't help */
	}
	/* a job launchd still has could start its program again: then iOS 3 must not start */
	for (w = 0; w < 10 && (n = real_jobs(names, sizeof names)) != 0; w++) nap_us(500000);
	if (n != 0) {
		L("iOS 4: jobs still there (%d): %s\n", n, names);
		return -2;
	}
	for (w = 0; w < 6 && others(NULL, 0, 0) != 0; w++) nap_us(500000);
	if ((n = others(names, sizeof names, 0)) != 0) {
		L("iOS 4: still running (%d): %s\n", n, names);
		return -2;
	}
	L("iOS 4: stopped\n");
	return 0;
}

static int has(const proc_t_ *p, int n, const proc_t_ *x) {
	int i;
	for (i = 0; i < n; i++)
		if (p[i].pid == x->pid && !strcmp(p[i].name, x->name)) return 1;
	return 0;
}

static int has_pid(const proc_t_ *p, int n, int pid) {
	int i;
	for (i = 0; i < n; i++)
		if (p[i].pid == pid) return 1;
	return 0;
}

/* writes what starts and ends until iOS 3's launchd ends, then restarts the phone */
static void gpu_test(long el, long sb_up);

/* ---------- 0.1.84: how much of the main chip each program uses ---------- */

/* Each look of the watcher (every 2 s at first), once 10 s or more have gone by: each program's time on the main chip
 * since the last one (iOS 4's proc_pidinfo, task info: its threads' time, the ended ones too), against the time that
 * went by. The A4 has one core, so all of them together is 100% at most. Logged when the chip was busy (all of it 50%+
 * or one program 30%+), and once at the first look: "cpu, last N s: all X%: name Y%, ..." (40 lines at most) */
typedef struct {
	uint64_t vsize, rsize, user, sys, tuser, tsys;
	int32_t policy, faults, pageins, cow, msent, mrecv, smach, sunix, csw, threads, running, prio;
} ptask_t_; /* struct proc_taskinfo */
#ifdef TEST
static int cpu_time(int pid, uint64_t *t, ptask_t_ *ti) { /* (made up: pid 7's program busy, in ns) */
	*t = (uint64_t)tfake * (pid == (getenv("TEST_BUSY") ? atoi(getenv("TEST_BUSY")) : 7) ? 800000000ull : 20000000ull);
	memset(ti, 0, sizeof *ti);
	ti->sunix = (int32_t)(tfake * 5000), ti->smach = (int32_t)(tfake * (300 + pid * 10)), ti->csw = (int32_t)(tfake * 900), ti->threads = 3, ti->running = 1;
	ti->msent = (int32_t)(tfake * pid);
	return 1;
}
static double cpu_now(void) { return (double)tfake; }
static int cpu_unit_ns(void) { return 1; }
static double cpu_tick_ns(void) { return 1.0; }
#else
static int cpu_time(int pid, uint64_t *t, ptask_t_ *ti) {
	static int (*pi)(int, int, uint64_t, void *, int);
	static int looked;
	if (!looked++) pi = (int (*)(int, int, uint64_t, void *, int))dlsym(RTLD_DEFAULT, "proc_pidinfo");
	if (!pi || pi(pid, 4, 0, ti, (int)sizeof *ti) != (int)sizeof *ti) return 0;
	*t = ti->user + ti->sys;
	return 1;
}
static double cpu_now(void) {
	static int (*gtod)(struct timeval *, void *);
	static int looked;
	struct timeval tv;
	if (!looked++) gtod = (int (*)(struct timeval *, void *))dlsym(RTLD_DEFAULT, "gettimeofday");
	if (!gtod || gtod(&tv, NULL)) return (double)time(NULL);
	return (double)tv.tv_sec + tv.tv_usec / 1e6;
}
static int cpu_unit_ns(void) { return -1; } /* (not known: worked out from the numbers) */
static double cpu_tick_ns(void) { /* the kernel's clock ticks in ns (mach_timebase_info) */
	struct { uint32_t numer, denom; } tb = {0, 0};
	int (*mtb)(void *) = (int (*)(void *))dlsym(RTLD_DEFAULT, "mach_timebase_info");
	if (mtb && !mtb(&tb) && tb.numer && tb.denom) return (double)tb.numer / tb.denom;
	return 1.0;
}
#endif

static double u64d(uint64_t x) { return (double)(uint32_t)(x >> 32) * 4294967296.0 + (double)(uint32_t)x; } /* (no helper call) */
static struct { int pid; uint64_t t, sys; int32_t sunix, smach, msent, mrecv, csw, threads, running; } cpu_was[1024];
static int cpu_n, cpu_lines, cpu_unit; /* (unit: 1 ns, 2 clock ticks, 0 not known yet) */
static double cpu_at;
static void cpu_meter(long el, proc_t_ *cur, int nc) {
	static __typeof__(cpu_was[0]) nw[1024];
	struct { double v; int i, w, o; } top[3] = {{0, -1, -1, -1}, {0, -1, -1, -1}, {0, -1, -1, -1}};
	static int details, talks;
	struct { double r; int i; int32_t sent; } talk[3] = {{0, -1, 0}, {0, -1, 0}, {0, -1, 0}}; /* (0.1.86) */
	double now = cpu_now(), wall = now - cpu_at, all = 0, k, tick;
	int i, j, m = 0, first = cpu_at == 0;
	char line[300];
	size_t l;
	if (!first && wall < 10) return;
	for (i = 0; i < nc && m < 1024; i++) {
		uint64_t t;
		ptask_t_ ti;
		int w;
		if (!cpu_time(cur[i].pid, &t, &ti)) continue;
		nw[m].pid = cur[i].pid, nw[m].t = t, nw[m].sys = ti.sys, nw[m].sunix = ti.sunix, nw[m].smach = ti.smach;
		nw[m].msent = ti.msent, nw[m].mrecv = ti.mrecv, nw[m].csw = ti.csw, nw[m].threads = ti.threads, nw[m].running = ti.running;
		m++;
		for (w = 0; w < cpu_n && cpu_was[w].pid != cur[i].pid; w++)
			;
		if (w < cpu_n && cur[i].pid != 1 && ti.smach >= cpu_was[w].smach) { /* (0.1.86) mach calls a second: who talks */
			double r = (double)(ti.smach - cpu_was[w].smach);
			for (j = 0; j < 3; j++)
				if (r > talk[j].r) {
					int q;
					for (q = 2; q > j; q--) talk[q] = talk[q - 1];
					talk[j].r = r, talk[j].i = i, talk[j].sent = ti.msent - cpu_was[w].msent;
					break;
				}
		}
		if (w < cpu_n && t >= cpu_was[w].t) {
			double d = u64d(t - cpu_was[w].t);
			all += d;
			for (j = 0; j < 3; j++)
				if (d > top[j].v) {
					int q;
					for (q = 2; q > j; q--) top[q] = top[q - 1];
					top[j].v = d, top[j].i = i, top[j].w = m - 1, top[j].o = w;
					break;
				}
		}
	}
	if (first || wall <= 0) goto keep;
	if (!cpu_unit) { /* ns, or the kernel's clock ticks: as ticks, a busy chip would be over 100% if they were ns */
		tick = cpu_tick_ns();
		if (cpu_unit_ns() == 1 || tick < 1.5) cpu_unit = 1;
		else if (all * tick / 1e9 / wall > 1.3) cpu_unit = 1;
		else if (all / 1e9 / wall > 0.05 || all * tick / 1e9 / wall > 0.3) cpu_unit = 2;
		if (cpu_unit) L("%5ld cpu: the kernel counts a program's time in %s (0.1.84)\n", el, cpu_unit == 1 ? "ns" : "clock ticks");
		else goto keep; /* (too quiet to tell yet) */
	}
	k = 100.0 / 1e9 / wall * (cpu_unit == 2 ? cpu_tick_ns() : 1.0);
	if (cpu_lines >= 40 || (all * k < 50 && top[0].v * k < 30 && cpu_lines)) goto keep;
	cpu_lines++;
	l = (size_t)snprintf(line, sizeof line, "%5ld cpu, last %d s: all %d%%:", el, (int)(wall + 0.5), (int)(all * k + 0.5));
	for (j = 0; j < 3 && top[j].i >= 0 && l + 40 < sizeof line; j++) /* (0.1.85: with its pid: two are called launchd) */
		l += (size_t)snprintf(line + l, sizeof line - l, "%s %s[%d] %d%%", j ? "," : "", cur[top[j].i].name, cur[top[j].i].pid,
		                      (int)(top[j].v * k + 0.5));
	L("%s\n", line);
	if (top[0].i >= 0 && top[0].v * k >= 30 && details < 12) { /* (0.1.85) the busiest one: what it does, a second */
		__typeof__(nw[0]) *a = &cpu_was[top[0].o], *b = &nw[top[0].w];
		double sysp = b->sys >= a->sys ? u64d(b->sys - a->sys) * k : -1;
		details++;
		L("%5ld   %s[%d]: in the kernel %d%%; a second: %d unix calls, %d mach calls, %d messages sent, %d got, %d switches; "
		  "%d threads, %d running (0.1.85)\n",
		  el, cur[top[0].i].name, cur[top[0].i].pid, (int)(sysp + 0.5), (int)((b->sunix - a->sunix) / wall), (int)((b->smach - a->smach) / wall),
		  (int)((b->msent - a->msent) / wall), (int)((b->mrecv - a->mrecv) / wall), (int)((b->csw - a->csw) / wall), b->threads, b->running);
	}
	if (top[0].i >= 0 && cur[top[0].i].pid == 1 && top[0].v * k >= 30 && talks < 12 && talk[0].i >= 0) {
		/* (0.1.86) iOS 4's launchd (pid 1) busy in mach calls (0.1.85): which other programs make the most of them */
		char tl[300];
		size_t tn = 0;
		talks++;
		for (j = 0; j < 3 && talk[j].i >= 0 && tn + 60 < sizeof tl; j++)
			tn += (size_t)snprintf(tl + tn, sizeof tl - tn, "%s %s[%d] %d (%d sent)", j ? "," : "", cur[talk[j].i].name, cur[talk[j].i].pid,
			                       (int)(talk[j].r / wall), (int)(talk[j].sent / wall));
		L("%5ld   the most mach calls a second, besides launchd[1]:%s (0.1.86)\n", el, tl);
	}
keep:
	memcpy(cpu_was, nw, (size_t)m * sizeof nw[0]);
	cpu_n = m;
	cpu_at = now;
}

static double pid1_rate(unsigned ms) {
	uint64_t t;
	ptask_t_ a, b;
	if (!cpu_time(1, &t, &a)) return -1;
	nap_us(ms * 1000);
#ifdef TEST
	{
		static int calls;
		if (getenv("TEST_P1")) return ++calls >= atoi(getenv("TEST_P1")) ? 300000 : 0;
	}
#endif
	if (!cpu_time(1, &t, &b)) return -1;
	return (double)(b.smach - a.smach) * 1000.0 / ms;
}

/* (0.1.87) iOS 4's launchd (pid 1) for 3 s, before iOS 3 starts: is it busy already (0.1.86: 300,000 mach calls a
 * second while iOS 3 ran, but the others made few)? */
__attribute__((unused)) static void pid1_check(const char *when) {
	uint64_t t0, t1;
	ptask_t_ a, b;
	double w0, wall, tick, p;
	if (!cpu_time(1, &t0, &a)) {
		L("launchd[1], %s: can't look (0.1.87)\n", when);
		return;
	}
	w0 = cpu_now();
	nap_us(3000000);
#ifdef TEST
	tfake += 3;
#endif
	if (!cpu_time(1, &t1, &b) || (wall = cpu_now() - w0) <= 0) {
		L("launchd[1], %s: can't tell (0.1.87)\n", when);
		return;
	}
	tick = cpu_tick_ns();
	p = t1 >= t0 ? u64d(t1 - t0) * tick / 1e9 / wall * 100 : -1;
	if (p > 130) p /= tick; /* (ns, not clock ticks) */
	L("launchd[1], %s: %d%% of the chip; a second: %d mach calls, %d unix calls, %d messages sent, %d got, %d switches; %d threads (0.1.87)\n",
	  when, (int)(p + 0.5), (int)((b.smach - a.smach) / wall), (int)((b.sunix - a.sunix) / wall), (int)((b.msent - a.msent) / wall),
	  (int)((b.mrecv - a.mrecv) / wall), (int)((b.csw - a.csw) / wall), b.threads);
}

/* (0.1.124) 0.1.123's iOS 2 ran for about 4 minutes, then the kernel had no room left for its own small memory ("zalloc:
 * kalloc.8192 retry fail 3") and the phone crashed. Which part of it grows: the kernel's own list (what zprint shows:
 * names and sizes only), looked at every 30 s: all of it, and the four that grew the most since the first look */
#ifdef TEST
static void zone_watch(long el) { (void)el; }
#else
#include <mach_debug/zone_info.h>
#define ZW_MAX 256
static void zone_watch(long el) {
	typedef kern_return_t (*hzi_f)(mach_port_t, zone_name_array_t *, mach_msg_type_number_t *, zone_info_array_t *, mach_msg_type_number_t *);
	static struct { char name[sizeof(zone_name_t) + 1]; long size, n; } base[ZW_MAX];
	static int nb = -1, off;
	static long all0;
	static hzi_f f;
	zone_name_array_t nm = NULL;
	zone_info_array_t zi = NULL;
	mach_msg_type_number_t nn = 0, ni = 0, zn, i;
	int top[4] = {-1, -1, -1, -1}, j, k;
	long grew[4] = {0, 0, 0, 0}, all = 0;
	char line[420];
	size_t l;
	mach_port_t h;
	kern_return_t r;
	if (off) return;
	if (!f && !(f = (hzi_f)dlsym(RTLD_DEFAULT, "host_zone_info"))) {
		off = 1, L("%5ld kernel memory: no way to ask (0.1.124)\n", el);
		return;
	}
	h = mach_host_self();
	r = f(h, &nm, &nn, &zi, &ni);
	(void)mach_port_deallocate(mach_task_self(), h);
	if (r) {
		off = 1, L("%5ld kernel memory: the kernel doesn't say (%x) (0.1.124)\n", el, (unsigned)r);
		return;
	}
	zn = ni;
	if (ni > nn) ni = nn;
	for (i = 0; i < ni; i++) all += (long)zi[i].zi_cur_size;
	if (nb < 0) {
		for (nb = 0; nb < (int)ni && nb < ZW_MAX; nb++) {
			memcpy(base[nb].name, nm[nb].zn_name, sizeof(zone_name_t));
			base[nb].name[sizeof(zone_name_t)] = 0;
			base[nb].size = (long)zi[nb].zi_cur_size, base[nb].n = zi[nb].zi_count;
		}
		all0 = all;
		L("%5ld kernel memory: %ld KB in %d parts (0.1.124)\n", el, all >> 10, (int)ni);
	} else {
		/* (the parts are always listed in the same order; a new one comes at the end) */
		for (i = 0; i < ni && (int)i < nb; i++) {
			long g = (long)zi[i].zi_cur_size - base[i].size;
			if (strncmp(base[i].name, nm[i].zn_name, sizeof(zone_name_t))) continue;
			for (j = 0; j < 4 && g <= grew[j]; j++)
				;
			if (j == 4) continue;
			for (k = 3; k > j; k--) top[k] = top[k - 1], grew[k] = grew[k - 1];
			top[j] = (int)i, grew[j] = g;
		}
		l = (size_t)snprintf(line, sizeof line, "%5ld kernel memory: %ld KB (%+ld):", el, all >> 10, (all - all0) >> 10);
		for (j = 0; j < 4 && top[j] >= 0 && l < sizeof line; j++)
			l += (size_t)snprintf(line + l, sizeof line - l, " %s +%ld KB (%d, was %ld)%s", base[top[j]].name, grew[j] >> 10,
			                      (int)zi[top[j]].zi_count, base[top[j]].n, j < 3 && top[j + 1] >= 0 ? "," : "");
		L("%s\n", line);
	}
	if (nm) (void)vm_deallocate(mach_task_self(), (vm_address_t)nm, nn * sizeof *nm);
	if (zi) (void)vm_deallocate(mach_task_self(), (vm_address_t)zi, zn * sizeof *zi);
}
#endif

/* (0.1.107) 0.1.106's boot log stopped at 10 s and its stall watcher (a thread in this process) wrote nothing:
 * the whole process stopped. So the watcher is now a process of its own (the guard, made before any other thread,
 * in its own session): every second it checks this process and iOS 2's launchd; if one was stopped (a stop
 * signal) or suspended, it writes that and lets it go on; if the watch loop doesn't go round for 15 s, it writes
 * where each of this process's threads is (every 20 s while it lasts) */
#ifndef TEST
static volatile long *wd_sh; /* shared with the guard: [0] the watch loop's rounds, [1] iOS 2's launchd's pid */
static void wd_where(task_t t, const char *who, thread_act_t th) {
	arm_thread_state_t st;
	struct thread_basic_info bi;
	mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT, bn = THREAD_BASIC_INFO_COUNT;
	char line[900];
	size_t l;
	uint32_t fp, ra[10];
	int k, nra = 0;
	vm_size_t got;
	memset(&bi, 0, sizeof bi);
	(void)thread_info(th, THREAD_BASIC_INFO, (thread_info_t)&bi, &bn);
	if (thread_get_state(th, ARM_THREAD_STATE, (thread_state_t)&st, &n)) {
		L("      guard: %s: can't read it\n", who);
		return;
	}
	ra[nra++] = st.__pc, ra[nra++] = st.__lr;
	for (fp = st.__r[7], k = 0; fp && !(fp & 3) && k < 8 && nra < 10; k++) { /* (frames: r7, then saved r7 and lr) */
		uint32_t f[2];
		if (fp < st.__sp || fp - st.__sp > (1u << 20)) break;
		got = 0;
		if (vm_read_overwrite(t, fp, 8, (vm_address_t)f, &got) || got != 8) break;
		ra[nra++] = f[1], fp = f[0];
	}
	l = (size_t)snprintf(line, sizeof line, "      guard: %s (state %d, stops %d) at", who, (int)bi.run_state, (int)bi.suspend_count);
	for (k = 0; k < nra && l < sizeof line - 80; k++) {
		Dl_info di;
		memset(&di, 0, sizeof di);
		if (dladdr((void *)(uintptr_t)ra[k], &di) && di.dli_sname)
			l += (size_t)snprintf(line + l, sizeof line - l, "%s %s+%lu", k ? ";" : "", di.dli_sname,
			                      (unsigned long)(ra[k] - (uint32_t)(uintptr_t)di.dli_saddr));
		else
			l += (size_t)snprintf(line + l, sizeof line - l, "%s %x", k ? ";" : "", ra[k]);
	}
	L("%s\n", line);
}
static int wd_stopped(pid_t pid) { /* 1 = stopped by a signal, 0 = not, -1 = gone */
	struct kinfo_proc k;
	size_t n = sizeof k;
	int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
	memset(&k, 0, sizeof k);
	if (sysctl(mib, 4, &k, &n, NULL, 0) || n != sizeof k || k.kp_proc.p_pid != pid) return -1;
	return k.kp_proc.p_stat == 4; /* SSTOP */
}
static void wd_guard(pid_t me) {
	long seen = -1, nstop = 0, nsusp = 0, l2stop = 0;
	unsigned long same = 0, next = 15;
	task_t t = MACH_PORT_NULL;
	int i;
	(void)setsid();
	for (i = 1; i < NSIG; i++)
		if (i != SIGKILL && i != SIGSTOP) signal(i, SIG_IGN);
	if (task_for_pid(mach_task_self(), me, &t)) t = MACH_PORT_NULL;
	for (;;) {
		long el;
		int s;
		pid_t l2 = (pid_t)wd_sh[1];
		sleep(1);
		el = (long)(time(NULL) - t0);
		if ((s = wd_stopped(me)) < 0) {
			L("%5ld guard: ios3_boot is gone (it ended or was killed)%s\n", el,
			  l2 > 1 ? (wd_stopped(l2) < 0 ? "; iOS 2's launchd is gone too" : "; iOS 2's launchd still runs") : "");
			if (logfd >= 0) fsync(logfd);
			_exit(0);
		}
		if (s > 0) {
			if (nstop++ < 20) L("%5ld guard: ios3_boot was stopped (a stop signal): let it go on\n", el);
			(void)kill(me, SIGCONT);
		}
		if (t) {
			struct task_basic_info bi;
			mach_msg_type_number_t n = TASK_BASIC_INFO_COUNT;
			if (!task_info(t, TASK_BASIC_INFO, (task_info_t)&bi, &n) && bi.suspend_count > 0) {
				if (nsusp++ < 20) {
					thread_act_array_t th = NULL;
					mach_msg_type_number_t nt = 0, j;
					L("%5ld guard: ios3_boot was suspended (%d), its threads:\n", el, (int)bi.suspend_count);
					if (!task_threads(t, &th, &nt)) { /* (0.1.108) where they were, before it goes on */
						for (j = 0; j < nt && j < 8; j++) {
							char who[32];
							snprintf(who, sizeof who, "thread %u%s", (unsigned)j, j ? "" : " (main)");
							wd_where(t, who, th[j]);
						}
						for (j = 0; j < nt; j++) (void)mach_port_deallocate(mach_task_self(), th[j]);
						(void)vm_deallocate(mach_task_self(), (vm_address_t)th, nt * sizeof th[0]);
					}
					L("      guard: let it go on\n");
					if (logfd >= 0) fsync(logfd);
				}
				(void)task_resume(t);
			}
		}
		if (l2 > 1 && wd_stopped(l2) > 0) {
			if (l2stop++ < 20) L("%5ld guard: iOS 2's launchd was stopped (a stop signal): let it go on\n", el);
			(void)kill(l2, SIGCONT);
		}
		if (wd_sh[0] != seen) {
			seen = wd_sh[0], same = 0, next = 15;
			continue;
		}
		if (++same >= next) {
			thread_act_array_t th = NULL;
			mach_msg_type_number_t nt = 0, j;
			next += 20;
			L("%5ld guard: the watch loop hasn't gone round for %lu s\n", el, same);
			if (t && !task_threads(t, &th, &nt)) {
				for (j = 0; j < nt && j < 8; j++) {
					char who[32];
					snprintf(who, sizeof who, "thread %u%s", (unsigned)j, j ? "" : " (main)");
					wd_where(t, who, th[j]);
				}
				for (j = 0; j < nt; j++) (void)mach_port_deallocate(mach_task_self(), th[j]);
				(void)vm_deallocate(mach_task_self(), (vm_address_t)th, nt * sizeof th[0]);
			} else
				L("      guard: can't see its threads\n");
			if (logfd >= 0) fsync(logfd);
		}
	}
}
/* (0.1.108) 0.1.107's guard saw this process suspended at 13 s and gone at 14 s: a crash (the crash handler
 * suspends it). Its own handler instead: the crash goes straight to a signal here, which writes where */
static char wd_alt[16384];
static void wd_crash(int sig, siginfo_t *si, void *uv) {
	ucontext_t *uc = uv;
	uint32_t pc = 0, lr = 0, far = 0, sp = 0;
	char line[600];
	Dl_info a, b;
	int n, who = heal_who();
	uint32_t tls = tls_now();
	if (who >= 0 && heal[who].tls && tls != heal[who].tls) tls_put(heal[who].tls); /* (0.1.158) before anything that needs it */
	if (uc && uc->uc_mcontext)
		pc = uc->uc_mcontext->__ss.__pc, lr = uc->uc_mcontext->__ss.__lr, sp = uc->uc_mcontext->__ss.__sp,
		far = uc->uc_mcontext->__es.__far;
	memset(&a, 0, sizeof a), memset(&b, 0, sizeof b);
	(void)dladdr((void *)(uintptr_t)pc, &a), (void)dladdr((void *)(uintptr_t)lr, &b);
	n = snprintf(line, sizeof line,
	             "%5ld CRASH: ios3_boot signal %d (code %d, address %lx) in the %s thread at %x %s+%lu; from %x %s+%lu; sp %x\n",
	             (long)(time(NULL) - t0), sig, si ? si->si_code : 0, si ? (unsigned long)(uintptr_t)si->si_addr : 0UL,
	             who >= 0 ? heal[who].name : "main (or another)", pc, a.dli_sname ? a.dli_sname : "?",
	             (unsigned long)(pc - (uint32_t)(uintptr_t)a.dli_saddr), lr, b.dli_sname ? b.dli_sname : "?",
	             (unsigned long)(lr - (uint32_t)(uintptr_t)b.dli_saddr), sp);
	if (n > 0 && logfd >= 0) (void)write(logfd, line, (size_t)(n < (int)sizeof line ? n : (int)sizeof line - 1)), fsync(logfd);
	/* (0.1.109) stopped in a kernel call (a sleep, a wait): nothing here went wrong, someone sent it: go on */
	if (a.dli_sname && (!strcmp(a.dli_sname, "__semwait_signal") || !strcmp(a.dli_sname, "mach_msg_trap") ||
	                    !strcmp(a.dli_sname, "__select") || !strcmp(a.dli_sname, "wait4") || !strcmp(a.dli_sname, "read") ||
	                    !strcmp(a.dli_sname, "write") || !strcmp(a.dli_sname, "fsync"))) {
		if (logfd >= 0) (void)write(logfd, "      (sent by someone: ignored, it goes on)\n", 45);
		return;
	}
	if (who >= 0 && heals < 8 && uc && uc->uc_mcontext) { /* (0.1.158) what it was doing, and whether its own memory was lost */
		const uint32_t *g = (const uint32_t *)&uc->uc_mcontext->__ss;
		uint16_t w[8];
		vm_size_t got = 0;
		memset(w, 0, sizeof w);
		(void)vm_read_overwrite(mach_task_self(), (pc & ~1u) - 8, sizeof w, (vm_address_t)w, &got);
		n = snprintf(line, sizeof line,
		             "      far %x; its own memory: %x now, %x at its start; r0-r12 %x %x %x %x %x %x %x %x %x %x %x %x %x; cpsr %x; code %04x %04x %04x %04x [%04x] %04x %04x %04x\n",
		             far, tls, heal[who].tls, g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7], g[8], g[9], g[10], g[11], g[12],
		             uc->uc_mcontext->__ss.__cpsr, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
		if (n > 0 && logfd >= 0) (void)write(logfd, line, (size_t)(n < (int)sizeof line ? n : (int)sizeof line - 1)), fsync(logfd);
	}
	heal_back(who, sig); /* (0.1.158: that thread goes round again) */
	signal(sig, SIG_DFL);
}
static void wd_catch(void) {
	stack_t ss;
	struct sigaction sa;
	int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT, SIGSYS}, i;
	(void)task_set_exception_ports(mach_task_self(), EXC_MASK_ALL, MACH_PORT_NULL, EXCEPTION_DEFAULT, 0);
	memset(&ss, 0, sizeof ss);
	ss.ss_sp = wd_alt, ss.ss_size = sizeof wd_alt;
	(void)sigaltstack(&ss, NULL);
	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = wd_crash, sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
	for (i = 0; i < (int)(sizeof sigs / sizeof sigs[0]); i++) (void)sigaction(sigs[i], &sa, NULL);
}
/* made before the translator's thread, so the guard is a copy with one thread (nothing locked in it) */
static void wd_start(void) {
	pid_t me = getpid(), g;
	void *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
	if (m == MAP_FAILED) {
		L("guard: can't start (no shared page)\n");
		return;
	}
	wd_sh = m, wd_sh[0] = 0, wd_sh[1] = 0;
	if ((g = fork()) == 0) wd_guard(me);
	if (g > 0) vmx_guard = g; /* (0.1.111) never one of the translator's */
	wd_catch(); /* (0.1.108: here only, not in the guard) */
	if (g < 0) L("guard: can't start (%s)\n", strerror(errno));
	else L("guard: on, pid %d (0.1.107)\n", (int)g);
}
static void wd_round(void) { if (wd_sh) wd_sh[0]++; }
static void wd_launchd(pid_t p) { if (wd_sh) wd_sh[1] = p; }
#else
static void wd_start(void) {}
static void wd_round(void) {}
static void wd_launchd(pid_t p) { (void)p; }
#endif

static void watch(pid_t l3, proc_t_ *prev, int np) {
	static proc_t_ cur[1024];
	int nc, i, st = 0, sb_n = 0, sb_pid = 0, sb_ok = 0, gt = 0;
	long el, klast = 0, sb_t = 0, w1 = 0;
	int stk = 0; /* (0.1.153) how often SpringBoard stood still */
	for (;;) {
		pid_t w = wait_ios3(l3, &st);
		wd_round();
		el = (long)(time(NULL) - t0);
#ifdef TEST
		el += tfake;
#endif
		if (w == l3) {
			if (WIFEXITED(st)) L("%5ld end: iOS 3 launchd exit %d\n", el, WEXITSTATUS(st));
			else if (WIFSIGNALED(st)) L("%5ld end: iOS 3 launchd signal %d\n", el, WTERMSIG(st));
			else L("%5ld end: iOS 3 launchd status %d\n", el, st);
			break;
		}
		if ((nc = snap(cur, 1024)) >= 0) {
			for (i = 0; i < nc; i++)
				if (!has(prev, np, &cur[i])) {
					L("%5ld + %s[%d]\n", el, cur[i].name, cur[i].pid);
					if (!strcmp(cur[i].name, "SpringBoard")) sb_n++, sb_pid = cur[i].pid, sb_t = el;
				}
			for (i = 0; i < np; i++)
				if (!has_pid(cur, nc, prev[i].pid)) L("%5ld - %s[%d]\n", el, prev[i].name, prev[i].pid);
			memcpy(prev, cur, (size_t)nc * sizeof *cur);
			np = nc;
			if (sb_pid && has_pid(cur, nc, sb_pid) && el - sb_t >= 60) sb_ok = 1; /* up for a minute: let it run */
			cpu_meter(el, cur, nc); /* (0.1.84) */
			/* (0.1.81) the graphics chip test: once, when the home screen has been up 40 s (or at 150 s anyway) */
			if (os1 && ((!w1 && el >= 25) || (w1 == 1 && el >= 60) || (w1 == 2 && el >= 100) || (w1 == 3 && el >= 160))) { /* (0.1.141) who waits, and where */
				static const char *const who[] = {"SpringBoard", "launchctl", "launchd", NULL};
				int k, j, got = 0;
				w1++;
				for (k = 0; who[k] && !got; k++) /* (0.1.145: launchd only when no SpringBoard is there) */
					for (j = 0; j < nc; j++)
						if (cur[j].pid > 1 && !strcmp(cur[j].name, who[k])) {
							xc_waits(who[k], cur[j].pid, 0), got = 1;
							break;
						}
			}
			if (os1 && stk < 4 && sb_pid && has_pid(cur, nc, sb_pid)) { /* (0.1.153) it stands still: where */
				char q[1100];
				if (!in3(q, sizeof q, SB1_STUCK) && !unlink(q)) stk++, L("%5ld SpringBoard stands still: where, in the report\n", el), xc_waits("SpringBoard", sb_pid, 1);
			}
			if (!os1 && !gt && ((sb_pid && has_pid(cur, nc, sb_pid) && el - sb_t >= 40) || el >= 150))
				gt = 1, gpu_test(el, sb_pid && has_pid(cur, nc, sb_pid) ? el - sb_t : -1);
		}
		/* (0.1.147: iOS 1 no longer ends after 3 minutes) */
		/* a SpringBoard that keeps crashing won't get better, and about 5.5 minutes without one the
		 * watchdog restarts the phone (0.1.11), which leaves #5 not closed properly: stop first, cleanly */
		if (!sb_ok && (sb_n >= 8 || el >= 240)) {
			L("%5ld end: %s\n", el,
			  sb_n >= 8 ? "SpringBoard keeps crashing (started 8 times)" : "no SpringBoard for a minute in 4 minutes");
			break;
		}
		if (el - klast >= 30) { /* kept current: if the phone restarts by itself, they show why */
			if (os2) /* (0.1.103) */
				L("%5ld translator: programs taken %lu, not %lu%s%s; answered %lu, passed on %lu, unknown %lu; real task ports given %lu\n", el, vmx_adopted,
				  vmx_nadopt, vmx_lastfail[0] ? ", last: " : "", vmx_lastfail, vmx_done[0], vmx_done[1], vmx_done[2], vmx_selfs);
			zone_watch(el);
			save_kmsg();
			klast = el;
		}
		if (logfd >= 0) fsync(logfd);
		nap(el);
	}
	save_kmsg();
	restart();
}

static void swap_rec(void); /* (0.1.33, with gpuprobe's part below) */

/* iOS 3's programs' output, from this start on (the helper appends it) */
static void out_start(const char *when) {
	char p[1100], line[200];
	int fd, n;
	if (in3(p, sizeof p, OUT3) || (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) {
		L("iOS 3 output file: can't make it (%s)\n", strerror(errno));
		return;
	}
	(void)fchmod(fd, 0666); /* the programs that run as mobile write to it too */
	if (os1) { /* (0.1.146) the drawing helper's notes and picture: this start's */
		static const char *const f1[] = {SB1_NOTES, SB1_PIC, SB1_STUCK};
		char q[1100];
		int i;
		for (i = 0; i < 3; i++)
			if (!in3(q, sizeof q, f1[i])) (void)unlink(q);
		if (!in3(q, sizeof q, SB1_TOUCH)) { /* (0.1.147) */
			(void)unlink(q);
			if (mkfifo(q, 0666)) L("iOS 1's touch: can't make its pipe (%s)\n", strerror(errno));
		}
		(void)unlink(showlog);
	}
	n = snprintf(line, sizeof line, "ios3_boot %s go, started %s\n", VERSION, when);
	(void)write_all(fd, line, (size_t)n);
	close(fd);
	if (!in3(p, sizeof p, LOOP3)) (void)unlink(p); /* (0.1.85: iOS 3's launchd's loop, this start's) */
	/* 0.1.32: the helper's screen mark ("drawing": SpringBoard stopped while it drew, so it doesn't draw again in that
	 * start): empty, so this start tries again; made here, as anyone may write it (SpringBoard runs as mobile, and
	 * can't make a file in /private/var/log itself) */
	if (in3(p, sizeof p, SCR_MARK) || (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) {
		L("the screen mark: can't make it (%s)\n", strerror(errno));
		sb_pace = 0;
		return;
	}
	(void)fchmod(fd, 0666);
	(void)unlink(pacelog);
	if (sb_pace && write_all(fd, "noswap\n", 7)) sb_pace = 0; /* (0.1.164) the helper only draws */
	close(fd);
	{ /* (0.1.62) who's in front: SpringBoard's file and the app's file, made here for the same reason (0.1.61's
	   * couldn't be made by them, so apps never drew) */
		static const char *const fr[] = {SCR_FRONT, SCR_APP};
		int i;
		for (i = 0; i < 2; i++) {
			if (in3(p, sizeof p, fr[i]) || (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) {
				L("who's in front, file %d: can't make it (%s)\n", i + 1, strerror(errno));
				continue;
			}
			(void)fchmod(fd, 0666);
			close(fd);
		}
	}
}

static const char *gpuprobe_bin;
/* (0.1.146) iOS 1's picture on the real screen: "gpuprobe show", an iOS 4 program outside iOS 1's folder, till the end */
static void show_start(void) {
	char pic[1100], tou[1100];
	if (in3(pic, sizeof pic, SB1_PIC) || in3(tou, sizeof tou, SB1_TOUCH)) return;
	if (access(gpuprobe_bin, X_OK)) {
		L("iOS 1's screen: gpuprobe isn't there\n");
		return;
	}
#ifndef TEST
	if ((show_pid = fork()) < 0) L("iOS 1's screen: fork: %s\n", strerror(errno));
	if (show_pid) return;
	{
		const char *a[] = {gpuprobe_bin, "show", pic, "0", tou, calm_get() ? "calm" : NULL, NULL};
		int fd = open(showlog, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd >= 0) dup2(fd, 1), dup2(fd, 2);
		if (fd > 2) close(fd);
		execv(a[0], (char *const *)a);
		_exit(127);
	}
#else
	L("(test: gpuprobe show %s)\n", strstr(pic, "/private"));
#endif
}
/* (0.1.164) iOS 3's redraws, and who else redraws (0.1.166): "gpuprobe pace", outside iOS 3's folder, till the end. If it can't
 * start, the helper redraws itself, as always (its mark is read when it draws its first picture) */
static void pace_start(void) {
	char mark[1100];
	int fd;
	(void)fd;
	if (!sb_pace) return;
	if (in3(mark, sizeof mark, SCR_MARK)) return;
#ifndef TEST
	if ((pace_pid = fork()) < 0) {
		L("the redraws: fork: %s: the helper does them\n", strerror(errno));
		if ((fd = open(mark, O_WRONLY | O_TRUNC)) >= 0) close(fd);
		return;
	}
	if (!pace_pid) {
		const char *a[] = {gpuprobe_bin, "pace", mark, NULL};
		fd = open(pacelog, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd >= 0) dup2(fd, 1), dup2(fd, 2);
		if (fd > 2) close(fd);
		execv(a[0], (char *const *)a);
		_exit(127);
	}
#else
	{
		char b[16];
		L("(test: gpuprobe pace, the mark: %.6s)\n", read_file(mark, b, sizeof b) > 0 ? b : "none");
	}
#endif
	L("the redraws: gpuprobe pace (pid %d) (0.1.164)\n", (int)pace_pid);
}
static void ios1_step(const char *what, int start);
static int ver_isfirst(void);
static int ios1_shim(void);
static int ios1_stuck(const char *what);
static int ios1_disks(char *err, size_t esz);
static int ios1_fix(char *err, size_t esz);
static int ios1_ready(int helper);
static void ios1_dirs(void);
static int ios2_chip(int first); /* (0.1.155) */
static int chip_no(const char *out);
static char chip2[240];
/* (0.1.155) a start that stopped before it began, for the report (which was only about the last one that began) */
static const char *nostart = "/private/var/root/thr0wback-notstarted.txt";
static int probed2; /* iOS 2's tests ran in this one */
static void nostart_note(const char *err) {
	static char f[26000], t[24001];
	char when[40];
	int fd, n;
	stamp(when, sizeof when, time(NULL));
	if (!probed2 || read_file(ios2test, t, sizeof t) < 0) t[0] = 0;
	n = snprintf(f, sizeof f, "%s, ios3_boot %s, %s: %s\n%s%s%s", os_full, VERSION, when, err, chip2, chip2[0] ? "\n" : "", t);
	if (n < 0) return;
	if (n >= (int)sizeof f) n = sizeof f - 1;
	if ((fd = open(nostart, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, f, (size_t)n), fsync(fd), close(fd);
}
static void shared_go(void);
static void shared_sync(void);
static char sh_note[160];
static int go(void) {
	static proc_t_ base[1024];
	char err[1200] = "", when[32], names[600] = "";
	int n, nb, i;
	size_t l = 0;
	pid_t l3;
	int prep_now = 0; /* (0.1.93) iOS 2: its prep is part of its first go */
	int ld[2], nld = 0; /* (0.1.100) iOS 2: the newer loaders that could be put in its folder */
	printf("ios3_boot %s go%s\n", VERSION, os_cmd);
	if (!(s2_ok = os_ok())) {
		if (os2) printf("NOT STARTED: %s isn't installed.\nFirst: Extras, New operating system.\n", os_name);
		else printf("NOT STARTED: %s.\nFirst: ios3_disk install\n", s2_why);
		return 1;
	}
	if (mount5(1, err, sizeof err)) goto not_started;
	prep_status();
	if (pr.missing[0]) {
		snprintf(err, sizeof err, "%s file missing: %s", os_name, pr.missing);
		goto not_started;
	}
	if (!pr.record || pr.risky_left || !pr.helper) {
		if (!os2) {
			snprintf(err, sizeof err, "first: ios3_boot prep");
			goto not_started;
		}
		prep_now = 1;
	}
	if ((n = get_jobs()) <= 0) {
		snprintf(err, sizeof err, "can't list iOS 4's programs (launchd)");
		goto not_started;
	}
	printf("This starts %s now:\n"
	       " - iOS 4's %d programs stop, the\n   screen goes black for a while\n"
	       " - then %s starts, in about a minute\n"
	       " - nothing on iOS 4 is changed\n"
	       " - if %s's home screen keeps\n   crashing, it goes back to iOS 4\n   by itself (or the phone restarts\n   by itself: that's OK too)\n"
	       "Back to iOS 4: hold Power + Home\nfor 10 s. Then Send report (in\nThr0wback: Extras, Tools).\n"
	       "In %s: don't use Erase or Reset,\nand don't connect it to iTunes.\n",
	       os_name, n, os_name, os_name, os_name);
	if (os1) printf("iOS 1: first three dots, then its lock\nscreen, after about a minute.\n");
	if (!ask_yes()) {
		dev_down();
		unmount5();
		printf("Nothing done.\n");
		return 1;
	}
	if (prep_now) { /* (0.1.93) iOS 2's prep, in its folder: the phone and erase programs off first */
		printf("Getting %s ready (first time)...\n", os_name);
		if (os1) ios1_dirs();
		if (turn_off(err, sizeof err) < 0) goto not_started;
		prep_status();
		if (pr.risky_left) {
			snprintf(err, sizeof err, "%d phone/erase programs still on", pr.risky_left);
			goto not_started;
		}
		printf("   off: phone program %s, erase program %s\n", pr.off_cc ? "yes" : "(none found)", pr.off_ob ? "yes" : "(none found)");
		if (model_file(err, sizeof err) < 0 || syslog_on(err, sizeof err)) goto not_started;
	}
	if (os1) ios1_step(NULL, 1), ios1_step("its disk programs put aside", 1);
	if (os1 && ios1_disks(err, sizeof err)) goto not_started; /* (0.1.141) never iOS 4's disks */
	if (helper_put(err, sizeof err) || dev_up(err, sizeof err)) goto not_started; /* the helper: this package's */
	if (os1) ios1_step("its loader, chip and signatures", 1);
	if (os1 && ios1_fix(err, sizeof err)) goto not_started;
	if (os2 && !os1) (void)ios2_chip(0); /* (0.1.155) */
	if (os2) sb_hide(1); /* (0.1.96) the SpringBoard helper is checked on its own, after */
	if (os2) { /* (0.1.101) iOS 2's own loader again (0.1.99's newer ones don't keep r9), its memory requests translated */
		char k[1100];
		struct stat st;
		if (os1) {
			if (dyld_put(0)) {
				snprintf(err, sizeof err, "can't put iOS 1's loader");
				goto not_started;
			}
			vmx_clron = 1;
		} else if (!in3(k, sizeof k, DYLD2_KEEP) && !stat(k, &st) && dyld_put(0)) printf("Can't put iOS 2's loader back\n");
		vmx_ok = !vmx_start();
		printf("Memory translator: %s\n", vmx_ok ? "on" : "can't start");
		ld[0] = 0, nld = 1;
	}
	if (os1 && ios1_stuck("the helper's own test")) n = 0, snprintf(shim_out, sizeof shim_out, "not done: the phone restarted in it last time");
	else {
		if (os1) ios1_step("the helper's own test", 1);
		n = os1 ? ios1_shim() : shim_test();
		if (os1) ios1_step("the helper's own test", 0);
		if (!n && os2 && !os1 && !chip2[0] && chip_no(shim_out) && ios2_chip(1)) n = shim_test(); /* (0.1.155) */
	}
	if (os2) printf("Translator: %s\n", vmx_note()); /* (0.1.102) */
	if (os2) sb_hide(0);
	if (os1) { /* (0.1.141) iOS 1: what counts is whether its own launchd runs with the helper in it */
		if (!ios1_ready(n)) {
			snprintf(err, sizeof err, "iOS 1's check failed. Send the report");
			goto not_started;
		}
		n = 1;
	}
	if (!n) {
		snprintf(err, sizeof err, "helper test: %s", shim_out);
		if (os2) ios2_probe(ld, nld), probed2 = 1; /* (0.1.94) why (0.1.100: with the newer loaders, then iOS 2's back) */
		goto not_started;
	}
	if (os2) {
		sb2_check();
	}
	if (prep_now && write_record()) {
		snprintf(err, sizeof err, "can't write %s: %s", PREP_FILE, strerror(errno));
		goto not_started;
	}
	if (!os2) shared_go(); /* (0.1.160) */
	sb_keep();
	(void)unlink(nostart);
	{ /* (0.1.93) which iOS this start is: the report reads its logs */
		int fd = open(last_os, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd >= 0) (void)write_all(fd, os1 ? "1\n" : os2 ? "2\n" : "3\n", 2), fsync(fd), close(fd);
	}
	(void)unlink(gpulog); /* (0.1.81: this start's, if it gets that far) */
	(void)rename(bootlog, bootlog_old);
	if ((logfd = open(bootlog, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644)) < 0) {
		snprintf(err, sizeof err, "can't write %s: %s", bootlog, strerror(errno));
		goto not_started;
	}
	t0 = time(NULL);
	stamp(when, sizeof when, t0);
	L("started %s (%s): %s%s\n", when, VERSION, os_full, os2 || os3f ? ", in its folder" : "");
	L("on: %s, iOS 4 %s (0.1.159)\n", dev_name(), dev_build());
	L("SpringBoard helper: %s\n", sb_res);
	if (!os2) L("shared folder: %s (0.1.160)\n", sh_note[0] ? sh_note : "not there");
	if (!os2) net_ready();
	if (os2) L("iOS 2: loader: %s, memory translator: %s (0.1.101)\n", dyld_now, vmx_ok ? "on" : "off");
	{
		unsigned long long fr, all;
		if (space5(&fr, &all) == 0) L("%s: %llu MB free of %llu MB\n", os2 || os3f ? "iOS 4's storage (its folder)" : "#5", mb(fr), mb(all));
	}
	{ /* (0.1.31) */
		char sp[1100];
		struct stat sst;
		int moved = crash_room();
		if (moved > 0) L("old crash logs: %d put in %s\n", moved, OLD_CRASH);
		else if (moved < 0) L("old crash logs: can't move them: %s\n", strerror(errno));
		if (!in3(sp, sizeof sp, "/private/var/log/syslog") && !stat(sp, &sst)) L("syslog at: %lld\n", (long long)sst.st_size);
	}
	if (out_warn[0]) L("output test: %s (iOS 3's programs' output may not be saved)\n", out_warn);
	out_start(when);
	swap_rec(); /* (0.1.33: while iOS 4 runs) */
	if (out_warn[0]) printf("Helper test: ok, but iOS 3's\nprograms' output may not be saved:\n%s\n", out_warn);
	else printf("Helper test: ok.\n");
	i = delay_get(); /* (0.1.150) */
	if (i) printf("Starting in %d s. See you in %s!\n", i, os_name);
	else printf("Starting now. See you in %s!\n", os_name);
	fflush(stdout);
#ifndef TEST
	if (i) sleep((unsigned)i);
	else usleep(300000); /* (the app shows the line) */
	{
		pid_t c = fork(), s;
		int nul;
		if (c < 0) {
			snprintf(err, sizeof err, "fork: %s", strerror(errno));
			goto not_started;
		}
		if (c > 0) _exit(0); /* back to the shell; the rest runs on its own */
		s = setsid();
		(void)s;
		signal(SIGHUP, SIG_IGN), signal(SIGINT, SIG_IGN), signal(SIGQUIT, SIG_IGN), signal(SIGPIPE, SIG_IGN);
		signal(SIGTSTP, SIG_IGN), signal(SIGTTIN, SIG_IGN), signal(SIGTTOU, SIG_IGN), signal(SIGCHLD, SIG_DFL);
		if ((nul = open("/dev/null", O_RDWR)) >= 0) dup2(nul, 0), dup2(nul, 1), dup2(nul, 2);
		if (nul > 2) close(nul);
		(void)chdir("/");
		xc_port = MACH_PORT_NULL, xcn = 0, xcd[0] = 0; /* (0.1.144) the tests' port stayed in the process before the fork: 0.1.143 saw no crash */
	}
#else
	tprocs = getenv("TEST_PROCS") ? fopen(getenv("TEST_PROCS"), "r") : NULL;
#endif
	if (os1) ios1_step("iOS 4's programs stop", 1);
	if (os2 && !os1) { /* (0.1.157) */
		char b[120], w[40];
		int fd = open(ios2go, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		stamp(w, sizeof w, time(NULL));
		snprintf(b, sizeof b, "%s's start, %s, %s\n", os_full, VERSION, w);
		if (fd >= 0) (void)write_all(fd, b, strlen(b)), fsync(fd), close(fd);
		catch2 = !ver_isfirst();
	}
	if ((i = stop_ios4()) == -1) { /* iOS 4 is still all there: just leave */
		L("not started\n");
		dev_down();
		unmount5();
#ifdef TEST
		printf("NOT STARTED (log)\n");
		return 1;
#else
		_exit(1);
#endif
	}
	if (i < 0) restart(); /* half stopped: back to a whole iOS 4 */
	remount_ro();
	p1_step("iOS 4's / made read-only"); /* (0.1.88) */
	if (!p1_busy) L("launchd[1]: not busy after any step (0.1.88)\n");
	nb = snap(base, 1024);
	for (i = 0; i < nb && l + 20 < sizeof names; i++)
		l += (size_t)snprintf(names + l, sizeof names - l, "%s%s", i ? "," : "", base[i].name);
	L("base: %s\n", nb >= 0 ? names : "?");
	if (os2) wd_start(); /* (0.1.107) */
	if (os2) { /* (0.1.101) again in this process (the one that stays): threads and ports don't go across fork */
		vmx_ok = !vmx_start();
		L("iOS 2: memory translator %s\n", vmx_ok ? "on" : "CAN'T START");
	}
	if (os1) ios1_step("iOS 1's launchd started for real", 1);
	pace_start(); /* (0.1.164) */
	if ((l3 = start_ios3()) < 0) {
		L("iOS 3 launchd: can't start: %s\n", strerror(errno));
		restart();
	}
	L("iOS 3 launchd: pid %d\n", (int)l3);
	wd_launchd(l3);
	if (os2) L("iOS 2 launchd translator: %s\n", vmx_note()); /* (0.1.102) */
	if (os1) ios1_step("iOS 1 runs (its boot log says the rest)", 1);
	if (os1) show_start(), L("iOS 1's screen: started (pid %d)\n", (int)show_pid);
	watch(l3, base, nb < 0 ? 0 : nb);
	return 0;
not_started:
	if (os1) ios1_step("not started (it says why above)", 0);
	dev_down();
	unmount5();
	nostart_note(err);
	printf("NOT STARTED: %s\nNothing was changed.\n", err);
	return 1;
}

/* ---------- the report ---------- */

typedef struct {
	char path[1400], name[256];
	time_t t;
	dev_t dev;
	ino_t ino;
} wfile_t;

/* the newest files in dirs (inside #5 if ios3) with want in their name (any if NULL), newest first */
static int newest_files(const char *const *dirs, int ios3, const char *want, wfile_t *out, int max) {
	int n = 0, d, i, j;
	char dir[1100];
	for (d = 0; dirs[d]; d++) {
		DIR *dh;
		struct dirent *e;
		if (ios3 ? in3(dir, sizeof dir, dirs[d]) : snprintf(dir, sizeof dir, "%s", dirs[d]) >= (int)sizeof dir) continue;
		if (!(dh = opendir(dir))) continue;
		while ((e = readdir(dh))) {
			wfile_t x;
			struct stat st;
			if (e->d_name[0] == '.' || (want && !strcasestr(e->d_name, want))) continue;
			snprintf(x.path, sizeof x.path, "%s/%s", dir, e->d_name);
			if (lstat(x.path, &st) || !S_ISREG(st.st_mode)) continue;
			for (i = 0; i < n && (out[i].dev != st.st_dev || out[i].ino != st.st_ino); i++)
				;
			if (i < n) continue; /* the same file again (/Library/Logs is /private/var/logs) */
			snprintf(x.name, sizeof x.name, "%s", e->d_name);
			x.name[strcspn(x.name, "_.")] = 0; /* the rest can name the phone */
			x.t = st.st_mtime, x.dev = st.st_dev, x.ino = st.st_ino;
			for (i = 0; i < n && out[i].t >= x.t; i++)
				;
			if (i < max) {
				for (j = n < max ? n : max - 1; j > i; j--) out[j] = out[j - 1];
				out[i] = x;
				if (n < max) n++;
			}
		}
		closedir(dh);
	}
	return n;
}

static const char *panic_dirs[] = {"/private/var/logs/CrashReporter/Panics", "/private/var/logs/CrashReporter",
                                   "/Library/Logs/CrashReporter/Panics", "/Library/Logs/CrashReporter",
                                   "/private/var/mobile/Library/Logs/CrashReporter/Panics",
                                   "/private/var/mobile/Library/Logs/CrashReporter", NULL};

static time_t start_t;      /* when the last start began (the boot log's first line), 0 if none */
static int sb_starts;       /* how many times iOS 3's SpringBoard started then */
static char panic_why[120]; /* the kernel panic after it, if there was one */

/* the newest kernel panic log, if it was written after start (within a day): its reason in why */
static int panic_after(time_t start, char *why, size_t sz) {
	static wfile_t f;
	static char buf[65536];
	char *x, t[200];
	why[0] = 0;
	if (newest_files(panic_dirs, 0, "panic", &f, 1) != 1 || f.t < start || f.t > start + 86400) return 0;
	snprintf(why, sz, "kernel panic");
	if (read_file(f.path, buf, sizeof buf) < 0) return 1;
	if ((x = strstr(buf, "panic(")) && (x = strstr(x, "): "))) x += 3;
	else if ((x = strstr(buf, "Debugger message: "))) x += 18;
	else return 1;
	snprintf(t, sizeof t, "%.*s", (int)strcspn(x, "\r\n"), x);
	scrub(t, strlen(t), why, sz);
	return 1;
}


static const char *const alarm_words[] = {"error", "fail", "denied", "deny", "panic", "abort", "crash", "exception", "killed",
                                          "jetsam", "not found", "unsupported", "mismatch", "invalid", "can't", "cannot",
                                          "unable", "timed out", "timeout", "not loaded", "assert", "terminat",
                                          "unknown", "missing", "no such", NULL};

static int alarming(const char *s) {
	int i;
	for (i = 0; alarm_words[i]; i++)
		if (strcasestr(s, alarm_words[i])) return 1;
	return 0;
}

/* a and b are the same but for their digits (times, process numbers, addresses) */
static int same_but_digits(const char *a, const char *b) {
	for (;;) {
		while (*a >= '0' && *a <= '9') a++;
		while (*b >= '0' && *b <= '9') b++;
		if (*a != *b) return 0;
		if (!*a) return 1;
		a++, b++;
	}
}

/* NSLog's "2026-12-04 07:30:13.136 " at the start of a line: the rest */
static const char *no_stamp(const char *s) {
	int n = 0;
	if (sscanf(s, "%*4d-%*2d-%*2d %*2d:%*2d:%*2d.%*3d %n", &n) == 0 && n > 0) return s + n;
	return s;
}

/* lines, each once: lines that are the same but for their digits count as one, with how many */
typedef struct {
	char *s;
	unsigned n, h, next; /* how many, the hash, the next in its chain (+1) */
} uline_t;
typedef struct {
	uline_t *u;
	unsigned n, cap, chain[1024];
	int exact; /* 1: digits count too */
} uniq_t;

static void uniq_init(uniq_t *q, uline_t *u, unsigned cap) {
	memset(q, 0, sizeof *q);
	q->u = u, q->cap = cap;
}

/* s's place in q: added if new, counted if not; -1 if q is full */
static int uniq_add(uniq_t *q, char *s) {
	unsigned h = 2166136261u, i;
	const char *k;
	for (k = s; *k; k++)
		if (q->exact || *k < '0' || *k > '9') h = (h ^ (unsigned char)*k) * 16777619u;
	for (i = q->chain[h & 1023]; i; i = q->u[i - 1].next)
		if (q->u[i - 1].h == h && (q->exact ? !strcmp(q->u[i - 1].s, s) : same_but_digits(q->u[i - 1].s, s)))
			return q->u[i - 1].n++, (int)i - 1;
	if (q->n == q->cap) return -1;
	q->u[q->n].s = s, q->u[q->n].n = 1, q->u[q->n].h = h, q->u[q->n].next = q->chain[h & 1023];
	q->chain[h & 1023] = ++q->n;
	return (int)q->n - 1;
}

/* "(x3) text" if it came 3 times */
static void counted(char *out, size_t sz, unsigned n, const char *text) {
	if (n > 1) snprintf(out, sz, "(x%u) %s", n, text);
	else snprintf(out, sz, "%s", text);
}

/* the last max lines of text that have an alarm word, each once, each on at most two screen lines */
static void alarming_lines(char *text, int max, int strip_syslog) {
	static uline_t ul[4096];
	static uniq_t q;
	unsigned i;
	char *s = text;
	uniq_init(&q, ul, 4096);
	while (*s) {
		char *nl = strchr(s, '\n');
		if (nl) *nl = 0;
		if (alarming(s)) {
			char *t = s;
			int f;
			if (strip_syslog) /* "Dec  5 10:31:44 host prog[pid]: ..." -> "prog[pid]: ..." */
				for (f = 0; f < 4 && *t; f++) {
					while (*t == ' ') t++;
					while (*t && *t != ' ') t++;
				}
			while (*t == ' ') t++;
			(void)uniq_add(&q, t);
		}
		if (!nl) break;
		s = nl + 1;
	}
	if (!q.n) {
		P("(none)\n");
		return;
	}
	for (i = q.n > (unsigned)max ? q.n - (unsigned)max : 0; i < q.n; i++) {
		char clean[600], line[640];
		scrub(ul[i].s, strlen(ul[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, ul[i].n, clean);
		PW(line, 2);
	}
}

static void rep_prep(void) {
	char p[1100];
	P("-- 2. prep (ios3_boot prep) --\n");
	if (pr.missing[0]) P("!! iOS 3 file missing:\n %s\n", pr.missing);
	P("phone/erase programs on: %d\n", pr.risky_left);
	P("off: CommCenter %s, obliteration %s\n", pr.off_cc ? "yes" : "no", pr.off_ob ? "yes" : "no");
	P("model file: %s\n", pr.model ? "yes" : "no");
	P("syslog file: %s\n", pr.syslog ? "on" : "off");
	P("helper on #5: %s\n", pr.helper ? "yes" : "no");
	if (!in3(p, sizeof p, PREP_FILE)) {
		static char buf[256];
		if (read_file(p, buf, sizeof buf) > 0) P("record: %s", buf);
		else P("record: none\n");
	}
}

typedef struct {
	char name[17];
	int starts;
} name_t;

static void rep_last_start(void) {
	static char buf[LOG_MAX + 4096];
	static name_t names[300];
	static struct {
		int pid, idx;
	} run[1024];
	char line[2048], end[200] = "";
	int nn = 0, nr = 0, i, j, started = 0, running = 0, again = 0, l3 = 0, ours = 0;
	long last = 0;
	char *s, *nl;
	P("-- 3. last start of iOS 3 --\n");
	if (read_file(bootlog, buf, sizeof buf) < 0) {
		P("none yet\n");
		return;
	}
	for (s = buf; *s; s = nl + 1) {
		long t;
		char *br, *nm;
		size_t len;
		if (!(nl = strchr(s, '\n'))) nl = s + strlen(s);
		len = (size_t)(nl - s) < sizeof line - 1 ? (size_t)(nl - s) : sizeof line - 1;
		memcpy(line, s, len);
		line[len] = 0;
		t = strtol(line, &nm, 10);
		if (nm != line && (!strncmp(nm, " + ", 3) || !strncmp(nm, " - ", 3)) && (br = strrchr(nm, '['))) {
			int pid = atoi(br + 1), add = nm[1] == '+';
			*br = 0;
			nm += 3;
			last = t;
			for (i = 0; i < nr && run[i].pid != pid; i++)
				;
			if (add) {
				for (j = 0; j < nn && strcmp(names[j].name, nm); j++)
					;
				if (j == nn && nn < 300) snprintf(names[nn++].name, sizeof names[0].name, "%s", nm);
				if (j < nn) names[j].starts++;
				if (i == nr && nr < 1024) run[nr++].pid = pid;
				if (i < nr) run[i].idx = j < nn ? j : -1;
			} else if (i < nr)
				run[i] = run[--nr];
		} else if (nm != line && !strncmp(nm, " end: ", 6)) {
			last = t;
			snprintf(end, sizeof end, "%s", nm + 6);
		} else if (strncmp(line, "base:", 5) && strncmp(line, "syslog at: ", 11) && line[0]) {
			if (!strncmp(line, "iOS 3 launchd: pid", 18)) l3 = 1;
			if (!strncmp(line, "restart", 7)) ours = 1;
			PW(line, strstr(line, "launchd[1]") || strstr(line, " cpu, last") || strstr(line, " kernel memory") ? 5 : 2); /* (0.1.87: these were cut) */
		}
		if (!*nl) break;
	}
	if (!l3) {
		P("iOS 3 didn't start%s\n", ours ? ": ios3_boot\n restarted the phone, to be safe" : "");
		return;
	}
	{
		struct tm tm;
		memset(&tm, 0, sizeof tm);
		if (sscanf(buf, "started %d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min,
		           &tm.tm_sec) == 6) {
			tm.tm_year -= 1900, tm.tm_mon -= 1, tm.tm_isdst = -1;
			start_t = mktime(&tm);
		}
		if (start_t > 0) panic_after(start_t, panic_why, sizeof panic_why);
	}
	P("lasted: %ld s%s\n", last,
	  end[0] || ours ? "" : panic_why[0] ? " (then the phone crashed)" : " (then the log stops:\n restarted by hand?)");
	if (end[0]) P("end: %s\n", end);
	if (panic_why[0]) {
		P("phone crashed: %s\n", panic_why);
		if (strstr(panic_why, "WDT")) P(" (its watchdog restarted it)\n");
	}
	for (j = 0; j < nn; j++) {
		started += names[j].starts > 0, again += names[j].starts >= 3;
		if (!strcmp(names[j].name, "SpringBoard")) sb_starts = names[j].starts;
	}
	P("programs started: %d\n", started);
	{
		static char list[4096];
		size_t l = 0;
		list[0] = 0;
		for (i = 0; i < nr; i++)
			if (run[i].idx >= 0 && l + 20 < sizeof list) {
				l += (size_t)snprintf(list + l, sizeof list - l, "%s%s", l ? ", " : "", names[run[i].idx].name);
				running++;
			}
		P("running at the end: %d\n", running);
		if (l) PW(list, 12);
		l = 0;
		list[0] = 0;
		for (j = 0; j < nn; j++)
			if (names[j].starts >= 3 && l + 24 < sizeof list)
				l += (size_t)snprintf(list + l, sizeof list - l, "%s%s x%d", l ? "," : "", names[j].name, names[j].starts);
		if (again) {
			P("started 3+ times: %d\n", again);
			PW(list, 6);
		}
	}
	{ /* (0.1.85) what kept iOS 3's launchd busy: its own count, every 15 s (the shim) */
		static char lb[16384];
		char p[1100], *q, *e;
		int k = 0;
		if (!in3(p, sizeof p, LOOP3) && read_file(p, lb, sizeof lb) > 0) {
			P("iOS 3's launchd, its loop (0.1.85):\n");
			for (q = lb; *q && k < 8; k++) {
				int more;
				e = q + strcspn(q, "\n");
				more = *e != 0;
				*e = 0;
				PW(q, 6);
				if (!more) break;
				q = e + 1;
			}
		}
	}
}

static void crash_lines(const char *path) {
	static char buf[262144];
	static const char *const keys[] = {"Exception Type:", "Exception Codes:", "Crashed Thread:", "Dyld Error Message:", NULL};
	char *s, clean[600];
	int i, frames = 0, dyld = 0, thread = 0;
	if (read_file(path, buf, sizeof buf) < 0) return;
	for (s = buf; *s;) {
		char *nl = strchr(s, '\n'), *t = s;
		int show = 0;
		if (nl) *nl = 0;
		while (*t == ' ' || *t == '\t') t++;
		if (frames > 0) show = 1, frames--;
		else if (dyld > 0) show = 1, dyld--;
		else if (!thread && !strncmp(t, "Thread ", 7) && strstr(t, "Crashed")) show = thread = 1, frames = 4;
		else
			for (i = 0; keys[i] && !show; i++)
				if (!strncmp(t, keys[i], strlen(keys[i]))) show = 1, dyld = i == 3 ? 3 : 0;
		if (show) {
			scrub(t, strlen(t), clean, sizeof clean);
			squeeze(clean);
			PW(clean, 2);
		}
		if (!nl) break;
		s = nl + 1;
	}
}

typedef struct {
	char name[64], newest[1400], first[1400]; /* its newest crash log, and the first since the last start */
	int n, since;
	time_t tn, tf;
} prog_t;
static prog_t progs[24];
static int nprogs, ncrash, ncrash_since;

/* iOS 3's crash logs, per program, most first */
static void scan_crashes(time_t since) {
	int d, i, j;
	char dir[1100];
	nprogs = ncrash = ncrash_since = 0;
	for (d = 0; crash_dirs[d]; d++) {
		DIR *dh;
		struct dirent *e;
		if (in3(dir, sizeof dir, crash_dirs[d]) || !(dh = opendir(dir))) continue;
		while ((e = readdir(dh))) {
			char path[1400], name[64];
			struct stat st;
			prog_t *x;
			if (e->d_name[0] == '.') continue;
			snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
			if (lstat(path, &st) || !S_ISREG(st.st_mode)) continue;
			snprintf(name, sizeof name, "%.63s", e->d_name);
			name[strcspn(name, "_.")] = 0; /* the program; the rest names the phone */
			for (i = 0; i < nprogs && strcmp(progs[i].name, name); i++)
				;
			if (i == nprogs) {
				if (nprogs == 24) continue;
				memset(&progs[nprogs], 0, sizeof progs[0]);
				snprintf(progs[nprogs++].name, sizeof progs[0].name, "%.63s", name);
			}
			x = &progs[i];
			ncrash++, x->n++;
			if (!x->newest[0] || st.st_mtime >= x->tn) x->tn = st.st_mtime, snprintf(x->newest, sizeof x->newest, "%s", path);
			if (since && st.st_mtime >= since) {
				ncrash_since++, x->since++;
				if (!x->first[0] || st.st_mtime < x->tf) x->tf = st.st_mtime, snprintf(x->first, sizeof x->first, "%s", path);
			}
		}
		closedir(dh);
	}
	for (i = 1; i < nprogs; i++) /* most crash logs first */
		for (j = i; j > 0 && progs[j].n > progs[j - 1].n; j--) {
			prog_t t = progs[j];
			progs[j] = progs[j - 1], progs[j - 1] = t;
		}
}

/* ---------- SpringBoard's crashes in iOS 3's syslog (0.1.31) ---------- */

/* where iOS 3's syslog was when the last start began (go 0.1.31+ notes it in the boot log): what comes after is the
 * last start's. 0 if it isn't known */
static long long syslog_from(void) {
	static char buf[16384];
	char *k;
	if (read_file(bootlog, buf, sizeof buf) < 0 || !(k = strstr(buf, "\nsyslog at: "))) return 0;
	return atoll(k + 12);
}

/* with its crash log folder full, iOS 3's ReportCrash writes a crash only to the syslog, line by line
 * ("ReportCrash[476]: Exception Type: ..."). SpringBoard's since the last start: how many, and the newest one's
 * why and the thread that crashed (each frame: its library, then "+ offset" or a name) */
static struct {
	int n, nfr, scanned;
	char why[3][200];  /* Exception Type, Exception Codes, Application Specific Information's first line */
	char fr[12][170];  /* "IMGSGX535GLDriver + 5560" */
	char lib0[64];     /* the library it crashed in */
	uint32_t addr[12];
} sysc;

static void scan_sys_crash(void) {
	static char buf[1 << 20];
	char p[1100];
	int state = 0, sb = 0, app = 0, i;
	char *s;
	if (sysc.scanned) return;
	memset(&sysc, 0, sizeof sysc);
	sysc.scanned = 1;
	if (in3(p, sizeof p, "/private/var/log/syslog") || read_since(p, syslog_from(), buf, sizeof buf) < 0) return;
	for (s = buf;;) {
		char *nl = strchr(s, '\n'), *k = strstr(s, "ReportCrash["), *t;
		int end = !nl;
		if (nl) *nl = 0;
		if (k && (k = strstr(k, "]: "))) {
			t = k + 3;
			while (*t == ' ' || *t == '\t') t++;
			if (!strncmp(t, "Incident Identifier:", 20)) state = 1, sb = 0, app = 0;
			else if (state && !strncmp(t, "Process:", 8)) {
				sb = strstr(t, "SpringBoard") != NULL;
				if (sb) { /* one more: the newest so far */
					sysc.n++;
					sysc.nfr = 0, sysc.lib0[0] = 0;
					memset(sysc.why, 0, sizeof sysc.why);
				}
			} else if (state && sb) {
				if (app) {
					if (*t) snprintf(sysc.why[2], sizeof sysc.why[2], "%.199s", t);
					app = 0;
				} else if (!strncmp(t, "Exception Type:", 15)) snprintf(sysc.why[0], sizeof sysc.why[0], "%.199s", t);
				else if (!strncmp(t, "Exception Codes:", 16)) snprintf(sysc.why[1], sizeof sysc.why[1], "%.199s", t);
				else if (!strncmp(t, "Application Specific Information:", 33)) app = 1;
				else if (!strncmp(t, "Thread ", 7) && strstr(t, "Crashed")) state = 2;
				else if (state == 2) {
					int f, used = 0;
					unsigned a;
					char lib[64];
					if (sscanf(t, "%d %63s 0x%x%n", &f, lib, &a, &used) >= 3 && used > 0 && f == sysc.nfr && f < 12) {
						const char *r = t + used, *plus;
						while (*r == ' ' || *r == '\t') r++;
						if (!strncmp(r, "0x", 2) && (plus = strstr(r, " + "))) r = plus + 1; /* "0x273b000 + 5560": "+ 5560" */
						snprintf(sysc.fr[f], sizeof sysc.fr[f], "%s %.100s", lib, r);
						sysc.addr[f] = (uint32_t)a;
						if (!f) snprintf(sysc.lib0, sizeof sysc.lib0, "%s", lib);
						sysc.nfr++;
					} else
						state = 1; /* the thread's frames end */
				}
			}
		}
		if (end) break;
		s = nl + 1;
	}
	for (i = 0; i < 3; i++) squeeze(sysc.why[i]);
	for (i = 0; i < sysc.nfr; i++) squeeze(sysc.fr[i]);
}

static void rep_sys_crash(void) {
	char clean[600];
	int i;
	scan_sys_crash();
	if (!sysc.n) return;
	P("SpringBoard crashed %d time%s since\n the last start (iOS 3's syslog); the\n last time:\n", sysc.n, sysc.n == 1 ? "" : "s");
	for (i = 0; i < 3; i++)
		if (sysc.why[i][0]) {
			scrub(sysc.why[i], strlen(sysc.why[i]), clean, sizeof clean);
			PW(clean, 2);
		}
	if (sysc.nfr) P("the thread that crashed:\n");
	for (i = 0; i < sysc.nfr && i < 8; i++) {
		char line[160];
		snprintf(line, sizeof line, "%d %s", i, sysc.fr[i]);
		scrub(line, strlen(line), clean, sizeof clean);
		PW(clean, 2);
	}
}

static void rep_crashes(void) {
	int i;
	char when[32];
	P("-- 4. iOS 3 crash logs --\n");
	scan_crashes(start_t);
	if (!ncrash) {
		P("none\n");
		rep_sys_crash();
		return;
	}
	if (start_t) P("%d (%d since the last start):\n", ncrash, ncrash_since);
	else P("%d:\n", ncrash);
	for (i = 0; i < nprogs && i < 6; i++) {
		stamp(when, sizeof when, progs[i].tn);
		P(" %s x%d, newest %.11s\n", progs[i].name, progs[i].n, when + 5);
	}
	if (nprogs > 6) P(" and %d more programs\n", nprogs - 6);
	for (i = 0; i < nprogs && i < 2; i++) {
		P("%s, the newest:\n", progs[i].name);
		crash_lines(progs[i].newest);
	}
	rep_sys_crash();
}

static void rep_kmsg(void) {
	static char buf[70000];
	P("-- 5. kernel messages (last start) --\n");
	if (read_file(kmsglog, buf, sizeof buf) < 0) {
		P("none saved\n");
		return;
	}
	alarming_lines(buf, 10, 0);
}

static int net_said; /* (0.1.133) iOS 3 had a network at the last start: 1 without a DNS server, 2 with one */
static char out_prog[64]; /* a program that stopped on an uncaught exception (OUT3), for the summary */

/* the program a line came from: the last "Name[123" in s before end (NSLog's "SpringBoard[547:107]", syslog's
 * "SpringBoard[547]"); "" if there's none */
static void line_prog(const char *s, const char *end, char *out, size_t cap) {
	const char *p, *b, *best = NULL;
	size_t bl = 0;
	out[0] = 0;
	for (p = s; p < end && (p = memchr(p, '[', (size_t)(end - p))); p++) {
		if (p[1] < '0' || p[1] > '9') continue;
		for (b = p; b > s && ((b[-1] >= 'a' && b[-1] <= 'z') || (b[-1] >= 'A' && b[-1] <= 'Z') || (b[-1] >= '0' && b[-1] <= '9') ||
		                      b[-1] == '_' || b[-1] == '.' || b[-1] == '-');
		     b--)
			;
		if (b < p && (b == s || b[-1] == ' ')) best = b, bl = (size_t)(p - b);
	}
	if (best) snprintf(out, cap, "%.*s", (int)(bl < cap - 1 ? bl : cap - 1), best);
}

/* a helper's note line ("SB 12: ...", "MS 3: ...", "H? 40: ..."): 0 SpringBoard's, 1 mediaserverd's, 2 another's;
 * -1 if it isn't one */
static int note_kind(const char *s) {
	int k = !strncmp(s, "SB ", 3) ? 0 : !strncmp(s, "MS ", 3) ? 1 : !strncmp(s, "H? ", 3) ? 2 : !strncmp(s, "CD ", 3) ? 3 : -1; /* (0.1.131: configd) */
	return k >= 0 && s[3] >= '0' && s[3] <= '9' && strstr(s, ": ") ? k : -1;
}

/* what iOS 3's programs printed (OUT3, from 0.1.15): the uncaught exceptions (why SpringBoard stops?) and
 * the other problems, each kind once */
static void rep_out(void) {
	static char buf[262144], eprog[16][32];
	static uline_t ue[16], up[512], ud[24], um[8], ug[32], us[32], ub[8], uf[16];
	static uline_t uw[48], uh[24];
	static uniq_t qe, qp, qd, qm, qg, qs, qb, qf, qw, qh;
	static char mk[64];
	const char *lastpic = NULL;
	char p[1100], prog[64] = "", clean[1400], line[1440], lp[32];
	int lines = 0, starts = 0, e, notes[4] = {0, 0, 0, 0}, nk, k, bmore = 0;
	long zeros;
	unsigned i;
	char *s;
	out_prog[0] = 0;
	uniq_init(&qe, ue, 16), uniq_init(&qp, up, 512), uniq_init(&qd, ud, 24), uniq_init(&qm, um, 8), uniq_init(&qg, ug, 32);
	uniq_init(&qs, us, 32); /* (its numbers: not counted, so each start's same notes are one, with how many) */
	uniq_init(&qb, ub, 8); /* (0.1.34: the same way) */
	uniq_init(&qf, uf, 16); /* (0.1.79: how fast the helper draws: first, so the short report always has it) */
	uniq_init(&qw, uw, 48); /* (0.1.131) Wi-Fi: configd's notes, but the ones about files */
	uniq_init(&qh, uh, 24); /* (0.1.133) the apps' animations' clock, and their talk with Wi-Fi */
	qd.exact = qm.exact = qg.exact = qw.exact = qh.exact = 1;
	P("-- 6. what iOS 3's programs printed --\n");
	if (in3(p, sizeof p, OUT3) || read_tail(p, buf, sizeof buf) < 0) {
		P("nothing saved yet (go 0.1.15+ does)\n");
		return;
	}
	zeros = nul_bytes;
	for (s = buf; *s;) {
		char *nl = strchr(s, '\n');
		if (nl) *nl = 0;
		if (!strncmp(s, "== ", 3) && strstr(s, "] ==")) { /* the helper's "== 12 s: SpringBoard[547] ==" */
			const char *b = strstr(s, " s: ") ? strstr(s, " s: ") + 4 : s + 3;
			snprintf(prog, sizeof prog, "%.*s", (int)strcspn(b, "["), b);
			starts++;
		} else if ((nk = note_kind(s)) >= 0) { /* the helper's: ios3_boot web shows them all */
			char *t = strstr(s, ": ") + 2, *f;
			notes[nk]++;
			if (nk == 3) {
				if (!strncmp(t, "wifi: iOS 3 has a network, ", 27)) net_said = strstr(t, "but no DNS") ? (net_said > 1 ? 2 : 1) : 2; /* (0.1.133) */
				if ((f = strstr(t, " from 0x"))) *f = 0;
				/* (0.1.132) only what's about Wi-Fi: its other notes filled the 48 places first */
				if (!strncmp(t, "wifi: ", 6) || !strncmp(t, "the helper (", 12) || strcasestr(t, "80211") || strcasestr(t, "wlan") || strstr(t, "IONetwork"))
					(void)uniq_add(&qw, t);
			} else if (nk == 2 && (!strncmp(t, "heartbeat: ", 11) || !strncmp(t, "wifi: ", 6) || (strstr(t, "CLCD") && strncmp(t, "gpu ", 4)))) { /* (0.1.133) */
				if ((f = strstr(t, " from 0x"))) *f = 0;
				(void)uniq_add(&qh, t);
			} else if (strstr(t, "main thread")) { /* where SpringBoard's main thread was (0.1.27) */
				static const char wh[] = "where SpringBoard's main thread is, ";
				if ((f = strstr(t, " from 0x"))) *f = 0;
				(void)uniq_add(&qm, strncmp(t, wh, sizeof wh - 1) ? t : t + sizeof wh - 1);
			} else if (!strncmp(t, "screen: ", 8)) { /* the helper draws the screen with the main chip (0.1.32) */
				static const char *const fast[] = {"swaps so far:", "the swap thread on time:", "the main chip:", "what changed most:", "only what changed:", "how long a picture",
				                                   "making it big:", "a slow picture:", "an animation:", "an app opens:", "swipe:", "the camera app", NULL};
				int fk;
				for (fk = 0; fast[fk] && strncmp(t + 8, fast[fk], strlen(fast[fk])); fk++)
					;
				if (fast[fk] || (!strncmp(t + 8, "picture ", 8) && strstr(t, " drawn in "))) {
					if ((k = uniq_add(&qf, t + 8)) >= 0) uf[k].s = t + 8; /* (the newest of each kind) */
				} else if (!strncmp(t + 8, "picture ", 8)) lastpic = t + 8; /* (the last one only: how many, how fast) */
				else if ((k = uniq_add(&qs, t + 8)) >= 0) us[k].s = t + 8; /* (0.1.34: the newest of the same ones: the light now) */
			} else if (!strncmp(t, "set properties of ", 18)) { /* what iOS 3 set (0.1.34): the screen's light, ... */
				if ((f = strstr(t, " from 0x"))) *f = 0;
				if ((k = uniq_add(&qb, t + 18)) >= 0) ub[k].s = t + 18; /* (the newest of the same ones, with how many) */
				else bmore = 1;
			} else if (!strncmp(t, "gpu version: ", 13) || !strncmp(t, "gpu context: ", 13) || !strncmp(t, "gpu gl: ", 8) ||
			           ((!strncmp(t, "call ", 5) || !strncmp(t, "open ", 5)) && strstr(t, "SGX"))) {
				if ((f = strstr(t, " from 0x"))) *f = 0; /* the graphics chip (0.1.30): the version, its calls; the context (0.1.31) */
				(void)uniq_add(&qg, t);
			} else if ((strstr(t, "CLCD") || strstr(t, "IOMobileFramebuffer") || strstr(t, "window server") ||
			            strstr(t, "PurpleFBServer") || strstr(t, "3GS's model") || strstr(t, "IOSurface") || strstr(t, "SGX") ||
			            strstr(t, "pointers set by hand")) &&
			           !strstr(t, " methods (") && strncmp(t, "gpu ", 4)) { /* (a class's methods, the graphics chip's words: in the web report only) */
				if ((f = strstr(t, " from 0x"))) *f = 0; /* (named in the web report) */
				(void)uniq_add(&qd, t);
			}
		} else if (*s && strncmp(s, "ios3_boot ", 10)) {
			char *u = strcasestr(s, "uncaught exception");
			lines++;
			if (u) {
				line_prog(s, u, lp, sizeof lp); /* the program in the line; else the last one started */
				if ((e = uniq_add(&qe, u)) >= 0 && ue[e].n == 1) snprintf(eprog[e], sizeof eprog[e], "%.31s", lp[0] ? lp : prog[0] ? prog : "?");
			} else if (alarming(s))
				(void)uniq_add(&qp, (char *)no_stamp(s));
		}
		if (!nl) break;
		s = nl + 1;
	}
	P("%d lines, %d programs started\n", lines, starts);
	if (zeros) P("(%ld zero bytes skipped: lines the\n restart didn't save)\n", zeros);
	for (i = 0; i < qe.n && i < 3; i++) {
		if (!i) snprintf(out_prog, sizeof out_prog, "%s", eprog[0]);
		P("%s stopped, %u time%s:\n", eprog[i], ue[i].n, ue[i].n == 1 ? "" : "s");
		scrub(ue[i].s, strlen(ue[i].s), clean, sizeof clean);
		squeeze(clean);
		PW(clean, 6);
	}
	if (qe.n > 3) P("and %u more kinds of exceptions\n", qe.n - 3);
	if (notes[0] + notes[1] + notes[2]) P("the helper's notes: SpringBoard %d, mediaserverd %d, others %d\n", notes[0], notes[1], notes[2]);
	if (qg.n) P("the graphics chip:\n");
	for (i = 0; i < qg.n && i < 24; i++) {
		scrub(ug[i].s, strlen(ug[i].s), clean, sizeof clean);
		squeeze(clean);
		PW(clean, 3);
	}
	if (qg.n > 24) P("   and more (ios3_boot web)\n");
	{ /* (0.1.81) the graphics chip test from iOS 4, while iOS 3 ran: first, so the short report has it */
		static char gtb[16384];
		char *a, *b;
		int gn = 0;
		if (read_file(gpulog, gtb, sizeof gtb) >= 0) {
			P("the graphics chip from iOS 4, while iOS 3 ran (0.1.81):\n");
			for (a = gtb; *a && gn < 80; a = b ? b + 1 : a + strlen(a), gn++) {
				size_t n;
				b = strchr(a, '\n');
				n = b ? (size_t)(b - a) : strlen(a);
				if (n >= 3 && !strncmp(a, "gt ", 3)) a += 3, n -= 3;
				if (n > sizeof line - 1) n = sizeof line - 1;
				memcpy(line, a, n), line[n] = 0;
				scrub(line, n, clean, sizeof clean);
				squeeze(clean);
				PW(clean, 3);
				if (!b) break;
			}
		}
	}
	if (qf.n) P("how fast the helper draws (the newest of each):\n");
	for (i = 0; i < qf.n; i++) {
		scrub(uf[i].s, strlen(uf[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, uf[i].n, clean);
		PW(line, 4);
	}
	if (qh.n) P("the apps' animations and Wi-Fi (the helper in them):\n"); /* (0.1.133) */
	for (i = 0; i < qh.n; i++) {
		scrub(uh[i].s, strlen(uh[i].s), clean, sizeof clean);
		counted(line, sizeof line, uh[i].n, clean);
		PW(line, 2);
	}
	if (qw.n) P("Wi-Fi (the helper in configd):\n"); /* (0.1.131) */
	for (i = 0; i < qw.n; i++) {
		scrub(uw[i].s, strlen(uw[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, uw[i].n, clean);
		PW(line, 3);
	}
	if (qs.n || lastpic) P("the screen, drawn by the helper with the main chip:\n");
	for (i = 0; i < qs.n && i < 28; i++) { /* (0.1.33: 20, the swap's calls; 0.1.34: 28, the light) */
		scrub(us[i].s, strlen(us[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, us[i].n, clean);
		PW(line, 3);
	}
	if (qs.n > 28) P("   and more (ios3_boot web)\n");
	if (lastpic) {
		snprintf(line, sizeof line, "the last noted: %s", lastpic);
		PW(line, 3);
	}
	if (!in3(p, sizeof p, SCR_MARK) && read_file(p, mk, sizeof mk) > 0) {
		mk[strcspn(mk, "\n")] = 0;
		P("   its mark: %s\n", mk);
	}
	if (qb.n) P("what iOS 3 set in the kernel's parts\n (the first 40 sets of each start):\n"); /* (0.1.34) */
	for (i = 0; i < qb.n; i++) {
		scrub(ub[i].s, strlen(ub[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, ub[i].n, clean);
		PW(line, 2);
	}
	if (bmore) P("   and more (ios3_boot web)\n");
	if (qd.n) P("the screen:\n");
	for (i = 0; i < qd.n && i < 18; i++) {
		scrub(ud[i].s, strlen(ud[i].s), clean, sizeof clean);
		squeeze(clean);
		PW(clean, 3);
	}
	if (qd.n > 18) P("   and more (ios3_boot web)\n");
	if (qm.n) P("where SpringBoard's main thread was:\n");
	for (i = 0; i < qm.n; i++) {
		scrub(um[i].s, strlen(um[i].s), clean, sizeof clean);
		squeeze(clean);
		PW(clean, 3);
	}
	if (qp.n) P("other problems (%u kinds):\n", qp.n);
	for (i = qp.n > 8 ? qp.n - 8 : 0; i < qp.n; i++) {
		scrub(up[i].s, strlen(up[i].s), clean, sizeof clean);
		squeeze(clean);
		counted(line, sizeof line, up[i].n, clean);
		PW(line, 2);
	}
}

static void rep_syslog(void) {
	static char buf[65536];
	char p[1100];
	char *s, *o;
	P("-- 7. iOS 3 syslog (problems) --\n");
	if (in3(p, sizeof p, "/private/var/log/syslog") || read_since(p, syslog_from(), buf, sizeof buf) < 0) {
		P("no syslog file\n");
		return;
	}
	for (s = o = buf; *s;) { /* (0.1.31: ReportCrash's lines out: the crash is in 4.) */
		char *nl = strchr(s, '\n');
		size_t l = nl ? (size_t)(nl - s) + 1 : strlen(s);
		int rc;
		if (nl) *nl = 0;
		rc = strstr(s, "ReportCrash[") != NULL;
		if (nl) *nl = '\n';
		if (!rc) {
			memmove(o, s, l);
			o += l;
		}
		s += l;
	}
	*o = 0;
	alarming_lines(buf, 10, 1);
}

static void rep_daemons(void) {
	static char list[8192];
	char p[1100];
	size_t l = 0;
	int i, n = 0;
	P("-- 8. iOS 3 programs launchd starts --\n");
	list[0] = 0;
	for (i = 0; ld_dirs[i]; i++) {
		DIR *d;
		struct dirent *e;
		if (in3(p, sizeof p, ld_dirs[i]) || !(d = opendir(p))) continue;
		while ((e = readdir(d))) {
			char nm[256];
			const char *x = e->d_name;
			size_t k;
			if (x[0] == '.' || !strstr(x, ".plist")) continue;
			if (!strncmp(x, "com.apple.", 10)) x += 10;
			snprintf(nm, sizeof nm, "%s", x);
			if ((k = strlen(nm)) > 6 && !strcmp(nm + k - 6, ".plist")) nm[k - 6] = 0;
			if (l + strlen(nm) + 3 < sizeof list) l += (size_t)snprintf(list + l, sizeof list - l, "%s%s", l ? ", " : "", nm);
			n++;
		}
		closedir(d);
	}
	P("%d (without com.apple.):\n", n);
	PW(list, 30);
}

static const char *result(int inside) {
	if (!s2_ok) return "NOT READY: first ios3_disk install";
	if (!inside) return os3f ? "can't look inside iOS 3's folder" : "can't look inside #5 (see 1.)";
	if (pr.missing[0]) return "NOT READY: iOS 3 file missing";
	if (!pr.record || pr.risky_left || !pr.helper) return "READY for: ios3_boot prep";
	if (os1) return "READY: ios3_boot go1 (iOS 1)";
	return os2 ? "READY: ios3_boot go2 (iOS 2)" : "READY: ios3_boot go";
}

static int show_page(int page) {
	static char buf[40000];
	int line = 0, first = (page - 1) * PAGE;
	const char *s;
	if (read_file(report, buf, sizeof buf) < 0) {
		printf("No report yet: run ios3_boot first\n");
		return 1;
	}
	for (s = buf; *s;) {
		const char *nl = strchr(s, '\n');
		size_t l = nl ? (size_t)(nl - s) : strlen(s);
		if (line >= first && line < first + PAGE) printf("%.*s\n", (int)l, s);
		line++;
		s = nl ? nl + 1 : s + l;
	}
	if (line > first + PAGE) printf("-- more: ios3_boot p%d --\n", page + 1);
	else printf("-- end of report --\n");
	return 0;
}

/* the report (head, sum, rep). If it could look inside #5, #5 stays mounted, read-only: unmount5() after */
static int gather(char *head, size_t hsz) {
	char err[1200] = "";
	int inside = 0;
	if (os2 || os3f) P("-- 1. %s in its folder --\n", os_full);
	else P("-- 1. iOS 3 on #5 --\n");
	if ((s2_ok = os_ok())) {
		if (!os2 && !os3f) P("step 2 done: %llu files, %llu MB\n", s2_files, mb(s2_bytes));
		if (mount5(0, err, sizeof err) == 0) inside = 1;
		else if (!strncmp(err, "mount_hfs: exit", 15) && repair5(err, sizeof err) == 0) inside = 1;
		if (repaired5) P("#5 repaired (%s): the phone\n crashed while iOS 3 used it\n", repaired5 == 1 ? "journal replayed" : "fsck_hfs");
		if (!inside) PW(err, 3);
		else {
			unsigned long long fr, all;
			if (space5(&fr, &all) == 0) P("%s: %llu MB free of %llu MB%s\n", os2 || os3f ? "iOS 4's storage" : "#5", mb(fr), mb(all), fr < (20ull << 20) ? " (!! almost full)" : "");
		}
	} else
		PW(s2_why, 2);
	if (inside) {
		prep_status();
		rep_prep();
	}
	rep_last_start();
	if (os2 && !os1) { /* (0.1.94) */
		static char tb[24000];
		P("-- iOS 2 tests (last go2 the helper test stopped) --\n");
		if (read_file(ios2test, tb, sizeof tb) < 0) P("none\n");
		else P("%s", tb);
	}
	if (inside) rep_crashes();
	rep_kmsg();
	if (inside) {
		rep_out();
		rep_syslog();
		rep_daemons();
	}
	if (os1) S(s2_ok ? "ok" : "!!", s2_ok ? "%s is in its folder (the last start was iOS 1)" : "iOS 1 isn't installed", os_full);
	else if (os2) S(s2_ok ? "ok" : "!!", s2_ok ? "%s is in its folder (the last start was iOS 2)" : "iOS 2 isn't installed", os_full);
	else S(s2_ok ? "ok" : "!!", !s2_ok ? "iOS 3 isn't installed" : os3f ? "%s is in its folder" : "%s is on #5 (step 2)", os_full);
	if (inside) {
		if (pr.missing[0]) S("!!", "iOS 3 file missing: %.30s", pr.missing);
		if (pr.record && !pr.risky_left && pr.helper) S("ok", "prep done, helper works");
		else S("--", "prep not done yet");
	}
	{ /* (0.1.142) */
		static char gb[24001];
		static wfile_t pf;
		char *l, *e, *last = NULL, w[32];
		if (read_file(ios1go, gb, sizeof gb) > 0) {
			for (l = gb; l && *l; l = e ? e + 1 : NULL) {
				e = strchr(l, '\n');
				if (!strncmp(l, "> ", 2) || !strncmp(l, "< ", 2)) last = l;
			}
			S("--", "iOS 1: %.*s", (int)strcspn(gb, "\n"), gb);
			if (last) S("--", "iOS 1's last step: %.*s", (int)strcspn(last, "\n"), last);
		}
		if (newest_files(panic_dirs, 0, "panic", &pf, 1) == 1) stamp(w, sizeof w, pf.t), S("--", "the newest kernel crash: %s", w);
	}
	{
		struct stat st;
		if (stat(bootlog, &st) == 0) S("--", "a start was logged: page 2+");
		{ /* (0.1.132) */
			char lb[8192];
			if (!os2 && read_file(bootlog, lb, sizeof lb) >= 0 && strstr(lb, "Wi-Fi: iOS 4 isn't connected")) S("!!", "iOS 4 had no Wi-Fi at the last start");
			if (!os2 && net_said) S(net_said > 1 ? "ok" : "--", net_said > 1 ? "iOS 3 had Wi-Fi, and a DNS server" : "iOS 3 had Wi-Fi, but no DNS server");
		}
	}
	if (sb_starts >= 3) S("!!", "iOS 3's SpringBoard started %d times", sb_starts);
	if (inside && sysc.n && sysc.lib0[0]) S("!!", "crash in %.24s (4.)", sysc.lib0);
	if (panic_why[0]) S("!!", "then the phone crashed: %.20s", panic_why);
	if (out_prog[0]) S("!!", "%.12s stopped: an error (6.)", out_prog);
	{
		char ub[512], *u;
		if (read_tail(upd_log, ub, sizeof ub) >= 0 && (u = strstr(ub, "result: "))) {
			u += 8;
			u[strcspn(u, "\n")] = 0;
			if (!strncmp(u, "can't reach the repo", 20)) { /* (0.1.70) with the TLS error, if there was one */
				char *e = strstr(ub, "SSL: ");
				int code = e ? atoi(e + 5) : 0;
				if (code) S("--", "update: Cydia's (not here: SSL %d)", code), tls_lines(), upd_lines();
				else S("--", "update: Cydia's (not from here)");
			}
			else S(strncmp(u, "can", 3) ? "--" : "!!", "update: %.29s", u);
		}
	}
	S("--", "all of it at once: ios3_boot web");
	snprintf(head, hsz, "ios3_boot %s (looked, %s)\nRESULT: %s\n", VERSION, repaired5 ? "repaired #5" : "changed nothing",
	         result(inside));
	return inside;
}

static int save_report(const char *head) {
	int fd, e;
	unlink(report);
	if ((fd = open(report, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0 && !write_all(fd, head, strlen(head)) &&
	    !write_all(fd, sum, sum_len) && !write_all(fd, rep, rep_len))
		return close(fd);
	e = errno;
	if (fd >= 0) close(fd);
	errno = e;
	return -1;
}

static int look(void) {
	char head[200];
	printf("ios3_boot %s: looking (changes nothing)...\n", VERSION);
	gather(head, sizeof head);
	unmount5();
	if (save_report(head)) {
		printf("can't save %s: %s\n%s%s%s", report, strerror(errno), head, sum, rep);
		return 1;
	}
	return show_page(1);
}

/* ---------- web: all of it at once, for another phone or computer on the same Wi-Fi ---------- */

static char *wb; /* the text */
static size_t wl, wcap;

static void WA(const char *s, size_t n) {
	if (wl + n + 1 > wcap) {
		size_t nc = (wl + n + 1) << 1;
		char *p = realloc(wb, nc);
		if (!p) return;
		wb = p, wcap = nc;
	}
	memcpy(wb + wl, s, n);
	wl += n;
	wb[wl] = 0;
}

static void WF(const char *fmt, ...) {
	char b[1600];
	va_list ap;
	int n;
	va_start(ap, fmt);
	n = vsnprintf(b, sizeof b, fmt, ap);
	va_end(ap);
	if (n > 0) WA(b, (size_t)n < sizeof b ? (size_t)n : sizeof b - 1);
}

/* syslog's "Dec  5 10:31:44 host prog[pid]: ..." -> "10:31:44 prog[pid]: ..." (the host is the phone's name) */
static const char *no_host(const char *t, char *out, size_t sz) {
	char mon[4];
	int d, h, m, s, used = 0;
	if (sscanf(t, "%3[A-Za-z] %d %d:%d:%d %*s %n", mon, &d, &h, &m, &s, &used) == 5 && used > 0) {
		snprintf(out, sz, "%02d:%02d:%02d %s", h, m, s, t + used);
		return out;
	}
	return t;
}

/* a text's first and last lines (all of it if short), each scrubbed */
static void W_lines(const char *title, char *text, int first, int last, int syslog_lines) {
	static char *lp[20000];
	int n = 0, i;
	char *s = text;
	WF("\n%s\n", title);
	if (!text || !*text) {
		WF("(none)\n");
		return;
	}
	while (*s && n < 20000) {
		char *nl = strchr(s, '\n');
		lp[n++] = s;
		if (!nl) break;
		*nl = 0;
		s = nl + 1;
	}
	for (i = 0; i < n; i++) {
		char clean[1400], tl[1100];
		const char *t;
		if (n > first + last && i == first) {
			WF("... (%d lines left out) ...\n", n - first - last);
			if ((i = n - last) >= n) break;
		}
		if (strlen(lp[i]) > 1000) lp[i][1000] = 0;
		t = syslog_lines ? no_host(lp[i], tl, sizeof tl) : lp[i];
		scrub(t, strlen(t), clean, sizeof clean);
		WF("%s\n", clean);
	}
}

/* the kernel's messages without the ones it writes each time the phone sleeps and wakes (Wi-Fi, USB, power) */
static const char *const knoise[] = {"AppleBCMWLAN",
                                     "USBArbitrator",
                                     "PMUPowerSource",
                                     "AppleMultitouchN1SPI: enabled power",
                                     "AppleMultitouchN1SPI: disabled power",
                                     "BasebandSPIDevice::",
                                     "do_power_state_change",
                                     "set_crc_notification_state",
                                     "Message System Sleep",
                                     "pmu wake events",
                                     "Wakeup Packet",
                                     "_uart2TxFunction",
                                     "systemShutdown false",
                                     "WoWAssociatedExit",
                                     "HighlandParkAudioDevice: I2C write failed",
                                     "(line hidden)",
                                     NULL};
static void W_kmsg(const char *title, char *text, int last) {
	static char out[300000];
	size_t o = 0, l;
	int left = 0, i, same = 0;
	size_t lo = 0, ll = 0; /* the last line kept */
	char *s;
	if (text)
		for (s = text; *s;) {
			char *nl = strchr(s, '\n');
			if (nl) *nl = 0;
			for (i = 0; knoise[i] && !strstr(s, knoise[i]); i++)
				;
			if (knoise[i] || !s[strspn(s, " \t\r")]) left++;
			else if ((l = strlen(s)) + 60 + o < sizeof out) {
				/* (0.1.163) the same line again and again filled the report: once, and how often */
				if (ll && l == ll && !memcmp(out + lo, s, l)) same++;
				else {
					if (same) o += (size_t)snprintf(out + o, sizeof out - o, "  (that line %d times more)\n", same), same = 0;
					lo = o, ll = l;
					memcpy(out + o, s, l);
					o += l;
					out[o++] = '\n';
				}
			}
			if (!nl) break;
			s = nl + 1;
		}
	if (same) o += (size_t)snprintf(out + o, sizeof out - o, "  (that line %d times more)\n", same);
	out[o] = 0;
	W_lines(title, text ? out : NULL, 0, last, 0);
	if (left) WF("(%d lines about sleep, Wi-Fi, USB and power left out)\n", left);
}

/* lines from..from+max of a crash log (to a blank line if blank), not again those up to *shown */
static void W_range(char **lp, int n, int from, int max, int blank, int *shown) {
	int i;
	char clean[1400];
	if (from <= *shown) from = *shown + 1;
	if (from >= n) return;
	if (from > *shown + 1) WF("...\n");
	for (i = from; i < n && i < from + max; i++) {
		if (blank && i > from && !lp[i][strspn(lp[i], " \t")]) break;
		if (strlen(lp[i]) > 1000) lp[i][1000] = 0;
		scrub(lp[i], strlen(lp[i]), clean, sizeof clean);
		WF("%s\n", clean);
		*shown = i;
	}
}

/* a crash log: its top (which program, why), the thread that crashed and its registers */
static void W_crash(const char *title, const char *path) {
	static char buf[262144];
	static char *lp[8000];
	int n = 0, i, c = -1, r = -1, h = -1, shown = -1;
	char *x;
	WF("\n%s\n", title);
	if (read_file(path, buf, sizeof buf) < 0) {
		WF("(can't read it)\n");
		return;
	}
	for (x = buf; *x && n < 8000;) {
		char *nl = strchr(x, '\n');
		lp[n++] = x;
		if (!nl) break;
		*nl = 0;
		x = nl + 1;
	}
	for (i = 0; i < n; i++) {
		const char *t = lp[i] + strspn(lp[i], " \t");
		if (h < 0 && !strncmp(t, "Thread ", 7)) h = i; /* the top ends where the threads start */
		if (c < 0 && !strncmp(t, "Thread ", 7) && strstr(t, "Crashed")) c = i;
		if (r < 0 && strstr(t, "crashed with ARM Thread State")) r = i;
	}
	W_range(lp, n, 0, h >= 0 && h < 40 ? h : 40, 0, &shown);
	if (c >= 0) W_range(lp, n, c, 45, 1, &shown);
	if (r >= 0) W_range(lp, n, r, 10, 1, &shown);
	if (shown < n - 1) WF("... (%d more lines)\n", n - 1 - shown);
}

static void W_crashes(void) {
	int i;
	char when[32], t[300];
	WF("\n== iOS 3 crash logs ==\n");
	if (!ncrash) {
		WF("(none)\n");
		return;
	}
	WF("%d, %d since the last start:\n", ncrash, ncrash_since);
	for (i = 0; i < nprogs; i++) {
		stamp(when, sizeof when, progs[i].tn);
		WF(" %s x%d (%d since the last start), newest %s\n", progs[i].name, progs[i].n, progs[i].since, when);
	}
	for (i = 0; i < nprogs && i < 4; i++) {
		stamp(when, sizeof when, progs[i].tn);
		snprintf(t, sizeof t, "-- %.63s, the newest (%.31s) --", progs[i].name, when);
		W_crash(t, progs[i].newest);
		if (!i && progs[i].first[0] && strcmp(progs[i].first, progs[i].newest)) {
			stamp(when, sizeof when, progs[i].tf);
			snprintf(t, sizeof t, "-- %.63s, the first since the last start (%.31s) --", progs[i].name, when);
			W_crash(t, progs[i].first);
		}
	}
}

/* what is in one of iOS 3's folders: names, sizes, times */
static void W_dir(const char *title, const char *rel) {
	char dir[1100];
	DIR *dh;
	struct dirent *e;
	int n = 0;
	WF("\n%s\n", title);
	if (in3(dir, sizeof dir, rel) || !(dh = opendir(dir))) {
		WF("(none)\n");
		return;
	}
	while ((e = readdir(dh)) && n < 80) {
		char path[1400], when[32], nm[300];
		struct stat st;
		if (e->d_name[0] == '.') continue;
		snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
		if (lstat(path, &st)) continue;
		stamp(when, sizeof when, st.st_mtime);
		scrub(e->d_name, strlen(e->d_name), nm, sizeof nm);
		WF(" %s%s  %lld bytes  %s\n", nm, S_ISDIR(st.st_mode) ? "/" : "", (long long)st.st_size, when);
		n++;
	}
	closedir(dh);
	if (!n) WF("(empty)\n");
}

/* the lines of text with a problem word, each once (lines that differ only in their digits count as one,
 * with how many), in the order they first came; at most max */
static void W_problems(const char *title, char *text, int syslog_lines, unsigned max) {
	static uline_t ul[6000];
	static uniq_t q;
	unsigned i;
	char *s = text;
	WF("\n%s\n", title);
	if (!text || !*text) {
		WF("(none)\n");
		return;
	}
	uniq_init(&q, ul, 6000);
	while (*s) {
		char *nl = strchr(s, '\n');
		if (nl) *nl = 0;
		if (strlen(s) > 1000) s[1000] = 0;
		if (alarming(s)) (void)uniq_add(&q, s);
		if (!nl) break;
		s = nl + 1;
	}
	for (i = 0; i < q.n; i++) {
		char clean[1400], tl[1100], line[1440];
		const char *t;
		if (q.n > max && i == max / 2) {
			WF("... (%u left out) ...\n", q.n - max);
			i = q.n - (max - max / 2);
		}
		t = syslog_lines ? no_host(ul[i].s, tl, sizeof tl) : ul[i].s;
		scrub(t, strlen(t), clean, sizeof clean);
		counted(line, sizeof line, ul[i].n, clean);
		WF("%s\n", line);
	}
	if (!q.n) WF("(none)\n");
}

/* the files on #5 that changed during the last start (what iOS 3 wrote), oldest first, with when (seconds
 * after the start). Not the crash logs (above), nor dhcpclient's (their names hold the router's address) */
typedef struct {
	char rel[300];
	long secs;
	long long size;
} chg_t;
static chg_t chg[500];
static int nchg, nchg_all;

static void walk_changed(char *path, size_t len, size_t cap, size_t root, int depth) {
	DIR *d;
	struct dirent *e;
	if (depth > 12 || !(d = opendir(path))) return;
	while ((e = readdir(d))) {
		struct stat st;
		size_t l2 = len + 1 + strlen(e->d_name);
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || l2 + 1 >= cap) continue;
		path[len] = '/';
		memcpy(path + len + 1, e->d_name, strlen(e->d_name) + 1);
		if (lstat(path, &st) == 0) {
			if (S_ISDIR(st.st_mode)) {
				if (!strstr(path + root, "/CrashReporter") && !strstr(path + root, "/dhcpclient") && strcmp(path + root, "/dev"))
					walk_changed(path, l2, cap, root, depth + 1);
			} else if (S_ISREG(st.st_mode) && st.st_mtime >= start_t) {
				nchg_all++;
				if (nchg < 500) {
					snprintf(chg[nchg].rel, sizeof chg[nchg].rel, "%s", path + root);
					chg[nchg].secs = (long)(st.st_mtime - start_t), chg[nchg++].size = (long long)st.st_size;
				}
			}
		}
		path[len] = 0;
	}
	closedir(d);
}

static void W_changed(void) {
	static char path[1400];
	int i, j;
	WF("\n== files iOS 3 changed in the last start (s after it) ==\n");
	if (!start_t) {
		WF("(no start logged)\n");
		return;
	}
	snprintf(path, sizeof path, "%s", mnt);
	nchg = nchg_all = 0;
	walk_changed(path, strlen(path), sizeof path, strlen(mnt), 0);
	for (i = 1; i < nchg; i++) /* oldest first */
		for (j = i; j > 0 && chg[j].secs < chg[j - 1].secs; j--) {
			chg_t t = chg[j];
			chg[j] = chg[j - 1], chg[j - 1] = t;
		}
	for (i = 0; i < nchg && i < 200; i++) {
		char clean[700];
		scrub(chg[i].rel, strlen(chg[i].rel), clean, sizeof clean);
		WF("%5ld %s  %lld bytes\n", chg[i].secs, clean, chg[i].size);
	}
	if (nchg_all > 200) WF("... and %d more\n", nchg_all - 200);
	if (!nchg_all) WF("(none)\n");
}

/* ---------- names for the addresses in SpringBoard's crashes ---------- */

/* SpringBoard's crash logs and its exceptions' "Stack: (...)" in the syslog give only addresses: under this
 * kernel ReportCrash can't read iOS 3's list of loaded libraries ("TASK_DYLD_INFO failed"). The names are in
 * the programs themselves: where each Objective-C method's code starts (their Objective-C data) and their
 * symbol tables. This reads them, read only, from SpringBoard on #5 and from iOS 3's dyld shared cache (all
 * its libraries in one file), only for the libraries the addresses are in. No division (armv7). */

#define BLK  16384
#define NBLK 256
static unsigned char blk_d[NBLK][BLK]; /* parts of the files, each read once */
static struct {
	int fd, len;
	long long at;
} blk_tag[NBLK];
static int blk_init;

static int rdat(int fd, long long off, void *buf, size_t n) {
	unsigned char *o = buf;
	int i;
	if (!blk_init) {
		for (i = 0; i < NBLK; i++) blk_tag[i].fd = -1;
		blk_init = 1;
	}
	if (off < 0 || fd < 0) return -1;
	while (n) {
		long long b = off & ~(long long)(BLK - 1);
		unsigned s = ((unsigned)((unsigned long long)b >> 14) ^ ((unsigned)fd << 5)) & (NBLK - 1);
		size_t in = (size_t)(off - b), take;
		if (blk_tag[s].fd != fd || blk_tag[s].at != b) {
			ssize_t got = pread(fd, blk_d[s], BLK, (off_t)b);
			if (got <= 0) {
				blk_tag[s].fd = -1;
				return -1;
			}
			blk_tag[s].fd = fd, blk_tag[s].at = b, blk_tag[s].len = (int)got;
		}
		if (in >= (size_t)blk_tag[s].len) return -1;
		take = (size_t)blk_tag[s].len - in;
		if (take > n) take = n;
		memcpy(o, blk_d[s] + in, take);
		o += take, off += (long long)take, n -= take;
	}
	return 0;
}

/* little-endian numbers (the phone and the computers that test this are), and fat headers' big-endian ones */
static uint32_t U32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t U64(const unsigned char *p) { return (uint64_t)U32(p) | (uint64_t)U32(p + 4) << 32; }
static uint32_t B32(const unsigned char *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | (uint32_t)p[3]; }

/* a string at a file offset (cut at cap-1); -1 if there is none */
static int rdstr_off(int fd, long long off, char *buf, size_t cap) {
	size_t n = 0;
	while (n + 1 < cap) {
		if (rdat(fd, off + (long long)n, buf + n, 1)) break;
		if (!buf[n]) return n ? 0 : -1;
		n++;
	}
	buf[n] = 0;
	return n ? 0 : -1;
}

typedef struct {
	uint32_t a, nm; /* where its code starts; its name: in the file's string table (kind 0) or in mpool (kind 1) */
	unsigned char kind; /* 1: the name is in mpool; 2: ARM code (not Thumb) */
} msym_t;
typedef struct {
	uint32_t a, n, i1, esz; /* a section: where, its size, its first entry in the imports list, the size of an entry */
} msect_t;
typedef struct {
	char name[48];
	int fd, in_cache, ok;
	long long hdr, slice; /* the file offsets of its Mach-O header and of its fat slice (0: none, and in the cache) */
	uint32_t lo, hi;      /* its code (__TEXT) */
	struct {
		uint32_t vm, size;
		long long off;
	} seg[16];
	int nseg;
	uint32_t symoff, nsyms, stroff, strsize, cls_a, cls_n, cat_a, cat_n;
	uint32_t cstr_a, cstr_n; /* its strings (__TEXT,__cstring) */
	/* for the code map (0.1.25): its code (__text), the calls to other libraries (stubs) and the pointers to them,
	 * its strings, Objective-C's lists of the selectors and classes it uses, its CFStrings, its imports list */
	uint32_t text_a, text_n, selr_a, selr_n, clsr_a, clsr_n, cfs_a, cfs_n, isym_off, nisym, data_a, data_n;
	msect_t stubs[2], ptrs[4], cstrs[4];
	int nstubs, nptrs, ncstrs;
	msym_t *s;
	int ns, cap;
} mimg_t;
typedef struct {
	uint32_t lo, hi, path; /* its __TEXT, where its path is */
	uint64_t a;            /* where its header is */
	int img;               /* in mimgs once loaded, -1 */
} cimg_t;

static char *mpool;
static size_t mpool_len, mpool_cap;
static int cache_fd = -1, ncmap, ncimg, nmimg;
static struct {
	uint64_t a, size, off;
} cmap[8];
static cimg_t *cimg;
static mimg_t sb_img, dyld_img, mimgs[80];
static mimg_t *prog_img = &sb_img; /* the program the addresses are from: SpringBoard (mediaserverd for its notes) */

/* where an address of the image is in its file; -1 if it isn't */
static long long a2off(const mimg_t *m, uint32_t a) {
	int i;
	if (m->in_cache) {
		for (i = 0; i < ncmap; i++)
			if (a >= cmap[i].a && a - cmap[i].a < cmap[i].size) return (long long)(cmap[i].off + (a - cmap[i].a));
		return -1;
	}
	for (i = 0; i < m->nseg; i++)
		if (a >= m->seg[i].vm && a - m->seg[i].vm < m->seg[i].size) return m->slice + m->seg[i].off + (a - m->seg[i].vm);
	return -1;
}

static int rd32(const mimg_t *m, uint32_t a, uint32_t *v) {
	unsigned char b[4];
	long long o = a2off(m, a);
	if (o < 0 || rdat(m->fd, o, b, 4)) return -1;
	*v = U32(b);
	return 0;
}

static int rdstr_a(const mimg_t *m, uint32_t a, char *buf, size_t cap) {
	long long o = a2off(m, a);
	return o < 0 ? -1 : rdstr_off(m->fd, o, buf, cap);
}

/* its load commands: segments, the symbol table, where the Objective-C class and category lists are */
static int mach_parse(mimg_t *m) {
	unsigned char h[28], c[80], x[68];
	uint32_t ncmds, sz, i, j, cmd, csz = 0;
	long long lc;
	if (rdat(m->fd, m->hdr, h, 28) || U32(h) != 0xfeedfaceu) return -1;
	ncmds = U32(h + 16), sz = U32(h + 20);
	if (ncmds > 400 || sz > 65536) return -1;
	for (i = 0, lc = m->hdr + 28; i < ncmds; i++, lc += csz) {
		if (rdat(m->fd, lc, c, 8)) return -1;
		cmd = U32(c), csz = U32(c + 4);
		if (csz < 8 || csz > sz) return -1;
		if (cmd == 1 && csz >= 56 && !rdat(m->fd, lc, c, 56)) { /* LC_SEGMENT */
			uint32_t vm = U32(c + 24), vs = U32(c + 28), fo = U32(c + 32), fs = U32(c + 36), ns = U32(c + 48);
			if (!strncmp((char *)c + 8, "__TEXT", 16)) m->lo = vm, m->hi = vm + vs;
			else if (!strncmp((char *)c + 8, "__DATA", 16)) m->data_a = vm, m->data_n = vs;
			if (fs && m->nseg < 16) m->seg[m->nseg].vm = vm, m->seg[m->nseg].size = fs, m->seg[m->nseg++].off = fo;
			for (j = 0; j < ns && j < 64 && 56 + (j + 1) * 68 <= csz; j++) {
				uint32_t sa, sn, ty, r1, r2;
				if (rdat(m->fd, lc + 56 + (long long)j * 68, x, 68)) break;
				sa = U32(x + 32), sn = U32(x + 36), ty = U32(x + 56) & 0xff, r1 = U32(x + 60), r2 = U32(x + 64);
				if (!strncmp((char *)x, "__objc_classlist", 16) || !strncmp((char *)x, "__class_list", 16))
					m->cls_a = sa, m->cls_n = sn;
				else if (!strncmp((char *)x, "__objc_catlist", 16) || !strncmp((char *)x, "__category_list", 16))
					m->cat_a = sa, m->cat_n = sn;
				else if (!strncmp((char *)x, "__cstring", 16) && !strncmp((char *)x + 16, "__TEXT", 16))
					m->cstr_a = sa, m->cstr_n = sn;
				if (!strncmp((char *)x, "__text", 16) && !strncmp((char *)x + 16, "__TEXT", 16)) m->text_a = sa, m->text_n = sn;
				else if (!strncmp((char *)x, "__objc_selrefs", 16) || !strncmp((char *)x, "__message_refs", 16))
					m->selr_a = sa, m->selr_n = sn;
				else if (!strncmp((char *)x, "__objc_classrefs", 16) || !strncmp((char *)x, "__cls_refs", 16))
					m->clsr_a = sa, m->clsr_n = sn;
				else if (!strncmp((char *)x, "__cfstring", 16)) m->cfs_a = sa, m->cfs_n = sn;
				if (ty == 8 && r2 >= 4 && m->nstubs < 2) { /* S_SYMBOL_STUBS: r2 is the size of one */
					msect_t t = {sa, sn, r1, r2};
					m->stubs[m->nstubs++] = t;
				} else if ((ty == 6 || ty == 7) && m->nptrs < 4) { /* S_NON_LAZY_ and S_LAZY_SYMBOL_POINTERS */
					msect_t t = {sa, sn, r1, 4};
					m->ptrs[m->nptrs++] = t;
				} else if (ty == 2 && m->ncstrs < 4) { /* S_CSTRING_LITERALS */
					msect_t t = {sa, sn, 0, 1};
					m->cstrs[m->ncstrs++] = t;
				}
			}
		} else if (cmd == 2 && csz >= 24 && !rdat(m->fd, lc, c, 24)) /* LC_SYMTAB */
			m->symoff = U32(c + 8), m->nsyms = U32(c + 12), m->stroff = U32(c + 16), m->strsize = U32(c + 20);
		else if (cmd == 11 && csz >= 80 && !rdat(m->fd, lc, c, 80)) /* LC_DYSYMTAB: the imports list */
			m->isym_off = U32(c + 56), m->nisym = U32(c + 60);
	}
	return m->hi > m->lo ? 0 : -1;
}

static uint32_t pool_add(const char *s) {
	size_t l = strlen(s) + 1;
	if (mpool_len + l > mpool_cap) {
		size_t nc = (mpool_len + l) << 1;
		char *p;
		if (nc > (64u << 20) || !(p = realloc(mpool, nc))) return UINT32_MAX;
		mpool = p, mpool_cap = nc;
	}
	memcpy(mpool + mpool_len, s, l);
	mpool_len += l;
	return (uint32_t)(mpool_len - l);
}

static void add_sym(mimg_t *m, uint32_t a, uint32_t nm, int kind) {
	if (nm == UINT32_MAX) return;
	if (m->ns == m->cap) {
		int nc = m->cap ? m->cap << 1 : 4096;
		msym_t *n;
		if (nc > (1 << 22) || !(n = realloc(m->s, (size_t)nc * sizeof *n))) return;
		m->s = n, m->cap = nc;
	}
	m->s[m->ns].a = a, m->s[m->ns].nm = nm, m->s[m->ns++].kind = (unsigned char)kind;
}

/* an Objective-C method list (32-bit: name, types, code), as "-[Class method]" */
static void load_methods(mimg_t *m, uint32_t list, const char *cls, char pm) {
	uint32_t f, n, es, i, sel, imp;
	char s[256], full[400];
	if (!list || rd32(m, list, &f) || rd32(m, list + 4, &n)) return;
	es = f & 0xfffcu;
	if ((f & 0x80000000u) || es < 12 || es > 64 || n > 30000) return; /* not the old kind */
	for (i = 0; i < n; i++) {
		uint32_t a = list + 8 + i * es;
		if (rd32(m, a, &sel) || rd32(m, a + 8, &imp) || !imp || rdstr_a(m, sel, s, sizeof s)) continue;
		snprintf(full, sizeof full, "%c[%s %s]", pm, cls, s);
		add_sym(m, imp & ~1u, pool_add(full), imp & 1 ? 1 : 3); /* bit 0 of where it starts: Thumb code */
	}
}

/* its classes' methods (32-bit class: isa, superclass, cache, vtable, data; data: flags, start, size, ivar
 * layout, name, methods), their class methods (the metaclass's), and its categories' */
static void load_objc(mimg_t *m) {
	uint32_t i, c, isa, d, nm, ml, cls, im, cm;
	char cn[200], catn[100], full[320];
	for (i = 0; i + 4 <= m->cls_n && i < 4 * 30000; i += 4) {
		if (rd32(m, m->cls_a + i, &c) || !c || rd32(m, c, &isa) || rd32(m, c + 16, &d)) continue;
		d &= ~3u;
		if (rd32(m, d + 16, &nm) || rdstr_a(m, nm, cn, sizeof cn)) continue;
		if (!rd32(m, d + 20, &ml)) load_methods(m, ml, cn, '-');
		if (isa && !rd32(m, isa + 16, &d) && !rd32(m, (d & ~3u) + 20, &ml)) load_methods(m, ml, cn, '+');
	}
	for (i = 0; i + 4 <= m->cat_n && i < 4 * 30000; i += 4) {
		if (rd32(m, m->cat_a + i, &c) || !c || rd32(m, c, &nm) || rd32(m, c + 4, &cls) || rd32(m, c + 8, &im) ||
		    rd32(m, c + 12, &cm))
			continue;
		if (rdstr_a(m, nm, catn, sizeof catn)) strcpy(catn, "?");
		if (!cls || rd32(m, cls + 16, &d) || rd32(m, (d & ~3u) + 16, &nm) || rdstr_a(m, nm, cn, sizeof cn)) strcpy(cn, "?");
		snprintf(full, sizeof full, "%s(%s)", cn, catn);
		load_methods(m, im, full, '-');
		load_methods(m, cm, full, '+');
	}
}

/* by address; at the same address the symbol table's name last (the one picked: it has categories' names) */
static int msym_cmp(const void *x, const void *y) {
	uint32_t a = ((const msym_t *)x)->a, b = ((const msym_t *)y)->a;
	return a != b ? (a < b ? -1 : 1) : (int)(((const msym_t *)y)->kind & 1) - (int)(((const msym_t *)x)->kind & 1);
}

/* its symbols that are code, and its Objective-C methods, sorted */
static void load_syms(mimg_t *m) {
	unsigned char e[12];
	uint32_t i, v;
	long long base = m->in_cache ? 0 : m->slice;
	for (i = 0; i < m->nsyms && i < 3000000; i++) {
		if (rdat(m->fd, base + m->symoff + (long long)i * 12, e, 12)) break;
		if ((e[4] & 0xe0) || (e[4] & 0x0e) != 0x0e) continue; /* a debug entry, or not in a section */
		v = U32(e + 8) & ~1u;
		if (v >= m->lo && v < m->hi && U32(e) < m->strsize) add_sym(m, v, U32(e), e[6] & 8 ? 0 : 2); /* N_ARM_THUMB_DEF */
	}
	load_objc(m);
	if (m->ns) qsort(m->s, (size_t)m->ns, sizeof *m->s, msym_cmp);
	m->ok = 1;
}

static const char *msym_name(const mimg_t *m, const msym_t *s, char *buf, size_t cap) {
	if (s->kind & 1) return mpool + s->nm;
	if (rdstr_off(m->fd, (m->in_cache ? 0 : m->slice) + m->stroff + s->nm, buf, cap)) return "?";
	return buf[0] == '_' && buf[1] ? buf + 1 : buf; /* C's names start with one _ more */
}

static void rd_close(int fd);

/* a program or library file, SpringBoard or dyld (its armv7 part if it has more than one). Both are where
 * their files say (iOS 3 doesn't move them) */
static int img_parse(mimg_t *m, const char *path, const char *name) {
	unsigned char h[8], f[20];
	uint32_t n, i;
	long long pick = -1;
	memset(m, 0, sizeof *m);
	snprintf(m->name, sizeof m->name, "%s", name);
	if ((m->fd = open(path, O_RDONLY)) < 0 || rdat(m->fd, 0, h, 8)) return -1;
	if (B32(h) == 0xcafebabeu) {
		for (i = 0, n = B32(h + 4); i < n && i < 8; i++) {
			if (rdat(m->fd, 8 + (long long)i * 20, f, 20)) break;
			if (B32(f) == 12 && (pick < 0 || B32(f + 4) == 9)) pick = B32(f + 8); /* ARM; v7 */
		}
		if (pick < 0) return -1;
		m->slice = m->hdr = pick;
	}
	return mach_parse(m);
}

static int img_open(mimg_t *m, const char *path, const char *name) {
	if (img_parse(m, path, name)) {
		rd_close(m->fd);
		m->fd = -1;
		return -1;
	}
	load_syms(m);
	return 0;
}

/* a file read with rdat closed: its parts in rdat's memory forgotten (a new file may get its number) */
static void rd_close(int fd) {
	int i;
	if (fd < 0) return;
	for (i = 0; i < NBLK; i++)
		if (blk_tag[i].fd == fd) blk_tag[i].fd = -1;
	close(fd);
}

/* iOS 3's dyld shared cache: where its parts are mapped, and where each library's code is */
static int cache_open(const char *path) {
	unsigned char h[32], x[32];
	uint32_t moff, mcnt, ioff, icnt, i;
	mimg_t t;
	if ((cache_fd = open(path, O_RDONLY)) < 0) return -1;
	if (rdat(cache_fd, 0, h, 32) || memcmp(h, "dyld_v1", 7)) return -1;
	moff = U32(h + 16), mcnt = U32(h + 20), ioff = U32(h + 24), icnt = U32(h + 28);
	if (!mcnt || mcnt > 8 || !icnt || icnt > 5000 || !(cimg = calloc(icnt, sizeof *cimg))) return -1;
	for (i = 0; i < mcnt; i++) {
		if (rdat(cache_fd, moff + (long long)i * 32, x, 32)) return -1;
		cmap[i].a = U64(x), cmap[i].size = U64(x + 8), cmap[i].off = U64(x + 16);
	}
	ncmap = (int)mcnt;
	for (i = 0; i < icnt; i++) {
		cimg[i].img = -1;
		if (rdat(cache_fd, ioff + (long long)i * 32, x, 32)) break;
		cimg[i].a = U64(x), cimg[i].path = U32(x + 24);
		memset(&t, 0, sizeof t);
		t.fd = cache_fd, t.in_cache = 1;
		if (cimg[i].a > 0xffffffffu || (t.hdr = a2off(&t, (uint32_t)cimg[i].a)) < 0 || mach_parse(&t)) continue;
		cimg[i].lo = t.lo, cimg[i].hi = t.hi;
	}
	ncimg = (int)i;
	return 0;
}

/* (0.1.104) iOS 2 has no shared cache: each library is its own file, at its own fixed place. Their places,
 * read once from the folder's library files; img_for opens one when an address is in it */
static char **cpath;
static void lib_dir2(const char *rel, int fw) {
	char d[1100], p[1400];
	DIR *dd;
	struct dirent *e;
	if (in3(d, sizeof d, rel) || !(dd = opendir(d))) return;
	while ((e = readdir(dd)) && ncimg < 600) {
		mimg_t t;
		size_t n = strlen(e->d_name);
		if (e->d_name[0] == '.') continue;
		if (fw) {
			if (n < 11 || strcmp(e->d_name + n - 10, ".framework")) continue;
			snprintf(p, sizeof p, "%s/%s/%.*s", d, e->d_name, (int)(n - 10), e->d_name);
		} else {
			if (n < 7 || strcmp(e->d_name + n - 6, ".dylib")) continue;
			snprintf(p, sizeof p, "%s/%s", d, e->d_name);
		}
		if (img_parse(&t, p, "")) {
			rd_close(t.fd);
			continue;
		}
		rd_close(t.fd);
		if (!t.lo || !(cpath[ncimg] = strdup(p))) continue;
		cimg[ncimg].lo = t.lo, cimg[ncimg].hi = t.hi, cimg[ncimg].img = -1, cimg[ncimg].a = 0;
		ncimg++;
	}
	closedir(dd);
}

/* iOS 3's cache (its armv7 one, else armv6), opened once; 0 if it's open */
static int cache3(void) {
	static int st; /* 1 open, -1 not */
	char p[1100];
	int i;
	if (!st && os2) {
		st = -1;
		if ((cimg = calloc(600, sizeof *cimg)) && (cpath = calloc(600, sizeof *cpath))) {
			lib_dir2("/usr/lib", 0);
			lib_dir2("/System/Library/Frameworks", 1);
			lib_dir2("/System/Library/PrivateFrameworks", 1);
			if (ncimg) st = 1;
		}
	}
	if (!st) {
		st = -1;
		for (i = 0; libs3[i] && st < 0; i++)
			if (strstr(libs3[i], "dyld_shared_cache") && !in3(p, sizeof p, libs3[i]) && !cache_open(p)) st = 1;
	}
	return st > 0 ? 0 : -1;
}

/* the image an address is in: SpringBoard, or one of the cache's libraries (read the first time) */
static mimg_t *img_for(uint32_t a) {
	int i;
	if (prog_img && prog_img->ok && a >= prog_img->lo && a < prog_img->hi) return prog_img;
	if (dyld_img.ok && a >= dyld_img.lo && a < dyld_img.hi) return &dyld_img;
	for (i = 0; i < ncimg; i++) {
		mimg_t *m;
		char p[300];
		if (a < cimg[i].lo || a >= cimg[i].hi) continue;
		if (cimg[i].img >= 0) return mimgs[cimg[i].img].ok ? &mimgs[cimg[i].img] : NULL;
		if (nmimg == 80) return NULL;
		m = &mimgs[nmimg];
		if (cpath) { /* (0.1.104) iOS 2: its own file */
			const char *b = strrchr(cpath[i], '/');
			cimg[i].img = nmimg++;
			return img_open(m, cpath[i], b ? b + 1 : cpath[i]) ? NULL : m;
		}
		memset(m, 0, sizeof *m);
		m->fd = cache_fd, m->in_cache = 1;
		cimg[i].img = nmimg++;
		if ((m->hdr = a2off(m, (uint32_t)cimg[i].a)) < 0 || mach_parse(m)) return NULL;
		if (!rdstr_off(cache_fd, cimg[i].path, p, sizeof p))
			snprintf(m->name, sizeof m->name, "%.47s", strrchr(p, '/') ? strrchr(p, '/') + 1 : p);
		load_syms(m);
		return m;
	}
	return NULL;
}

/* 1 if s has n characters or more before its end (strnlen isn't in iOS 4.1: 0.1.23 stopped on it) */
static int at_least(const char *s, size_t n) {
	size_t i;
	for (i = 0; i < n; i++)
		if (!s[i]) return 0;
	return 1;
}

/* a C++ name made readable, the simple kinds ("_ZN2CA12WindowServer6Server15detect_displaysEv" is
 * CA::WindowServer::Server::detect_displays()); other names as they are */
static const char *demangle(const char *s, char *out, size_t cap) {
	const char *p = s, *last = NULL;
	size_t l = 0, lastn = 0;
	int n = 0, nested;
	if (strncmp(p, "_Z", 2) || cap < 64) return s;
	p += 2;
	if ((nested = *p == 'N'))
		for (p++; *p == 'K' || *p == 'V' || *p == 'r'; p++)
			;
	for (;;) {
		unsigned long k;
		char *e;
		if (*p == 'L') p++; /* (a name inside one file) */
		if (*p < '1' || *p > '9') break;
		k = strtoul(p, &e, 10);
		if (k > 200 || !at_least(e, k) || l + k + 20 >= cap) return s;
		if (n++) out[l++] = ':', out[l++] = ':';
		memcpy(out + l, e, k);
		l += k, last = e, lastn = k, p = e + k;
		if (!nested) break;
	}
	if (!n) return s;
	if (nested) {
		if ((*p == 'C' || *p == 'D') && p[1] >= '0' && p[1] <= '3' && l + lastn + 20 < cap) { /* a constructor, a destructor */
			out[l++] = ':', out[l++] = ':';
			if (*p == 'D') out[l++] = '~';
			memcpy(out + l, last, lastn);
			l += lastn, p += 2;
		}
		if (*p == 'E') p++;
		else if (*p) { /* an operator, a template ...: not read further */
			memcpy(out + l, *p == 'I' ? "<...>" : "::...", 5);
			l += 5, p = "x";
		}
	}
	if (*p) {
		memcpy(out + l, p[0] == 'v' && !p[1] ? "()" : "(...)", p[0] == 'v' && !p[1] ? 2 : 5);
		l += p[0] == 'v' && !p[1] ? 2 : 5;
	}
	out[l] = 0;
	return out;
}

/* "0x00029b3c SpringBoard -[SBFoo bar:] + 36". ret: a return address (its call is just before it) */
static void addr_name(uint32_t a, int ret, char *out, size_t cap) {
	uint32_t k = a & ~1u;
	mimg_t *m;
	int lo = 0, hi, best = -1;
	char nb[300], db[300];
	if (ret && k) k--;
	if (!(m = img_for(k))) {
		snprintf(out, cap, "0x%08x ?", a);
		return;
	}
	for (hi = m->ns - 1; lo <= hi;) {
		int mid = (lo + hi) >> 1;
		if (m->s[mid].a <= k) best = mid, lo = mid + 1;
		else hi = mid - 1;
	}
	if (best < 0) snprintf(out, cap, "0x%08x %s +0x%x", a, m->name, (a & ~1u) - m->lo);
	else
		snprintf(out, cap, "0x%08x %s %s + %u", a, m->name, demangle(msym_name(m, &m->s[best], nb, sizeof nb), db, sizeof db),
		         (a & ~1u) - m->s[best].a);
}

/* the numbers in an exception's "Stack: (\n 861696817,\n ...)" */
static int stack_nums(const char *s, uint32_t *v, int max) {
	int n = 0;
	char *e;
	while (*s && n < max) {
		unsigned long x;
		if (*s < '0' || *s > '9') {
			s++;
			continue;
		}
		x = strtoul(s, &e, s[0] == '0' && (s[1] == 'x' || s[1] == 'X') ? 16 : 10);
		if (e == s) {
			s++;
			continue;
		}
		v[n++] = (uint32_t)x;
		s = e;
	}
	return n;
}

/* a crash log's thread that crashed, with names; and its registers pc (where it was) and lr (where it would
 * have gone back to) */
static void W_named(const char *title, const char *path) {
	static char buf[262144];
	char *s, nb[400];
	int in = 0, n = 0, st = 0;
	WF("\n%s\n", title);
	if (read_file(path, buf, sizeof buf) < 0) {
		WF("(can't read it)\n");
		return;
	}
	for (s = buf; *s;) {
		char *nl = strchr(s, '\n'), im[64], *k;
		int fr;
		unsigned a;
		if (nl) *nl = 0;
		if (!in && !strncmp(s, "Thread ", 7) && strstr(s, "Crashed")) in = 1;
		else if (in == 1 && !s[strspn(s, " \t")]) in = 2;
		else if (in == 1 && sscanf(s, "%d %63s 0x%x", &fr, im, &a) == 3 && n++ < 60) {
			addr_name((uint32_t)a, fr > 0, nb, sizeof nb);
			WF("%2d %s\n", fr, nb);
		}
		if (strstr(s, "crashed with ARM Thread State")) st = 1;
		else if (st && st < 8) {
			st++;
			if ((k = strstr(s, "pc: 0x"))) addr_name((uint32_t)strtoul(k + 4, NULL, 16), 0, nb, sizeof nb), WF("pc %s\n", nb);
			if ((k = strstr(s, "lr: 0x"))) addr_name((uint32_t)strtoul(k + 4, NULL, 16), 1, nb, sizeof nb), WF("lr %s\n", nb);
		}
		if (!nl) break;
		s = nl + 1;
	}
	if (!n) WF("(no frames)\n");
}

/* (0.1.132) an app iOS 3 closed because it was stuck ("failed to resume in time": no thread crashed, so W_crash and
 * W_named have nothing): why, and where each of its threads was, the highlighted one first and longest */
static void W_stuck1(const char *name, const char *path, mimg_t *im_app) {
	static char buf[262144];
	static char *lp[8000];
	char nb[400], clean[1400], p[1100], im[64], when[32];
	struct stat fst;
	int n = 0, i, k, hi = 0, thr, fr, cnt, others = 0;
	unsigned a;
	char *x;
	if (read_file(path, buf, sizeof buf) < 0) return;
	for (x = buf; *x && n < 8000;) {
		char *nl = strchr(x, '\n');
		lp[n++] = x + strspn(x, " \t");
		if (!nl) break;
		*nl = 0;
		x = nl + 1;
	}
	stamp(when, sizeof when, stat(path, &fst) ? 0 : fst.st_mtime);
	WF("\n-- %.63s, the newest (%s) --\n", name, when);
	prog_img = NULL;
	for (i = 0; i < n; i++) {
		if (!strncmp(lp[i], "Path:", 5) && !im_app->ok) {
			const char *q = lp[i] + 5 + strspn(lp[i] + 5, " \t");
			if (!strstr(q, "..") && !in3(p, sizeof p, q) && !img_open(im_app, p, name)) prog_img = im_app;
		}
		if (!strncmp(lp[i], "Highlighted Thread:", 19)) hi = atoi(lp[i] + 19);
		if (!strncmp(lp[i], "Exception Codes:", 16) || strstr(lp[i], " in time") || strstr(lp[i], "CPU time")) {
			scrub(lp[i], strlen(lp[i]), clean, sizeof clean);
			WF("%.300s\n", clean);
		}
	}
	for (k = 0; k < 2; k++) /* the highlighted one, then the others */
		for (i = 0; i < n; i++) {
			if (sscanf(lp[i], "Thread %d", &thr) != 1 || !strchr(lp[i], ':') || strstr(lp[i], "Thread State") || (thr == hi) == k) continue;
			if (k && ++others > 12) break;
			WF("thread %d%s:\n", thr, k ? "" : " (the one that was stuck)");
			for (cnt = 0, i++; i < n && lp[i][0] && strncmp(lp[i], "Thread ", 7); i++)
				if (sscanf(lp[i], "%d %63s 0x%x", &fr, im, &a) == 3 && cnt++ < (k ? 14 : 50)) {
					addr_name((uint32_t)a, fr > 0, nb, sizeof nb);
					if (strchr(nb, '?')) WF("%2d %s (%s)\n", fr, nb, im);
					else WF("%2d %s\n", fr, nb);
				}
			i--;
		}
	prog_img = &sb_img;
}
static const char *ios1test;
/* (0.1.143) what our helper wrote in iOS 1 (its own lines and each program's start), the end of it, into b */
static int ios1_notes(char *b, size_t cap) {
	static char f[65537];
	char q[1100], *l, *e;
	size_t n = 0;
#ifdef TEST
	snprintf(q, sizeof q, "%s/ios1%s", inst_var ? inst_var : "", OUT3);
#else
	snprintf(q, sizeof q, "/private/var/ios1%s", OUT3);
#endif
	b[0] = 0;
	if (read_tail(q, f, sizeof f) <= 0) return 0;
	for (l = f; l && *l; l = e ? e + 1 : NULL) {
		size_t k;
		e = strchr(l, '\n');
		k = strcspn(l, "\n");
		if (k > 220 || (strncmp(l, "-- helper: ", 11) && strncmp(l, "== ", 3))) continue;
		while (n && n + k + 2 > cap) { /* the oldest half goes */
			size_t h = strcspn(b + n / 2, "\n") + n / 2 + 1;
			if (h > n) h = n;
			memmove(b, b + h, n - h + 1), n -= h;
		}
		if (k + 2 > cap) continue;
		memcpy(b + n, l, k), n += k, b[n++] = '\n', b[n] = 0;
	}
	return (int)n;
}
/* (0.1.144) how iOS 1 draws: its SpringBoard looks for the first iPhone's graphics chip (MBX), which isn't here. The
 * names (only names) its drawing libraries give, and the ones they ask others for */
static unsigned long le32(const unsigned char *p); /* (further down) */
static int draw_name(const char *n) {
	static const char *const w[] = {"mbx", "MBX", "Framebuffer", "_IOService", "_gl", "_egl", "RenderServer", "RenderOGL", "RenderBitmap", "RenderUpdate", "RenderContext", "Display", "display",
	                                "erver", "oftware", "Swap", "swap", "_ogl", "_sw_", "enderer", NULL};
	int i;
	for (i = 0; w[i]; i++)
		if (strstr(n, w[i])) return 1;
	return 0;
}
static void W_names1(const char *path, int all) {
	char q[1100];
	unsigned char h[8192], *sy = NULL;
	char *str = NULL;
	uint32_t i, at = 28, nc, so = 0, sn = 0, to = 0, ts = 0;
	unsigned n[2] = {0, 0};
	int fd = -1, u, room = 300;
	ssize_t hn;
	snprintf(q, sizeof q, "%s", path);
	if ((fd = open(q, O_RDONLY)) < 0) return;
	if ((hn = pread(fd, h, sizeof h, 0)) < 28 || le32(h) != 0xfeedfaceu) goto out;
	for (nc = (uint32_t)le32(h + 16), i = 0; i < nc && at + 24 <= (uint32_t)hn; i++) {
		uint32_t l = (uint32_t)le32(h + at + 4);
		if (le32(h + at) == 2) so = (uint32_t)le32(h + at + 8), sn = (uint32_t)le32(h + at + 12), to = (uint32_t)le32(h + at + 16), ts = (uint32_t)le32(h + at + 20);
		if (l < 8 || l > sizeof h) break;
		at += l;
	}
	if (!sn || sn > 100000 || !ts || ts > (4u << 20) || !(sy = malloc(sn * 12)) || !(str = malloc(ts + 1))) goto out;
	if (pread(fd, sy, sn * 12, (off_t)so) != (ssize_t)(sn * 12) || pread(fd, str, ts, (off_t)to) != (ssize_t)ts) goto out;
	str[ts] = 0;
	WF("\n-- %s --\n", strrchr(path, '/') + 1);
	for (u = 0; u < 2; u++) {
		WF(u ? "\nasks for:" : "gives:");
		for (i = 0; i < sn; i++) {
			const unsigned char *e = sy + 12 * i;
			uint32_t x = (uint32_t)le32(e);
			int und = (e[4] & 0x0e) == 0 || (e[4] & 0x0e) == 0x0c; /* (0.1.145: and those bound before) */
			if ((e[4] & 0xe0) || (!(e[4] & 1) && !all) || !x || x >= ts || und != u) continue;
			if (!draw_name(str + x)) continue;
			if (++n[u] <= (unsigned)room) WF(" %.60s", str + x);
		}
		WF(n[u] > (unsigned)room ? " ... (%u)" : " (%u)", n[u]);
	}
	WF("\n");
out:
	free(sy), free(str);
	close(fd);
}
static void W_draw1(void) {
	static const char *const d[] = {"/System/Library/PrivateFrameworks", "/System/Library/Frameworks", NULL};
	static const char *const in[] = {"LayerKit", "UIKit", NULL};
	char root[900], q[1100];
	int i, k;
#ifdef TEST
	snprintf(root, sizeof root, "%s/ios1", inst_var ? inst_var : "");
#else
	snprintf(root, sizeof root, "/private/var/ios1");
#endif
	if (access(root, F_OK)) return;
	WF("\n== iOS 1: how it draws (names only, 0.1.145) ==\n");
	for (i = 0; in[i]; i++)
		for (k = 0; d[k]; k++) {
			snprintf(q, sizeof q, "%s%s/%s.framework/%s", root, d[k], in[i], in[i]);
			W_names1(q, !i);
		}
	snprintf(q, sizeof q, "%s/System/Library/CoreServices/SpringBoard.app/SpringBoard", root);
	W_names1(q, 0);
}
static void W_ios1(void) { /* (0.1.135) */
	static char b[24001];
	char q[1100];
	int fd;
#ifdef TEST
	snprintf(q, sizeof q, "%s/ios1%s", inst_var ? inst_var : "", SB1_NOTES);
#else
	snprintf(q, sizeof q, "/private/var/ios1%s", SB1_NOTES);
#endif
	if (read_file(showlog, b, sizeof b) >= 0 && b[0]) { /* (0.1.146) */
		WF("\n== iOS 1's screen: what iOS 4's side did, last start (0.1.146) ==\n");
		WA(b, strlen(b));
	}
	if ((fd = open(q, O_RDONLY)) >= 0) { /* (the first part: how it started; then the end) */
		static char nb[70001]; /* (0.1.181: whole, it was 13000 + 5000; without the lists of names that never change) */
		ssize_t n = 0, r;
		char *l, *e, *o = nb;
		size_t len;
		while (n < (ssize_t)sizeof nb - 1 && (r = read(fd, nb + n, sizeof nb - 1 - (size_t)n)) > 0) n += r;
		close(fd);
		nb[n] = 0;
		for (l = nb; *l; l = e) {
			static const char *const known[] = {"asks for: ", "names: LK", "names: UI", "names: SBUIController", "names: SpringBoard", NULL};
			int k;
			e = strchr(l, '\n'), e = e ? e + 1 : l + strlen(l);
			for (k = 0; known[k] && strncmp(l, known[k], strlen(known[k])); k++) ;
			if (!known[k]) memmove(o, l, (size_t)(e - l)), o += e - l;
		}
		*o = 0, len = (size_t)(o - nb);
		WF("\n== iOS 1's screen: what its drawing helper saw, last start (0.1.146) ==\n");
		if (len <= 34000) WA(nb, len);
		else {
			WA(nb, 9000);
			WF("\n(... %lu bytes left out ...)\n", (unsigned long)(len - 34000));
			WA(nb + len - 25000, 25000);
		}
	}
	if (ios1_notes(b, 6000) > 0) {
		WF("\n== iOS 1: what our helper saw there, last (0.1.143) ==\n");
		WA(b, strlen(b));
	}
	{ /* (0.1.141; 0.1.181: a long one: its start and its end, where it stood still) */
		static char g[90001];
		size_t n = read_file(ios1go, g, sizeof g) >= 0 ? strlen(g) : 0;
		if (n) WF("\n== iOS 1 tests: its last start (go1) ==\n");
		if (n <= 24000) WA(g, n);
		else {
			WA(g, 4000);
			WF("\n(... %lu bytes left out ...)\n", (unsigned long)(n - 24000));
			WA(g + n - 20000, 20000);
		}
	}
	if (read_file(ios1test, b, sizeof b) >= 0 && b[0]) {
		WF("\n== iOS 1 tests (its last install or test) ==\n");
		WA(b, strlen(b));
	}
	W_draw1();
}
static void W_stuck(void) {
	static mimg_t app[3];
	int done[24] = {0}, i, k, best;
	WF("\n== apps that got stuck or stopped, with names (0.1.132) ==\n");
	for (k = 0; k < 3; k++) { /* the newest 3 */
		for (i = 0, best = -1; i < nprogs; i++)
			if (!done[i] && strcmp(progs[i].name, "SpringBoard") && strcmp(progs[i].name, "mediaserverd") &&
			    (best < 0 || progs[i].tn > progs[best].tn))
				best = i;
		if (best < 0) break;
		done[best] = 1;
		W_stuck1(progs[best].name, progs[best].newest, &app[k]);
	}
	if (!k) WF("(none)\n");
}

static void W_stacks(void) {
	static char buf[1 << 20];
	static struct {
		uint32_t h, v[64];
		int n, times;
		char why[300];
	} st[6];
	char p[1100], why[300] = "", nb[400], clean[400];
	int nst = 0, i, j, more = 0, sb = -1;
	char *s;
	WF("\n== SpringBoard's crashes, with names (from SpringBoard and iOS 3's libraries on #5) ==\n");
	if (in3(p, sizeof p, SB_DIR "/SpringBoard") || img_open(&sb_img, p, "SpringBoard")) WF("(can't read SpringBoard)\n");
	if (in3(p, sizeof p, "/usr/lib/dyld") || img_open(&dyld_img, p, "dyld")) WF("(can't read dyld)\n");
	if (cache3()) WF("(can't read iOS 3's libraries)\n");
	if (!in3(p, sizeof p, "/private/var/log/syslog") && read_since(p, syslog_from(), buf, sizeof buf) >= 0)
		for (s = buf; *s;) { /* the exceptions' stacks, each once (0.1.31: the last start's) */
			char *nl = strchr(s, '\n'), *k;
			if (nl) *nl = 0;
			if (!strstr(s, "SpringBoard[")) {
			} else if ((k = strstr(s, "uncaught exception"))) snprintf(why, sizeof why, "%s", k);
			else if ((k = strstr(s, "Stack: ("))) {
				uint32_t v[64], h = 2166136261u;
				int n = stack_nums(k + 8, v, 64);
				while (!strchr(k, ')') && nl && (nl[1] == ' ' || nl[1] == '\t' || nl[1] == ')')) { /* one number a line */
					char *n2 = strchr(nl + 1, '\n');
					if (n2) *n2 = 0;
					k = nl + 1, nl = n2;
					n += stack_nums(k, v + n, 64 - n);
				}
				for (j = 0; j < n; j++) h = (h ^ v[j]) * 16777619u;
				for (j = 0; j < nst && st[j].h != h; j++)
					;
				if (j < nst) st[j].times++;
				else if (n && nst < 6) {
					st[nst].h = h, st[nst].n = n, st[nst].times = 1;
					memcpy(st[nst].v, v, (size_t)n * sizeof v[0]);
					snprintf(st[nst++].why, sizeof st[0].why, "%s", why);
				} else if (n)
					more++;
			}
			if (!nl) break;
			s = nl + 1;
		}
	for (i = 0; i < nst; i++) {
		scrub(st[i].why, strlen(st[i].why), clean, sizeof clean);
		WF("\n-- %s (x%d) --\n", clean[0] ? clean : "an exception", st[i].times);
		for (j = 0; j < st[i].n; j++) {
			addr_name(st[i].v[j], 1, nb, sizeof nb);
			WF("%2d %s\n", j, nb);
		}
	}
	if (more) WF("(and %d more stacks)\n", more);
	scan_sys_crash();
	if (sysc.n) { /* (0.1.31) */
		WF("\n-- the newest of its %d crash%s in iOS 3's syslog (the last start): the thread that crashed --\n", sysc.n,
		   sysc.n == 1 ? "" : "es");
		for (i = 0; i < 3; i++)
			if (sysc.why[i][0]) {
				scrub(sysc.why[i], strlen(sysc.why[i]), clean, sizeof clean);
				WF("%s\n", clean);
			}
		for (j = 0; j < sysc.nfr; j++) {
			addr_name(sysc.addr[j], j > 0, nb, sizeof nb);
			scrub(sysc.fr[j], strlen(sysc.fr[j]), clean, sizeof clean);
			WF("%2d %s (%s)\n", j, nb, clean);
		}
	}
	for (i = 0; i < nprogs; i++)
		if (!strcmp(progs[i].name, "SpringBoard")) sb = i;
	if (sb >= 0) {
		W_named("-- the newest crash log: the thread that crashed --", progs[sb].newest);
		if (progs[sb].first[0] && strcmp(progs[sb].first, progs[sb].newest))
			W_named("-- the first crash log since the last start --", progs[sb].first);
	}
	if (!nst && sb < 0 && !sysc.n) WF("(no stacks)\n");
}

/* the SpringBoard helper's notes (OUT3's "SB <s>: ..." lines): each once, in the order they first came, with
 * the second it first came and how many times it came (each SpringBoard writes a note once: xN = N of them) */
/* the helper's notes, by program: SpringBoard's (SB), mediaserverd's (MS), another's (H?), each line once (s: when
 * first; xN: N times); where calls came from ("from 0x...") named: iOS 3's libraries, the program's own code */
static mimg_t ms_img;
static const struct {
	char tag[3];
	const char *title, *prog;
	mimg_t *img;
} hl[4] = {{"SB", "SpringBoard", SB_DIR "/SpringBoard", &sb_img},
           {"MS", "mediaserverd", "/usr/sbin/mediaserverd", &ms_img},
           {"H?", "other programs", NULL, NULL},
           {"CD", "configd (Wi-Fi, 0.1.131)", NULL, NULL}};

/* the return addresses after " from " in a note (at most max): how many; *tl: the length of the text before them */
static int hl_frames(const char *s, size_t *tl, uint32_t *a, int max) {
	const char *f = strstr(s, " from 0x");
	int n = 0;
	*tl = strlen(s);
	if (!f || !hexc((unsigned char)f[8])) return 0;
	*tl = (size_t)(f - s);
	for (f += 6; n < max;) {
		char *e;
		unsigned long v = strtoul(f, &e, 16);
		if (e == f) break;
		a[n++] = (uint32_t)v;
		for (f = e; *f == ' '; f++)
			;
		if (strncmp(f, "0x", 2) || !hexc((unsigned char)f[2])) break;
	}
	return n;
}

/* a caller named ("QuartzCore CA::WindowServer::Server::foo() + 36"; its number if it has no name), shown on its
 * own: if it had anything scrub() hides, only it is hidden */
static void frame_name(uint32_t a, char *out, size_t cap) {
	char nb[400];
	const char *t;
	addr_name(a, 1, nb, sizeof nb);
	t = strlen(nb) > 11 && strcmp(nb + 11, "?") ? nb + 11 : nb;
	scrub(t, strlen(t), out, cap);
}

static void W_helper(void) {
	static char buf[2 << 20];
	static uline_t ul[4000];
	static long first[4000];
	static uniq_t q;
	static uint32_t kinds[512]; /* the notes shown with all their callers: one of each kind (its text), and services */
	char p[1100], clean[1400], line[1500], named[1200], fn[400];
	unsigned i, n, k;
	int g, any = 0, nf, j, nkinds = 0;
	uint32_t fa[12];
	size_t tl, l;
	char *s;
	memset(kinds, 0, sizeof kinds);
	WF("\n== the helper's notes, by program (s: when first; xN: N times; ^: who called, deeper) ==\n");
	if (in3(p, sizeof p, OUT3) || read_file(p, buf, sizeof buf) < 0) {
		WF("(none)\n");
		return;
	}
	uniq_init(&q, ul, 4000);
	q.exact = 1;
	for (s = buf; *s;) {
		char *nl = strchr(s, '\n'), *c;
		int u;
		long t;
		if (nl) *nl = 0;
		for (g = 0; g < 4 && (strncmp(s, hl[g].tag, 2) || s[2] != ' '); g++)
			;
		if (g < 3 && (c = strstr(s, ": ")) && strncmp(c + 2, "gpu ", 4)) { /* (gpu notes: the graphics chip's section) */
			t = atol(s + 3);
			c[0] = hl[g].tag[0], c[1] = hl[g].tag[1]; /* the tag, then the text: each program's lines apart */
			if ((u = uniq_add(&q, c)) >= 0 && ul[u].n == 1) first[u] = t;
		}
		if (!nl) break;
		s = nl + 1;
	}
	(void)cache3();
	for (g = 0; g < 3; g++) {
		for (n = 0, i = 0; i < q.n; i++) n += !strncmp(ul[i].s, hl[g].tag, 2);
		if (!n) continue;
		any = 1;
		WF("-- %s --\n", hl[g].title);
		prog_img = hl[g].img;
		if (prog_img && !prog_img->ok && !in3(p, sizeof p, hl[g].prog) && img_open(prog_img, p, hl[g].title)) prog_img->ok = 0;
		for (k = 0, i = 0; i < q.n; i++) {
			if (strncmp(ul[i].s, hl[g].tag, 2)) continue;
			if (++k > 400 && n > 600 && k <= n - 200) {
				if (k == 401) WF("... (%u left out) ...\n", n - 600);
				continue;
			}
			nf = hl_frames(ul[i].s + 2, &tl, fa, 12);
			snprintf(named, sizeof named, "%.*s", (int)(tl < 1000 ? tl : 1000), ul[i].s + 2);
			l = scrub(named, strlen(named), clean, sizeof clean);
			for (j = 0; j < nf && j < 3 && l + 8 < sizeof clean; j++) {
				frame_name(fa[j], fn, sizeof fn);
				l += (size_t)snprintf(clean + l, sizeof clean - l, "%s %s", j ? ";" : " from", fn);
				if (l >= sizeof clean) l = sizeof clean - 1;
			}
			counted(line, sizeof line, ul[i].n, clean);
			WF("%4ld %s\n", first[i], line);
			if (nf > 3) { /* the deeper callers: for a service that isn't there, and the first note of each kind */
				uint32_t h = 2166136261u, x;
				for (j = 0; j < (int)tl + 2; j++) h = (h ^ (unsigned char)ul[i].s[j]) * 16777619u;
				if (!h) h = 1;
				for (x = h & 511; kinds[x] && kinds[x] != h; x = (x + 1) & 511)
					;
				if (!strncmp(named, "service ", 8) || (!kinds[x] && nkinds < 400)) {
					if (!kinds[x]) kinds[x] = h, nkinds++;
					for (j = 3; j < nf; j++) {
						frame_name(fa[j], fn, sizeof fn);
						WF("       ^ %s\n", fn);
					}
				}
			}
		}
	}
	prog_img = &sb_img;
	if (!any) WF("(none: the helper wasn't in SpringBoard or mediaserverd)\n");
}

/* plan B for the screen, if the helper can't see IOKit's messages: the names in iOS 3's screen and graphics
 * libraries that look like the kernel's parts (the strings in their __TEXT,__cstring), which they may ask for. To
 * compare with the kernel's parts (above) and with the helper's notes. Read only, from #5 */
static const char *const nm_libs[] = {"IOMobileFramebuffer", "CoreSurface", "IOSurface", "QuartzCore", "GraphicsServices",
                                      "OpenGLES", NULL};
static const char *const nm_words[] = {"clcd", "framebuffer", "surface", "purple", "iomfb", "rgbout", "tvout", "sgx",
                                       "backlight", "displaypipe", "h264", "scaler", "lcd", NULL};
static uint32_t nm_seen[4096]; /* each name once in the whole list (at most 3000 of them) */
static int nm_n;
static size_t nm_start;        /* where the list starts in the text */

static int nm_al(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

/* with a screen word in it (any case) */
static int nm_word(const char *s, size_t n) {
	size_t i, k, w;
	int j;
	for (j = 0; nm_words[j]; j++)
		for (w = strlen(nm_words[j]), i = 0; i + w <= n; i++) {
			for (k = 0; k < w && (s[i + k] | 0x20) == nm_words[j][k]; k++)
				;
			if (k == w) return 1;
		}
	return 0;
}

/* a name: like a class (IO..., Apple... or IMG..., then a capital or a digit; letters, digits and _), or like a
 * part's name in the kernel's list ("clcd": small letters, digits, - and _, with a screen word) */
static int nm_name(const char *s, size_t n) {
	size_t i, p = !strncmp(s, "IO", 2) ? 2 : !strncmp(s, "Apple", 5) ? 5 : !strncmp(s, "IMG", 3) ? 3 : 0;
	if (n >= 5 && n <= 40 && !strncmp(s, "CA_", 3)) { /* an environment variable's name (the graphics code's) */
		for (i = 3; i < n && ((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_'); i++)
			;
		if (i == n) return 1;
	}
	if (p && n >= p + 2 && n <= 63 && ((s[p] >= 'A' && s[p] <= 'Z') || (s[p] >= '0' && s[p] <= '9'))) {
		for (i = 0; i < n && nm_al(s[i]); i++)
			;
		if (i == n) return 1;
	}
	if (n < 3 || n > 24 || !nm_word(s, n)) return 0;
	for (i = 0; i < n && ((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-' || s[i] == '_'); i++)
		;
	return i == n;
}

/* 1 the first time; 0 if it's been shown, or if it has anything scrub() would hide or mask */
static int nm_new(const char *s, size_t n) {
	char c[300];
	uint32_t h = 2166136261u;
	size_t i;
	if (nm_n >= 3000 || n >= sizeof c || scrub(s, n, c, sizeof c) != n || memcmp(c, s, n)) return 0;
	for (i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u;
	if (!h) h = 1;
	for (i = h & 4095; nm_seen[i]; i = (i + 1) & 4095)
		if (nm_seen[i] == h) return 0;
	nm_seen[i] = h;
	nm_n++;
	return 1;
}

/* one library's names (on lines of up to 100 letters), then its messages with a screen word in them */
static void nm_scan(const char *title, mimg_t *m) {
	static char buf[1 << 20];
	char line[200];
	size_t l = 0, n = m->cstr_n, k;
	long long o;
	int names = 0, msgs = 0, more = 0;
	char *s, *e;
	if (wl - nm_start > 12000) return; /* enough (the reader copies it by hand) */
	if (!m->cstr_a || !n || (o = a2off(m, m->cstr_a)) < 0) {
		WF("-- %s: no strings --\n", title);
		return;
	}
	if (n > sizeof buf - 1) n = sizeof buf - 1;
	if (rdat(m->fd, o, buf, n)) {
		WF("-- %s: can't read its strings --\n", title);
		return;
	}
	buf[n] = 0;
	WF("-- %s --\n", title);
	for (s = buf; s < buf + n; s = e + 1) {
		e = s + strlen(s);
		k = (size_t)(e - s);
		if (!nm_name(s, k)) continue;
		if (names >= 60) {
			more++;
			continue;
		}
		if (!nm_new(s, k)) continue;
		names++;
		if (l && l + k + 1 > 100) {
			WF("%.*s\n", (int)l, line);
			l = 0;
		}
		if (l) line[l++] = ' ';
		memcpy(line + l, s, k);
		l += k;
	}
	if (l) WF("%.*s\n", (int)l, line);
	for (s = buf; s < buf + n; s = e + 1) {
		e = s + strlen(s);
		k = (size_t)(e - s);
		if (k < 8 || !memchr(s, ' ', k) || !nm_word(s, k) || nm_name(s, k)) continue;
		if (k > 100) k = 100;
		if (msgs >= 12) {
			more++;
			continue;
		}
		if (!nm_new(s, k)) continue;
		msgs++;
		memcpy(line, s, k); /* one line: tabs, newlines ... as spaces */
		for (l = 0; l < k; l++)
			if ((unsigned char)line[l] < 32 || (unsigned char)line[l] > 126) line[l] = ' ';
		while (k && line[k - 1] == ' ') k--;
		WF("  \"%.*s\"\n", (int)k, line);
	}
	if (!names && !msgs) WF("(none)\n");
	if (more) WF("(and %d more)\n", more);
}

static void W_names(void) {
	char p[1100], path[300], t[100];
	int i, j, found[8], nb = 0;
	mimg_t m;
	DIR *d;
	struct dirent *de;
	nm_start = wl;
	nm_n = 0;
	memset(nm_seen, 0, sizeof nm_seen);
	WF("\n== plan B: names in iOS 3's screen libraries that look like the kernel's parts (from #5) ==\n");
	for (j = 0; nm_libs[j]; j++) found[j] = -1;
	if (cache3()) WF("(can't read iOS 3's libraries)\n");
	else
		for (i = 0; i < ncimg; i++) {
			const char *b;
			if (rdstr_off(cache_fd, cimg[i].path, path, sizeof path)) continue;
			b = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
			for (j = 0; nm_libs[j]; j++)
				if (found[j] < 0 && !strcmp(b, nm_libs[j])) found[j] = i;
		}
	for (j = 0; nm_libs[j]; j++) {
		if (found[j] < 0) {
			if (!cache3()) WF("-- %s: not in iOS 3 --\n", nm_libs[j]);
			continue;
		}
		memset(&m, 0, sizeof m);
		m.fd = cache_fd, m.in_cache = 1;
		if ((m.hdr = a2off(&m, (uint32_t)cimg[found[j]].a)) < 0 || mach_parse(&m)) WF("-- %s: can't read it --\n", nm_libs[j]);
		else nm_scan(nm_libs[j], &m);
	}
	/* SpringBoard (read for its crashes), and the drivers' parts in /System/Library/Extensions (not in the cache) */
	if (sb_img.ok) nm_scan("SpringBoard", &sb_img);
	if (!in3(p, sizeof p, "/System/Library/Extensions") && (d = opendir(p))) {
		while ((de = readdir(d)) && nb < 4) {
			size_t l = strlen(de->d_name);
			char f[1400];
			if (l < 8 || l > 90 || strcmp(de->d_name + l - 7, ".bundle")) continue;
			snprintf(f, sizeof f, "%s/%s/%.*s", p, de->d_name, (int)(l - 7), de->d_name);
			snprintf(t, sizeof t, "%.*s (in Extensions)", (int)(l - 7), de->d_name);
			if (!img_parse(&m, f, t)) {
				nb++;
				nm_scan(t, &m);
			}
			rd_close(m.fd);
		}
		closedir(d);
	}
	if (wl - nm_start > 12000) WF("(cut: enough for now)\n");
}

/* ---------- 0.1.25: the window server's code, step by step (names only) ---------- */

/* A function's code is read (from #5, on this phone) for what it calls, the strings it uses and the Objective-C
 * messages it sends: names and words only, never the code itself. Thumb-2 (most of iOS 3's armv7 code) and ARM.
 * Followed: values put in registers by "ldr rX, [pc, #n]" (a word next to the code), movw/movt, adr and
 * "add rX, pc" (an address next to the code), and "ldr rX, [rY, #n]" with rY known (a pointer read: a selector, a
 * class, an import). A call forgets r0-r3, r9, r12 and lr; a jump or a return forgets all. Good enough for names */

enum { EV_CALL, EV_ADDR, EV_LOAD };
typedef struct {
	uint32_t site, a, via; /* where; a call's target (bit 0: Thumb; 0: not known), or the address made or read from;
	                          for a call through a register: where the register was read from (0: not read) */
	uint32_t from[3];      /* at a call: where r0, r1 and r2 were read from (0: not read) */
	uint32_t fn;           /* where the function it's in starts (its push with lr), 0 if that wasn't seen */
	unsigned char kind;
} ev_t;
typedef struct {
	uint32_t v[16], from[16]; /* a register's value, and where it was read from (0: made, not read) */
	uint32_t known;           /* bit r: v[r] is known */
} regs_t;

#define SCAN_MAX (256u << 10) /* code read at once, at most */
static unsigned char scan_code[SCAN_MAX];
static uint32_t lit_bits[SCAN_MAX / 128 + 2]; /* bit k: the word at scan_base + 4k is data next to the code */
static uint32_t scan_base;
static ev_t *evs;
static int nev, cev;

static uint32_t U16(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

static void ev_add(int kind, uint32_t site, uint32_t a, uint32_t via, const regs_t *r, uint32_t fn) {
	ev_t *e;
	int i;
	if (nev == cev) {
		int nc = cev ? cev << 1 : 4096;
		ev_t *n;
		if (nc > (1 << 18) || !(n = realloc(evs, (size_t)nc * sizeof *n))) return;
		evs = n, cev = nc;
	}
	e = &evs[nev++];
	e->kind = (unsigned char)kind, e->site = site, e->a = a, e->via = via, e->fn = fn;
	for (i = 0; i < 3; i++) e->from[i] = r && (r->known >> i & 1) ? r->from[i] : 0;
}

static int rk(const regs_t *r, uint32_t x) { return x < 15 && (r->known >> x & 1); }
static void rset(regs_t *r, uint32_t x, uint32_t v, uint32_t from) {
	if (x < 15) r->v[x] = v, r->from[x] = from, r->known |= 1u << x;
}
static void rkill(regs_t *r, uint32_t x) {
	if (x < 15) r->known &= ~(1u << x);
}
static void rcall(regs_t *r) { r->known &= ~0x520fu; } /* r0-r3, r9, r12, lr */
static void rnone(regs_t *r) { r->known = 0; }

static void lit_mark(uint32_t a, uint32_t n) {
	uint32_t k = a - scan_base;
	if (a >= scan_base && k < n + 4 && !(k & 3)) lit_bits[k >> 7] |= 1u << (k >> 2 & 31);
}
static int lit_is(uint32_t pc) {
	uint32_t k = pc - scan_base;
	return !(k & 3) && k < SCAN_MAX + 4 && (lit_bits[k >> 7] >> (k >> 2 & 31) & 1);
}

/* "ldr rt, [rs, #imm]": with rs known, a pointer read */
static void rload(const mimg_t *m, regs_t *r, uint32_t pc, uint32_t t, uint32_t s, uint32_t imm, int neg, uint32_t fn) {
	uint32_t a, v;
	if (!rk(r, s)) {
		if (t == 15) rnone(r);
		else rkill(r, t);
		return;
	}
	a = neg ? r->v[s] - imm : r->v[s] + imm;
	ev_add(EV_LOAD, pc, a, 0, NULL, fn);
	if (t == 15) rnone(r);
	else if (!rd32(m, a, &v)) rset(r, t, v, a);
	else rkill(r, t);
}

static uint32_t t_imm(uint32_t h1, uint32_t h2) { /* Thumb-2's 12-bit immediate, expanded */
	uint32_t i = (h1 >> 10 & 1) << 11 | (h2 >> 12 & 7) << 8 | (h2 & 0xff), b = i & 0xff, rot = i >> 7;
	if (!(i >> 10)) {
		switch (i >> 8 & 3) {
		case 0: return b;
		case 1: return b << 16 | b;
		case 2: return b << 24 | b << 8;
		default: return b * 0x01010101u;
		}
	}
	b = 0x80 | (i & 0x7f);
	return b >> rot | b << (32 - rot);
}
static uint32_t t_imm16(uint32_t h1, uint32_t h2) { return (h1 & 15) << 12 | (h1 >> 10 & 1) << 11 | (h2 >> 12 & 7) << 8 | (h2 & 0xff); }

/* a 16-bit Thumb instruction */
static void t16(const mimg_t *m, regs_t *r, uint32_t pc, uint32_t h, uint32_t n, uint32_t *fn) {
	uint32_t d = (h & 7) | (h >> 4 & 8), s = h >> 3 & 15, a, v, k;
	if ((h & 0xf800) == 0x4800) { /* ldr rt, [pc, #imm]: a word next to the code */
		a = ((pc + 4) & ~3u) + ((h & 0xff) << 2);
		lit_mark(a, n);
		if (!rd32(m, a, &v)) rset(r, h >> 8 & 7, v, 0);
		else rkill(r, h >> 8 & 7);
	} else if ((h & 0xff00) == 0x4400) { /* add rd, rm */
		if (s == 15 && rk(r, d)) { /* add rd, pc: an address next to the code */
			a = r->v[d] + pc + 4;
			rset(r, d, a, 0);
			ev_add(EV_ADDR, pc, a, 0, NULL, *fn);
		} else if (d == 15) rnone(r);
		else if (rk(r, d) && rk(r, s)) rset(r, d, r->v[d] + r->v[s], 0);
		else rkill(r, d);
	} else if ((h & 0xff00) == 0x4600) { /* mov rd, rm */
		if (d == 15) rnone(r);
		else if (s == 15) rset(r, d, pc + 4, 0);
		else if (rk(r, s)) rset(r, d, r->v[s], r->from[s]);
		else rkill(r, d);
	} else if ((h & 0xff80) == 0x4780) { /* blx rm */
		ev_add(EV_CALL, pc, rk(r, s) ? r->v[s] : 0, rk(r, s) ? r->from[s] : 0, r, *fn);
		rcall(r);
	} else if ((h & 0xff80) == 0x4700) { /* bx rm: a return, or a jump into another function */
		if (s != 14 && rk(r, s)) ev_add(EV_CALL, pc, r->v[s], r->from[s], r, *fn);
		rnone(r);
	} else if ((h & 0xf800) == 0x6800) rload(m, r, pc, h & 7, h >> 3 & 7, (h >> 6 & 31) << 2, 0, *fn); /* ldr rt, [rn, #imm] */
	else if ((h & 0xf800) == 0xa000) { /* adr */
		a = ((pc + 4) & ~3u) + ((h & 0xff) << 2);
		rset(r, h >> 8 & 7, a, 0);
		ev_add(EV_ADDR, pc, a, 0, NULL, *fn);
	} else if ((h & 0xf800) == 0x2000) rset(r, h >> 8 & 7, h & 0xff, 0); /* movs rd, #imm */
	else if ((h & 0xf000) == 0x3000) { /* adds, subs rd, #imm */
		k = h >> 8 & 7;
		if (rk(r, k)) rset(r, k, h & 0x800 ? r->v[k] - (h & 0xff) : r->v[k] + (h & 0xff), 0);
		else rkill(r, k);
	} else if ((h & 0xf800) == 0x2800) { /* cmp */
	} else if ((h & 0xfc00) == 0x1c00) { /* adds, subs rd, rn, #imm */
		k = h >> 3 & 7;
		if (rk(r, k)) rset(r, h & 7, h & 0x200 ? r->v[k] - (h >> 6 & 7) : r->v[k] + (h >> 6 & 7), (h >> 6 & 7) ? 0 : r->from[k]);
		else rkill(r, h & 7);
	} else if ((h & 0xffc0) == 0) { /* movs rd, rm */
		k = h >> 3 & 7;
		if (rk(r, k)) rset(r, h & 7, r->v[k], r->from[k]);
		else rkill(r, h & 7);
	} else if ((h & 0xe000) == 0) rkill(r, h & 7); /* shifts; adds, subs of registers */
	else if ((h & 0xfc00) == 0x4000) { /* and, eor ... (not tst, cmp, cmn) */
		k = h >> 6 & 15;
		if (k != 8 && k != 10 && k != 11) rkill(r, h & 7);
	} else if ((h & 0xf000) == 0x5000) { /* loads and stores, register offset */
		if ((h >> 9 & 7) >= 3) rkill(r, h & 7);
	} else if ((h & 0xf800) == 0x7800 || (h & 0xf800) == 0x8800) rkill(r, h & 7); /* ldrb, ldrh */
	else if ((h & 0xf800) == 0x9800 || (h & 0xf800) == 0xa800) rkill(r, h >> 8 & 7); /* ldr from the stack; add rd, sp */
	else if ((h & 0xfe00) == 0xb400) { /* push: with lr, a function starts */
		if (h & 0x100) *fn = pc;
	} else if ((h & 0xfe00) == 0xbc00) { /* pop: with pc, a return */
		for (k = 0; k < 8; k++)
			if (h >> k & 1) rkill(r, k);
		if (h & 0x100) rnone(r);
	} else if ((h & 0xff00) == 0xb200 || (h & 0xff00) == 0xba00) rkill(r, h & 7); /* sxth ..., rev ... */
	else if ((h & 0xf800) == 0xc800) { /* ldm */
		for (k = 0; k < 8; k++)
			if (h >> k & 1) rkill(r, k);
		rkill(r, h >> 8 & 7);
	} else if ((h & 0xf800) == 0xe000) rnone(r); /* b: a jump */
}

/* a 32-bit Thumb instruction */
static void t32(const mimg_t *m, regs_t *r, uint32_t pc, uint32_t h1, uint32_t h2, uint32_t lo, uint32_t n, uint32_t *fn) {
	uint32_t d = h2 >> 8 & 15, t = h2 >> 12, s = h1 & 15, a, v, k;
	if ((h1 & 0xf800) == 0xf000 && (h2 & 0x8000)) { /* branches */
		uint32_t S = h1 >> 10 & 1,
		         off = (S ? 0xff000000u : 0) | (uint32_t)!((h2 >> 13 & 1) ^ S) << 23 | (uint32_t)!((h2 >> 11 & 1) ^ S) << 22 |
		               (h1 & 0x3ff) << 12;
		if ((h2 & 0xd000) == 0xd000) { /* bl */
			ev_add(EV_CALL, pc, (pc + 4 + off + ((h2 & 0x7ff) << 1)) | 1, 0, r, *fn);
			rcall(r);
		} else if ((h2 & 0xd000) == 0xc000) { /* blx: into ARM code */
			ev_add(EV_CALL, pc, ((pc + 4) & ~3u) + off + ((h2 & 0x7fe) << 1), 0, r, *fn);
			rcall(r);
		} else if ((h2 & 0xd000) == 0x9000) { /* b.w: a jump; out of the function, a call that doesn't come back */
			a = pc + 4 + off + ((h2 & 0x7ff) << 1);
			if (a < lo || a - lo >= n) ev_add(EV_CALL, pc, a | 1, 0, r, *fn);
			rnone(r);
		}
		return;
	}
	if ((h1 & 0xfbf0) == 0xf240 && !(h2 & 0x8000)) rset(r, d, t_imm16(h1, h2), 0); /* movw */
	else if ((h1 & 0xfbf0) == 0xf2c0 && !(h2 & 0x8000)) { /* movt */
		if (rk(r, d)) rset(r, d, (r->v[d] & 0xffff) | t_imm16(h1, h2) << 16, 0);
		else rkill(r, d);
	} else if (((h1 & 0xfbf0) == 0xf200 || (h1 & 0xfbf0) == 0xf2a0) && !(h2 & 0x8000)) { /* addw, subw */
		k = (h1 >> 10 & 1) << 11 | (h2 >> 12 & 7) << 8 | (h2 & 0xff);
		if (s == 15) { /* adr.w */
			a = h1 & 0x80 ? ((pc + 4) & ~3u) - k : ((pc + 4) & ~3u) + k;
			rset(r, d, a, 0);
			ev_add(EV_ADDR, pc, a, 0, NULL, *fn);
		} else if (rk(r, s)) rset(r, d, h1 & 0x80 ? r->v[s] - k : r->v[s] + k, 0);
		else rkill(r, d);
	} else if (((h1 & 0xfbe0) == 0xf100 || (h1 & 0xfbe0) == 0xf1a0) && !(h2 & 0x8000)) { /* add.w, sub.w #imm */
		k = t_imm(h1, h2);
		if (d == 15) { /* cmn, cmp */
		} else if (rk(r, s)) rset(r, d, (h1 & 0xfbe0) == 0xf1a0 ? r->v[s] - k : r->v[s] + k, 0);
		else rkill(r, d);
	} else if ((h1 & 0xfbef) == 0xf04f && !(h2 & 0x8000)) rset(r, d, t_imm(h1, h2), 0); /* mov.w #imm */
	else if ((h1 & 0xfbef) == 0xf06f && !(h2 & 0x8000)) rset(r, d, ~t_imm(h1, h2), 0); /* mvn #imm */
	else if ((h1 & 0xffef) == 0xea4f && !(h2 & 0x70f0)) { /* mov.w rd, rm */
		if (rk(r, h2 & 15)) rset(r, d, r->v[h2 & 15], r->from[h2 & 15]);
		else rkill(r, d);
	} else if ((h1 & 0xff7f) == 0xf85f) { /* ldr.w rt, [pc, #imm]: a word next to the code */
		a = h1 & 0x80 ? ((pc + 4) & ~3u) + (h2 & 0xfff) : ((pc + 4) & ~3u) - (h2 & 0xfff);
		lit_mark(a, n);
		if (t == 15) rnone(r);
		else if (!rd32(m, a, &v)) rset(r, t, v, 0);
		else rkill(r, t);
	} else if ((h1 & 0xfff0) == 0xf8d0) rload(m, r, pc, t, s, h2 & 0xfff, 0, *fn); /* ldr.w rt, [rn, #imm] */
	else if ((h1 & 0xfff0) == 0xf850 && (h2 & 0xf00) == 0xc00) rload(m, r, pc, t, s, h2 & 0xff, 1, *fn); /* ldr rt, [rn, #-imm] */
	else if (h1 == 0xe92d) { /* push.w: with lr, a function starts */
		if (h2 & 0x4000) *fn = pc;
	} else if ((h1 & 0xfe40) == 0xe800 && (h1 & 0x10)) { /* ldm, pop.w */
		for (k = 0; k < 15; k++)
			if (h2 >> k & 1) rkill(r, k);
		if (h2 & 0x8000) rnone(r);
		if (h1 & 0x20) rkill(r, s);
	} else if ((h1 & 0xfe40) == 0xe840 && (h1 & 0x10)) rkill(r, t), rkill(r, d); /* ldrd, ldrex */
	else if ((h1 & 0xfe00) == 0xf800) { /* other loads and stores */
		if (h1 & 0x10) {
			if (t == 15) rnone(r);
			else rkill(r, t);
		}
	} else if ((h1 & 0xef00) == 0xee00 && (h1 & 0x10) && (h2 & 0x10)) rkill(r, t); /* mrc, vmov rt, sN */
	else if ((h1 & 0xffe0) == 0xec40 && (h1 & 0x10)) rkill(r, t), rkill(r, d);    /* vmov rt, rt2, dN */
	else if ((h1 & 0xee00) != 0xec00) {                                            /* the rest: rd (rdlo too) */
		rkill(r, d);
		if ((h1 & 0xff80) == 0xfb80) rkill(r, t);
	}
}

static uint32_t a_imm(uint32_t w) { /* ARM's 12-bit immediate, expanded */
	uint32_t v = w & 0xff, rot = w >> 7 & 0x1e;
	return rot ? v >> rot | v << (32 - rot) : v;
}

/* ARM code */
static void scan_arm(const mimg_t *m, uint32_t lo, uint32_t n) {
	regs_t r;
	uint32_t off, fn = 0;
	memset(&r, 0, sizeof r);
	for (off = 0; off + 4 <= n; off += 4) {
		uint32_t pc = lo + off, w, c, d, s, a, v, k;
		if (lit_is(pc)) continue;
		w = U32(scan_code + off), c = w >> 28, d = w >> 12 & 15, s = w >> 16 & 15;
		if ((w & 0xfe000000u) == 0xfa000000u) { /* blx #imm: into Thumb code */
			ev_add(EV_CALL, pc, (pc + 8 + (uint32_t)((int32_t)(w << 8) >> 6) + (w >> 23 & 2)) | 1, 0, &r, fn);
			rcall(&r);
		} else if (c == 15) {
		} else if ((w & 0x0f000000u) == 0x0b000000u) { /* bl */
			ev_add(EV_CALL, pc, pc + 8 + (uint32_t)((int32_t)(w << 8) >> 6), 0, &r, fn);
			rcall(&r);
		} else if ((w & 0x0f000000u) == 0x0a000000u) { /* b */
			a = pc + 8 + (uint32_t)((int32_t)(w << 8) >> 6);
			if (c == 14) {
				if (a < lo || a - lo >= n) ev_add(EV_CALL, pc, a, 0, &r, fn);
				rnone(&r);
			}
		} else if ((w & 0x0ffffff0u) == 0x012fff30u) { /* blx rm */
			k = w & 15;
			ev_add(EV_CALL, pc, rk(&r, k) ? r.v[k] : 0, rk(&r, k) ? r.from[k] : 0, &r, fn);
			rcall(&r);
		} else if ((w & 0x0ffffff0u) == 0x012fff10u) { /* bx rm */
			k = w & 15;
			if (k != 14 && rk(&r, k)) ev_add(EV_CALL, pc, r.v[k], r.from[k], &r, fn);
			if (c == 14) rnone(&r);
		} else if ((w & 0x0f7f0000u) == 0x051f0000u) { /* ldr rd, [pc, #imm] */
			a = w & 0x800000 ? pc + 8 + (w & 0xfff) : pc + 8 - (w & 0xfff);
			lit_mark(a, n);
			if (d == 15) rnone(&r);
			else if (!rd32(m, a, &v)) rset(&r, d, v, 0);
			else rkill(&r, d);
		} else if ((w & 0x0f700000u) == 0x05100000u) rload(m, &r, pc, d, s, w & 0xfff, !(w & 0x800000), fn); /* ldr rd, [rn, #imm] */
		else if ((w & 0x0fe00ff0u) == 0x00800000u && (s == 15 || (w & 15) == 15)) { /* add rd, pc, rm */
			k = s == 15 ? w & 15 : s;
			if (rk(&r, k)) {
				a = pc + 8 + r.v[k];
				rset(&r, d, a, 0);
				ev_add(EV_ADDR, pc, a, 0, NULL, fn);
			} else rkill(&r, d);
		} else if ((w & 0x0fef0000u) == 0x028f0000u || (w & 0x0fef0000u) == 0x024f0000u) { /* adr */
			a = (w & 0x0fef0000u) == 0x028f0000u ? pc + 8 + a_imm(w) : pc + 8 - a_imm(w);
			rset(&r, d, a, 0);
			ev_add(EV_ADDR, pc, a, 0, NULL, fn);
		} else if ((w & 0x0ff00000u) == 0x03000000u) rset(&r, d, (w >> 4 & 0xf000) | (w & 0xfff), 0); /* movw */
		else if ((w & 0x0ff00000u) == 0x03400000u) { /* movt */
			if (rk(&r, d)) rset(&r, d, (r.v[d] & 0xffff) | ((w >> 4 & 0xf000) | (w & 0xfff)) << 16, 0);
			else rkill(&r, d);
		} else if ((w & 0x0fef0ff0u) == 0x01a00000u) { /* mov rd, rm */
			k = w & 15;
			if (d == 15) rnone(&r);
			else if (k == 15) rset(&r, d, pc + 8, 0);
			else if (rk(&r, k)) rset(&r, d, r.v[k], r.from[k]);
			else rkill(&r, d);
		} else if ((w & 0x0fff0000u) == 0x092d0000u) { /* push: with lr, a function starts */
			if (w & 0x4000) fn = pc;
		} else if ((w & 0x0e100000u) == 0x08100000u) { /* ldm, pop */
			for (k = 0; k < 15; k++)
				if (w >> k & 1) rkill(&r, k);
			if (w & 0x8000) rnone(&r);
		} else if ((w & 0x0c100000u) == 0x04100000u) { /* other loads */
			if (d == 15) rnone(&r);
			else rkill(&r, d);
		} else if ((w & 0x0e000090u) == 0x00000090u) rkill(&r, d), rkill(&r, s); /* multiplies, ldrh ... */
		else if ((w & 0x0c000000u) == 0) { /* data processing (not tst, teq, cmp, cmn) */
			k = w >> 21 & 15;
			if (!(k >= 8 && k <= 11 && (w & 0x100000))) {
				if (d == 15) rnone(&r);
				else rkill(&r, d);
			}
		} else if ((w & 0x0f100010u) == 0x0e100010u) rkill(&r, d); /* mrc */
	}
}

/* the events of m's code from lo (up to hi, SCAN_MAX at most), in evs (nev of them); -1 if it can't be read */
static int scan_range(const mimg_t *m, uint32_t lo, uint32_t hi, int arm) {
	uint32_t n = hi > lo ? hi - lo : 0, off = 0, fn = 0;
	long long o;
	regs_t r;
	nev = 0;
	if (n > SCAN_MAX) n = SCAN_MAX;
	if (n < 2 || (o = a2off(m, lo)) < 0 || rdat(m->fd, o, scan_code, n)) return -1;
	scan_base = lo & ~3u;
	memset(lit_bits, 0, ((n + 4) / 128 + 2) * sizeof lit_bits[0]);
	if (arm) {
		if (lo == scan_base) scan_arm(m, lo, n);
		return 0;
	}
	memset(&r, 0, sizeof r);
	while (off + 2 <= n) {
		uint32_t pc = lo + off, h1 = U16(scan_code + off);
		if (lit_is(pc)) {
			off += 4;
			continue;
		}
		if (h1 >= 0xe800) {
			if (off + 4 > n) break;
			t32(m, &r, pc, h1, U16(scan_code + off + 2), lo, n, &fn);
			off += 4;
		} else {
			t16(m, &r, pc, h1, n, &fn);
			off += 2;
		}
	}
	return 0;
}

/* ---- names ---- */

/* entry k of m's imports list: the name of what it imports; NULL if none */
static const char *imp_name(const mimg_t *m, uint32_t k, char *buf, size_t cap) {
	unsigned char b[4], e[12];
	long long base = m->in_cache ? 0 : m->slice;
	uint32_t si;
	if (k >= m->nisym || rdat(m->fd, base + m->isym_off + 4LL * k, b, 4)) return NULL;
	if ((si = U32(b)) >= m->nsyms || rdat(m->fd, base + m->symoff + 12LL * si, e, 12) || U32(e) >= m->strsize ||
	    rdstr_off(m->fd, base + m->stroff + U32(e), buf, cap))
		return NULL;
	return buf[0] == '_' && buf[1] ? buf + 1 : buf;
}

static const msect_t *in_sects(const msect_t *t, int n, uint32_t a) {
	int i;
	for (i = 0; i < n; i++)
		if (a >= t[i].a && a - t[i].a < t[i].n) return &t[i];
	return NULL;
}

/* what the import stub, or the import pointer, at a is for; NULL if a is neither */
static const char *imp_at(const mimg_t *m, uint32_t a, char *buf, size_t cap) {
	const msect_t *t;
	uint32_t off, k = 0;
	if ((t = in_sects(m->stubs, m->nstubs, a))) { /* (no division: iOS 4.1 may not have the helper for it) */
		for (off = a - t->a; off >= t->esz; off -= t->esz) k++;
		return imp_name(m, t->i1 + k, buf, cap);
	}
	if ((t = in_sects(m->ptrs, m->nptrs, a)) && !((a - t->a) & 3)) return imp_name(m, t->i1 + ((a - t->a) >> 2), buf, cap);
	return NULL;
}

/* the name that starts exactly at a (the last of them there: the symbol table's); NULL if none */
static const msym_t *sym_at(const mimg_t *m, uint32_t a) {
	int lo = 0, hi = m->ns - 1, best = -1;
	while (lo <= hi) {
		int mid = (lo + hi) >> 1;
		if (m->s[mid].a <= a) best = mid, lo = mid + 1;
		else hi = mid - 1;
	}
	return best >= 0 && m->s[best].a == a ? &m->s[best] : NULL;
}

/* a call's target: an import (through a stub or a pointer), else what's there in any library; NULL if unknown */
static const char *call_name(mimg_t *m, const ev_t *e, char *buf, size_t cap) {
	char nb[300];
	const char *n;
	uint32_t a = e->a & ~1u;
	const msym_t *s;
	mimg_t *t;
	if (e->via && (n = imp_at(m, e->via, buf, cap))) return n;
	if (!a) return NULL;
	if ((n = imp_at(m, a, buf, cap))) return n;
	if (!(t = img_for(a))) return NULL;
	if ((s = sym_at(t, a))) snprintf(buf, cap, "%s", msym_name(t, s, nb, sizeof nb));
	else snprintf(buf, cap, "%s 0x%x", t->name[0] ? t->name : "?", a);
	return buf;
}

static int text_at(const mimg_t *m, uint32_t a, char *buf, size_t cap) { /* a string of plain letters at a */
	size_t i;
	if (!a || rdstr_a(m, a, buf, cap)) return 0;
	for (i = 0; buf[i]; i++)
		if ((unsigned char)buf[i] < 32 || (unsigned char)buf[i] > 126) return 0;
	return 1;
}

/* the selector, or the class's name, read from one of m's references to them */
static int sel_from(const mimg_t *m, uint32_t from, char *buf, size_t cap) {
	uint32_t p;
	return from && from - m->selr_a < m->selr_n && !rd32(m, from, &p) && text_at(m, p, buf, cap);
}
static int cls_name(const mimg_t *m, uint32_t c, char *buf, size_t cap) {
	uint32_t d, nm;
	return c && !rd32(m, c + 16, &d) && !rd32(m, (d & ~3u) + 16, &nm) && text_at(m, nm, buf, cap);
}
static int cls_from(const mimg_t *m, uint32_t from, char *buf, size_t cap) {
	uint32_t c;
	return from && from - m->clsr_a < m->clsr_n && !rd32(m, from, &c) && cls_name(m, c, buf, cap);
}

/* what an event shows: a call, a message, a string, an import read; 0 if nothing */
static int ev_item(mimg_t *m, const ev_t *e, char *it, size_t cap) {
	char nb[300], db[300], sb[160], cb[100];
	const char *n;
	uint32_t p;
	if (e->kind == EV_CALL) {
		if (!(n = call_name(m, e, nb, sizeof nb))) return 0;
		if (!strncmp(n, "objc_msgSend", 12)) {
			int st = strstr(n, "stret") != NULL;
			if (!sel_from(m, e->from[st ? 2 : 1], sb, sizeof sb)) return 0; /* a message that can't be named */
			if (strstr(n, "Super")) snprintf(it, cap, "[super %s]", sb);
			else if (cls_from(m, e->from[st ? 1 : 0], cb, sizeof cb)) snprintf(it, cap, "[%s %s]", cb, sb);
			else snprintf(it, cap, "[%s]", sb);
			return 1;
		}
		snprintf(it, cap, "%s", demangle(n, db, sizeof db));
		return 1;
	}
	if (e->kind == EV_ADDR) {
		if (in_sects(m->cstrs, m->ncstrs, e->a) && text_at(m, e->a, sb, 81)) return snprintf(it, cap, "\"%s\"", sb), 1;
		if (e->a - m->cfs_a < m->cfs_n && !rd32(m, e->a + 8, &p) && text_at(m, p, sb, 81)) return snprintf(it, cap, "@\"%s\"", sb), 1;
		return 0;
	}
	if (e->kind == EV_LOAD && (n = imp_at(m, e->a, nb, sizeof nb)) && strncmp(n, "objc_msgSend", 12))
		return snprintf(it, cap, "%s", demangle(n, db, sizeof db)), 1;
	return 0;
}

/* ---- functions ---- */

/* where m's code ends; and the end of the code from entry i of its names (the next name, or the end) */
static uint32_t code_end(const mimg_t *m) { return m->text_n ? m->text_a + m->text_n : m->hi; }
static uint32_t next_name(const mimg_t *m, uint32_t a) {
	int lo = 0, hi = m->ns - 1, best = m->ns;
	uint32_t end = code_end(m);
	while (lo <= hi) { /* the first name after a */
		int mid = (lo + hi) >> 1;
		if (m->s[mid].a > a) best = mid, hi = mid - 1;
		else lo = mid + 1;
	}
	return best < m->ns && m->s[best].a < end ? m->s[best].a : end;
}

/* Thumb or ARM: the first instruction (a push) says, else the name's mark */
static int code_arm(const mimg_t *m, uint32_t a) {
	unsigned char b[4];
	long long o = a2off(m, a);
	const msym_t *s = sym_at(m, a);
	if (o >= 0 && !rdat(m->fd, o, b, 4)) {
		if (U16(b) == 0xe92d || (U16(b) & 0xfe00) == 0xb400) return 0;
		if ((U32(b) & 0xffff0000u) == 0xe92d0000u) return 1;
	}
	return s && (s->kind & 2);
}

/* "CA::WindowServer::Server::Server(...)", or "SpringBoard 0x3f1a0 (after -[SBFoo bar])" for code without a name */
static void fn_title(mimg_t *m, uint32_t a, char *out, size_t cap) {
	char nb[300], db[300];
	const msym_t *s = sym_at(m, a);
	int lo = 0, hi = m->ns - 1, best = -1;
	if (s) {
		snprintf(out, cap, "%s", demangle(msym_name(m, s, nb, sizeof nb), db, sizeof db));
		return;
	}
	while (lo <= hi) {
		int mid = (lo + hi) >> 1;
		if (m->s[mid].a < a) best = mid, lo = mid + 1;
		else hi = mid - 1;
	}
	if (best >= 0 && strstr(msym_name(m, &m->s[best], nb, sizeof nb), "mh_execute_header")) best = -1;
	if (best < 0) snprintf(out, cap, "%s 0x%x", m->name, a);
	else snprintf(out, cap, "%s 0x%x (after %s)", m->name, a, demangle(msym_name(m, &m->s[best], nb, sizeof nb), db, sizeof db));
}

/* a long line, broken at spaces into lines of about 110 letters (the next ones indented), each scrubbed */
static void WL(const char *s) {
	char c[1600];
	size_t n = strlen(s), at = 0, w = 110;
	while (at < n) {
		size_t e = n - at <= w ? n : at + w, k;
		if (e < n) {
			for (k = e; k > at + w / 2 && s[k] != ' '; k--)
				;
			if (k > at + w / 2) e = k;
		}
		scrub(s + at, e - at, c, sizeof c);
		WF("%s%s\n", at ? "    " : "", c);
		at = e;
		while (at < n && s[at] == ' ') at++;
	}
}

static uint32_t hstr(const char *s) {
	uint32_t h = 2166136261u;
	while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
	return h ? h : 1;
}

/* the function at a: "title > what it does, each once, in order" (only the events of the function that starts at
 * a: code without names can hold more than one). 0 if it does nothing worth showing */
static uint32_t mapped[600]; /* the functions mapped: each once */
static int nmapped;

static int map_fn(mimg_t *m, uint32_t a, const char *title) {
	static char line[1400];
	char it[400], t[400];
	uint32_t seen[128], end = next_name(m, a), fcur = 0;
	int ns = 0, k, j, items = 0, more = 0;
	size_t l;
	for (j = 0; j < nmapped && mapped[j] != a; j++)
		;
	if (j < nmapped) return 0;
	if (nmapped < 600) mapped[nmapped++] = a;
	if (end > a + 16384 && !sym_at(m, a)) end = a + 16384; /* code without a name: up to the next function's start */
	if (scan_range(m, a, end, code_arm(m, a))) return 0;
	if (title) snprintf(t, sizeof t, "%s", title);
	else fn_title(m, a, t, sizeof t);
	l = (size_t)snprintf(line, sizeof line, "%s >", t);
	for (k = 0; k < nev; k++) {
		uint32_t h;
		if (m->in_cache || !evs[k].fn) { /* (the cache's code has all its names: one function a name) */
		} else if (!fcur) fcur = evs[k].fn;
		else if (evs[k].fn != fcur) break; /* the next function (its push) */
		if (!ev_item(m, &evs[k], it, sizeof it)) continue;
		h = hstr(it);
		for (j = 0; j < ns && seen[j] != h; j++)
			;
		if (j < ns) continue;
		if (ns < 128) seen[ns++] = h;
		if (l + strlen(it) + 8 >= 900 || l + strlen(it) + 8 >= sizeof line) {
			more++;
			continue;
		}
		l += (size_t)snprintf(line + l, sizeof line - l, "%s %s", items ? "," : "", it);
		items++;
	}
	if (more) snprintf(line + l, sizeof line - l, " ... (%d more)", more);
	if (!items) return 0;
	WL(line);
	return 1;
}

/* 1 if name has all the words of pat ("a&b": a and b) */
static int pat_has(const char *name, const char *pat) {
	char w[100];
	size_t n;
	for (; *pat; pat += n + (pat[n] == '&')) {
		n = strcspn(pat, "&");
		if (n >= sizeof w) return 0;
		memcpy(w, pat, n);
		w[n] = 0;
		if (!strstr(name, w)) return 0;
	}
	return 1;
}
static int pats_have(const char *name, const char *const *pats) {
	int j;
	for (j = 0; pats && pats[j]; j++)
		if (pat_has(name, pats[j])) return 1;
	return 0;
}

/* the functions of a library whose names match: where they start */
static int find_fns(mimg_t *m, const char *const *pats, uint32_t *out, int max) {
	char nb[300], db[300];
	int i, n = 0;
	uint32_t end = code_end(m);
	for (i = 0; i < m->ns && n < max; i++) {
		if (i + 1 < m->ns && m->s[i + 1].a == m->s[i].a) continue;
		if (m->s[i].a < (m->text_n ? m->text_a : m->lo) || m->s[i].a >= end) continue;
		if (pats_have(demangle(msym_name(m, &m->s[i], nb, sizeof nb), db, sizeof db), pats)) out[n++] = m->s[i].a;
	}
	return n;
}

/* the maps of the functions of m that match roots, then of the ones in m they call whose names match follow;
 * up to max functions and cap bytes */
static void map_lib(mimg_t *m, const char *const *roots, const char *const *follow, int max, size_t cap) {
	static uint32_t q[400];
	char nb[300], db[300];
	size_t start = wl;
	int nq = find_fns(m, roots, q, 200), nroots = nq, k, e, j, shown = 0;
	for (k = 0; k < nq && shown < max; k++) {
		if (wl - start > cap) {
			WF("(and more: cut here)\n");
			break;
		}
		shown += map_fn(m, q[k], NULL);
		if (k >= nroots || !follow) continue;
		for (e = 0; e < nev && nq < 400; e++) { /* what it calls in m, to map next */
			uint32_t a = evs[e].a & ~1u;
			const msym_t *s;
			if (evs[e].kind != EV_CALL || !a || a < m->lo || a >= code_end(m) || !(s = sym_at(m, a))) continue;
			if (!pats_have(demangle(msym_name(m, s, nb, sizeof nb), db, sizeof db), follow)) continue;
			for (j = 0; j < nq && q[j] != a; j++)
				;
			if (j == nq) q[nq++] = a;
		}
	}
	if (!shown) WF(nroots ? "(%d found; they call nothing)\n" : "(none found)\n", nroots);
}

/* ---- who calls, who uses ---- */

typedef struct {
	uint32_t a; /* the function called, or the address made or read */
	int call;
	char what[160];
	uint32_t by[12]; /* where the functions that do it start */
	int nby, more;
} want_t;
static want_t wants[64];
static int nwants;

static void want(uint32_t a, int call, const char *what) {
	if (!a || nwants == 64) return;
	wants[nwants].a = a, wants[nwants].call = call, wants[nwants].nby = wants[nwants].more = 0;
	snprintf(wants[nwants++].what, sizeof wants[0].what, "%s", what);
}

/* all of m's code, for the wants (each region between two names, in parts of SCAN_MAX) */
static void scan_wants(mimg_t *m) {
	uint32_t lo = m->text_n ? m->text_a : m->lo, end = code_end(m), a, b;
	int k, w, i;
	for (a = lo; a < end; a = b) {
		uint32_t at;
		b = next_name(m, a);
		if (b <= a) b = end;
		for (at = a; at < b; at += SCAN_MAX) {
			if (scan_range(m, at, b - at > SCAN_MAX ? at + SCAN_MAX : b, code_arm(m, a))) continue;
			for (k = 0; k < nev; k++)
				for (w = 0; w < nwants; w++) {
					want_t *x = &wants[w];
					uint32_t f;
					if (x->call ? evs[k].kind != EV_CALL || (evs[k].a & ~1u) != x->a : evs[k].kind == EV_CALL || evs[k].a != x->a)
						continue;
					f = !m->in_cache && evs[k].fn >= a ? evs[k].fn : a;
					for (i = 0; i < x->nby && x->by[i] != f; i++)
						;
					if (i < x->nby) continue;
					if (x->nby < 12) x->by[x->nby++] = f;
					else x->more++;
				}
		}
	}
}

/* where the string s is among m's strings; 0 if it isn't */
static uint32_t find_str(const mimg_t *m, const char *s) {
	static unsigned char b[65536 + 300];
	uint32_t l = (uint32_t)strlen(s) + 1, at, j, got;
	int k;
	if (l < 2 || l > 256) return 0;
	for (k = 0; k < m->ncstrs; k++)
		for (at = 0; at < m->cstrs[k].n; at += 65536) {
			long long o = a2off(m, m->cstrs[k].a + at);
			got = m->cstrs[k].n - at > 65536 + l ? 65536 + l : m->cstrs[k].n - at;
			if (o < 0 || rdat(m->fd, o, b, got)) break;
			for (j = 0; j + l <= got && j < 65536; j++)
				if (b[j] == (unsigned char)s[0] && !memcmp(b + j, s, l)) return m->cstrs[k].a + at + j;
		}
	return 0;
}

/* the CFString of m with the text at cs */
static uint32_t find_cfstr(const mimg_t *m, uint32_t cs) {
	uint32_t i, p;
	for (i = 0; cs && i + 16 <= m->cfs_n; i += 16)
		if (!rd32(m, m->cfs_a + i + 8, &p) && p == cs) return m->cfs_a + i;
	return 0;
}

/* wants: m's references to the selector s, and to the class c */
static void want_sel(const mimg_t *m, const char *s) {
	uint32_t i, p;
	char b[160], w[200];
	for (i = 0; i + 4 <= m->selr_n; i += 4)
		if (!rd32(m, m->selr_a + i, &p) && text_at(m, p, b, sizeof b) && !strcmp(b, s)) {
			snprintf(w, sizeof w, "[%s]", s);
			want(m->selr_a + i, 0, w);
		}
}
static void want_cls(const mimg_t *m, const char *c) {
	uint32_t i, p;
	char b[100];
	for (i = 0; i + 4 <= m->clsr_n; i += 4)
		if (!rd32(m, m->clsr_a + i, &p) && cls_name(m, p, b, sizeof b) && !strcmp(b, c)) want(m->clsr_a + i, 0, c);
}

/* where m's data holds a (with or without its Thumb bit): up to max of them */
static int data_refs(const mimg_t *m, uint32_t a, uint32_t *out, int max) {
	static unsigned char b[65536];
	uint32_t at, j, got;
	int n = 0;
	for (at = 0; at < m->data_n && n < max; at += 65536) {
		long long o = a2off(m, m->data_a + at);
		got = m->data_n - at > 65536 ? 65536 : m->data_n - at;
		if (o < 0 || rdat(m->fd, o, b, got)) break;
		for (j = 0; j + 4 <= got && n < max; j += 4)
			if ((U32(b + j) & ~1u) == a) out[n++] = m->data_a + at + j;
	}
	return n;
}

/* the data name at or before a (a vtable: "vtable for CA::WindowServer::H1CLCDDisplay") */
static int data_name(const mimg_t *m, uint32_t a, char *out, size_t cap) {
	unsigned char e[12];
	long long base = m->in_cache ? 0 : m->slice;
	uint32_t i, bi = 0, bv = 0, v;
	char nb[300], db[300], zn[300];
	const char *n;
	for (i = 0; i < m->nsyms && i < 3000000; i++) {
		if (rdat(m->fd, base + m->symoff + (long long)i * 12, e, 12)) break;
		if ((e[4] & 0xe0) || (e[4] & 0x0e) != 0x0e) continue;
		v = U32(e + 8);
		if (v <= a && v >= m->data_a && v >= bv && U32(e) < m->strsize) bv = v, bi = i + 1;
	}
	if (!bi || rdat(m->fd, base + m->symoff + (long long)(bi - 1) * 12, e, 12) || rdstr_off(m->fd, base + m->stroff + U32(e), nb, sizeof nb))
		return 0;
	n = nb[0] == '_' && nb[1] ? nb + 1 : nb;
	if (!strncmp(n, "_ZTV", 4)) { /* a vtable */
		snprintf(zn, sizeof zn, "_Z%s", n + 4); /* _ZTVN...E: the vtable of _ZN...E */
		snprintf(out, cap, "vtable for %s, +%u", demangle(zn, db, sizeof db), a - bv);
	} else snprintf(out, cap, "%s, +%u", demangle(n, db, sizeof db), a - bv);
	return 1;
}

/* the wants found: "what: by f1; f2 ..."; calls with none: where the data holds the function, if it does */
static void show_wants(mimg_t *m) {
	static char line[2400];
	char t[400];
	int w, i;
	for (w = 0; w < nwants; w++) {
		size_t l = (size_t)snprintf(line, sizeof line, "%s: ", wants[w].what);
		for (i = 0; i < wants[w].nby && l < sizeof line - 420; i++) {
			fn_title(m, wants[w].by[i], t, sizeof t);
			l += (size_t)snprintf(line + l, sizeof line - l, "%s%s", i ? "; " : "", t);
		}
		if (wants[w].more) l += (size_t)snprintf(line + l, sizeof line - l, " (and %d more)", wants[w].more);
		if (!wants[w].nby) {
			uint32_t d[4];
			int nd = wants[w].call ? data_refs(m, wants[w].a, d, 4) : 0;
			l += (size_t)snprintf(line + l, sizeof line - l, "nothing %s it here", wants[w].call ? "calls" : "uses");
			for (i = 0; i < nd && l < sizeof line - 420; i++)
				if (data_name(m, d[i], t, sizeof t)) l += (size_t)snprintf(line + l, sizeof line - l, "%s in data: %s", i ? ";" : ",", t);
		}
		WL(line);
	}
}

/* ---- the section ---- */

/* the library named lib in iOS 3's cache, read; NULL if it isn't there */
static mimg_t *lib_img(const char *lib) {
	char path[300];
	int i;
	if (cache3()) return NULL;
	for (i = 0; i < ncimg; i++) {
		const char *b;
		if (!cimg[i].lo || rdstr_off(cache_fd, cimg[i].path, path, sizeof path)) continue;
		b = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
		if (!strcmp(b, lib)) return img_for(cimg[i].lo);
	}
	return NULL;
}

static const char *const qc_roots[] = {"[CAWindowServer ", "WindowServer::&::open(", "WindowServer::&new_server",
                                       "WindowServer::Server::Server(", "WindowServer::Display::Display(",
                                       "H1Display::H1Display(", "H1CLCDDisplay::H1CLCDDisplay(", "H1TVOutDisplay::H1TVOutDisplay(",
                                       "IOMFBDisplay::IOMFBDisplay(", "IOMFBServer::IOMFBServer(", "EAGLServer::EAGLServer(",
                                       "WindowServer&renderer_flags", "WindowServer&create", "WindowServer&detect",
                                       "WindowServer&start", "WindowServer&add_display", "WindowServer&displays", NULL};
static const char *const qc_follow[] = {"WindowServer", "Display", "display", "Server", "server", NULL};
static const char *const qc_called[] = {"WindowServer::&::open(", "WindowServer::&new_server", "H1Display::H1Display(",
                                        "H1CLCDDisplay::H1CLCDDisplay(", "H1TVOutDisplay::H1TVOutDisplay(",
                                        "IOMFBDisplay::IOMFBDisplay(", "IOMFBServer::IOMFBServer(", "EAGLServer::EAGLServer(",
                                        "WindowServer::Server::Server(", NULL};
static const char *const qc_strs[] = {"AppleH1CLCD", "AppleM2CLCD", "AppleH1TVOut", "AppleM2TVOut", "CA_ENABLE_OGL",
                                      "CA_ENABLE_MBX2D", "CA_AUTO_ENABLE_OGL", NULL};
static const char *const ws_sels[] = {"serverWithOptions:", "serverIfRunning", "server", "displays", NULL};
static const char *const gs_roots[] = {"FetchScreenInfoFromCapabilities", "GSSetMainScreenInfo", "_getCapability",
                                       "GSSystemCopyCapability", "GSSystemHasCapability", "GSMainScreenSize",
                                       "GSMainScreenScaleFactor", "GSCapabilitiesDidChange", "Heartbeat", NULL};
static const char *const gs_follow[] = {"apabilit", "Screen", "screen", "LCD", "Lcd", NULL};
static const char *const gs_strs[] = {"GSHeartbeat - no LCD driver found. Exiting.", "__lcdBufferService != IO_OBJECT_NULL", NULL};
static const char *const fb_roots[] = {"IOMobileFramebufferOpen", "MainDisplay", NULL};

/* who uses the window server in m (by its selectors, its class, and strs): found, then their maps */
static void W_users(mimg_t *m, const char *const *strs, int cfstrings, size_t cap) {
	static uint32_t f[40];
	int nf = 0, w, i, j;
	size_t start = wl;
	char t[300];
	nwants = 0;
	for (i = 0; ws_sels[i]; i++) want_sel(m, ws_sels[i]);
	want_cls(m, "CAWindowServer");
	for (i = 0; strs && strs[i]; i++) {
		uint32_t a = find_str(m, strs[i]);
		snprintf(t, sizeof t, "%s\"%s\"", cfstrings ? "@" : "", strs[i]);
		want(cfstrings ? find_cfstr(m, a) : a, 0, t);
	}
	if (!nwants) {
		WF("(it doesn't use them)\n");
		return;
	}
	scan_wants(m);
	show_wants(m);
	for (w = 0; w < nwants; w++) /* their code */
		for (i = 0; i < wants[w].nby; i++) {
			for (j = 0; j < nf && f[j] != wants[w].by[i]; j++)
				;
			if (j == nf && nf < 40) f[nf++] = wants[w].by[i];
		}
	for (i = 0; i < nf && wl - start < cap; i++) map_fn(m, f[i], NULL);
}

/* how iOS 3's window server starts and looks for its screens: its code, read from #5. Names only */
static void W_map(void) {
	char p[1100];
	mimg_t *m;
	uint32_t a[64];
	int i, j, n;
	WF("\n== iOS 3's window server, step by step (read from its code on #5: names only) ==\n"
	   "(each function: > what it calls, [the messages it sends], \"the strings it uses\", in order, each once)\n");
	nmapped = 0;
	if (cache3()) {
		WF("(can't read iOS 3's libraries)\n");
		return;
	}
	if (!sb_img.ok && (in3(p, sizeof p, SB_DIR "/SpringBoard") || img_open(&sb_img, p, "SpringBoard"))) sb_img.ok = 0;
	WF("\n-- QuartzCore: CAWindowServer and the screen setup --\n");
	if (!(m = lib_img("QuartzCore"))) WF("(not there)\n");
	else {
		map_lib(m, qc_roots, qc_follow, 120, 14000);
		WF("\n-- QuartzCore: who calls them, who uses these strings --\n");
		nwants = 0;
		n = find_fns(m, qc_called, a, 64);
		for (i = 0; i < n; i++) {
			char t[300];
			fn_title(m, a[i], t, sizeof t);
			want(a[i], 1, t);
		}
		for (j = 0; qc_strs[j]; j++) {
			char t[100];
			snprintf(t, sizeof t, "\"%s\"", qc_strs[j]);
			want(find_str(m, qc_strs[j]), 0, t);
		}
		for (j = 0; ws_sels[j]; j++) want_sel(m, ws_sels[j]);
		if (!nwants) WF("(none of them there)\n");
		scan_wants(m);
		show_wants(m);
	}
	WF("\n-- who uses the window server: UIKit --\n");
	if (!(m = lib_img("UIKit"))) WF("(not there)\n");
	else W_users(m, NULL, 0, 5000);
	WF("\n-- who uses the window server: SpringBoard --\n");
	if (!sb_img.ok) WF("(can't read SpringBoard)\n");
	else {
		static const char *const sb_strs[] = {"No window server display found", NULL};
		prog_img = &sb_img;
		W_users(&sb_img, sb_strs, 1, 6000);
	}
	WF("\n-- GraphicsServices: the screen's size, the capabilities --\n");
	if (!(m = lib_img("GraphicsServices"))) WF("(not there)\n");
	else {
		map_lib(m, gs_roots, gs_follow, 40, 5000);
		W_users(m, gs_strs, 0, 2000);
	}
	WF("\n-- IOMobileFramebuffer: opening a screen --\n");
	if (!(m = lib_img("IOMobileFramebuffer"))) WF("(not there)\n");
	else map_lib(m, fb_roots, NULL, 10, 2500);
}

/* the classes of all the kernel's parts (W_display), for the all-ways check */
static char kparts[1000][128];
static int nkparts;

#ifdef TEST
static void W_display(void) { /* the parts: TEST_KPARTS (a,b,c) */
	const char *l = getenv("TEST_KPARTS");
	size_t n;
	WF("\n== the phone's display parts (the kernel's, as iOS 4 sees them) ==\n(a test: no IOKit)\n");
	for (nkparts = 0; l && *l && nkparts < 1000; l += n + (l[n] == ',')) {
		n = strcspn(l, ",");
		snprintf(kparts[nkparts++], 128, "%.*s", (int)n, l);
	}
}
#else
/* the kernel's parts for the screen and graphics, as iOS 4 sees them (iOS 3 runs on the same kernel): their
 * classes, with what each is a kind of, and their names. To compare with what iOS 3 looks for (the
 * SpringBoard helper's notes). IOKit through dlopen: this tool needs nothing more to start */
static const char *const disp_words[] = {"clcd",  "framebuffer", "rgbout", "tvout", "surface", "sgx",   "img",
                                         "gles",  "accel",       "graph",  "display", "backlight", "multitouch",
                                         "video", "h264",        "jpeg",   "scaler", "hdmi",    "panel", "lcd", NULL};
static void W_display(void) {
	typedef unsigned int ioo;
	static struct {
		char c[128], n[128];
		int times;
	} cl[1000];
	void *io, *cf;
	ioo (*root)(unsigned int);
	int (*iter)(ioo, const char *, unsigned int, ioo *);
	ioo (*next)(ioo);
	int (*klass)(ioo, char *), (*rel)(ioo), (*rname)(ioo, char *);
	const void *(*super)(const void *), *(*mkstr)(const void *, const char *, unsigned int);
	unsigned char (*getstr)(const void *, char *, long, unsigned int);
	void (*cfrel)(const void *);
	int ncl = 0, i, k, shown = 0;
	ioo it = 0, o, r;
	WF("\n== the phone's display parts (the kernel's, as iOS 4 sees them) ==\n");
	io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
	if (!io) io = dlopen("/System/Library/Frameworks/IOKit.framework/Versions/A/IOKit", RTLD_LAZY);
	cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY);
	if (!io || !cf || !(root = (ioo(*)(unsigned int))dlsym(io, "IORegistryGetRootEntry")) ||
	    !(iter = (int (*)(ioo, const char *, unsigned int, ioo *))dlsym(io, "IORegistryEntryCreateIterator")) ||
	    !(next = (ioo(*)(ioo))dlsym(io, "IOIteratorNext")) || !(klass = (int (*)(ioo, char *))dlsym(io, "IOObjectGetClass")) ||
	    !(rel = (int (*)(ioo))dlsym(io, "IOObjectRelease")) || !(rname = (int (*)(ioo, char *))dlsym(io, "IORegistryEntryGetName")) ||
	    !(mkstr = (const void *(*)(const void *, const char *, unsigned int))dlsym(cf, "CFStringCreateWithCString")) ||
	    !(getstr = (unsigned char (*)(const void *, char *, long, unsigned int))dlsym(cf, "CFStringGetCString")) ||
	    !(cfrel = (void (*)(const void *))dlsym(cf, "CFRelease"))) {
		WF("(can't use IOKit)\n");
		return;
	}
	super = (const void *(*)(const void *))dlsym(io, "IOObjectCopySuperclassForClass"); /* without it: no "< kind" */
	if (!(r = root(0)) || iter(r, "IOService", 1 /* recursively */, &it) || !it) {
		WF("(can't walk the kernel's list of parts)\n");
		return;
	}
	while ((o = next(it))) {
		char c[128];
		if (!klass(o, c)) {
			for (k = 0; k < ncl && strcmp(cl[k].c, c); k++)
				;
			if (k == ncl && ncl < 1000) {
				memcpy(cl[k].c, c, sizeof c);
				if (rname(o, cl[k].n)) cl[k].n[0] = 0;
				ncl++;
			}
			if (k < ncl) cl[k].times++;
		}
		rel(o);
	}
	rel(it);
	rel(r);
	for (nkparts = 0; nkparts < ncl; nkparts++) memcpy(kparts[nkparts], cl[nkparts].c, 128);
	for (k = 0; k < ncl; k++) {
		char chain[700];
		const void *s = super ? mkstr(NULL, cl[k].c, 0x08000100u) : NULL, *u;
		size_t l = 0;
		for (i = 0; disp_words[i] && !strcasestr(cl[k].c, disp_words[i]); i++)
			;
		if (!disp_words[i]) {
			if (s) cfrel(s);
			continue;
		}
		chain[0] = 0;
		for (i = 0; s && i < 8; i++) { /* what it is a kind of, up to IOService */
			char sc[128];
			u = super(s);
			cfrel(s);
			s = u;
			if (!s || !getstr(s, sc, sizeof sc, 0x08000100u) || !strcmp(sc, "IOService") || !strcmp(sc, "OSObject")) break;
			l += (size_t)snprintf(chain + l, sizeof chain - l, " < %s", sc);
			if (l >= sizeof chain) break;
		}
		if (s) cfrel(s);
		WF("%s%s (%s)", cl[k].c, chain, cl[k].n[0] ? cl[k].n : "-");
		if (cl[k].times > 1) WF(" x%d", cl[k].times);
		WF("\n");
		shown++;
	}
	WF("(%d kinds of parts in all, %d shown)\n", ncl, shown);
}
#endif

/* ---------- every way iOS 3 talks to the phone's parts, checked against iOS 4 (0.1.21) ---------- */

/* All of iOS 3's libraries (its shared cache) and programs (the Mach-O files in /usr, /System/Library, /Applications,
 * /sbin and /bin on #5, read only) are read for the names in their strings (__TEXT,__cstring) of the three ways a
 * program talks to the phone's parts: the kernel's parts (IOKit classes: IO..., Apple..., IMG...), device files
 * (/dev/...) and the kernel's settings (sysctl: hw..., kern...). Each is looked for in iOS 4, whose kernel iOS 3 runs
 * on; the ones it doesn't have are listed, with where they are: for each, iOS 3 does without it or the helper needs a
 * converter. "-> X": the helper gives X instead (its rules: sbhelper.c, find_alt) */
enum { WY_CLASS, WY_DEV, WY_SYSCTL };
typedef struct {
	uint32_t h;                /* 0: free */
	unsigned char kind, n;     /* n: in how many programs and libraries (at most 255) */
	unsigned char miss;        /* iOS 4 doesn't have it */
	unsigned short w[2], last; /* the first two of them, the last one (in wy_bin) */
	char s[64];
} wy_t;
#define WY_CAP  16384 /* names (a power of 2) */
#define WY_BINS 8192  /* programs and libraries */
static wy_t *wy;
static char (*wy_bin)[32];
static int wy_n, wy_full, wy_nbin, wy_files, wy_libs, wy_late;
static time_t wy_t0;
static char wy_buf[1 << 20];

static int wy_bin_add(const char *name) {
	if (wy_nbin >= WY_BINS - 1) {
		snprintf(wy_bin[WY_BINS - 1], 32, "(others)");
		wy_nbin = WY_BINS;
		return WY_BINS - 1;
	}
	snprintf(wy_bin[wy_nbin], 32, "%s", name);
	return wy_nbin++;
}

static void wy_add(int kind, const char *s, size_t n, int bin) {
	uint32_t h = 2166136261u ^ (uint32_t)kind, j;
	size_t i;
	wy_t *e;
	for (i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u;
	if (!h) h = 1;
	for (j = h & (WY_CAP - 1); wy[j].h; j = (j + 1) & (WY_CAP - 1))
		if (wy[j].h == h && wy[j].kind == kind && !strncmp(wy[j].s, s, n) && !wy[j].s[n]) {
			e = &wy[j];
			if (e->last != bin) {
				e->last = (unsigned short)bin;
				if (e->n == 1) e->w[1] = (unsigned short)bin;
				if (e->n < 255) e->n++;
			}
			return;
		}
	if (wy_n >= WY_CAP - WY_CAP / 4) { /* three quarters full: enough */
		wy_full = 1;
		return;
	}
	e = &wy[j];
	e->h = h, e->kind = (unsigned char)kind, e->n = 1, e->w[0] = e->last = (unsigned short)bin;
	memcpy(e->s, s, n);
	e->s[n] = 0;
	wy_n++;
}

/* like a class of the kernel's parts: IO..., Apple... or IMG..., then a capital or a digit; letters, digits and _ */
static int wy_class(const char *s, size_t n) {
	size_t i, p = !strncmp(s, "IO", 2) ? 2 : !strncmp(s, "Apple", 5) ? 5 : !strncmp(s, "IMG", 3) ? 3 : 0;
	if (!p || n < p + 2 || n > 63 || !((s[p] >= 'A' && s[p] <= 'Z') || (s[p] >= '0' && s[p] <= '9'))) return 0;
	for (i = 0; i < n && nm_al(s[i]); i++)
		;
	return i == n;
}

/* a device file: /dev/, then letters, digits, . _ - / (and % in a pattern: /dev/disk%d) */
static int wy_dev(const char *s, size_t n) {
	size_t i;
	if (n < 6 || n > 63 || strncmp(s, "/dev/", 5)) return 0;
	for (i = 5; i < n; i++)
		if (!nm_al(s[i]) && s[i] != '.' && s[i] != '-' && s[i] != '/' && s[i] != '%') return 0;
	return 1;
}

/* a kernel setting: hw..., kern... in small letters, digits, _ and dots; not a file's name */
static const char *const wy_pre[] = {"hw.", "kern.", "vm.", "machdep.", "debug.", "security.", "vfs.", "net.", "user.", NULL};
static const char *const wy_ext[] = {".log", ".txt", ".plist", ".db", ".dylib", ".conf", ".pid", ".dat", ".lock", NULL};
static int wy_sysctl(const char *s, size_t n) {
	size_t i, p = 0, l;
	int j, letter = 0;
	for (j = 0; wy_pre[j] && !p; j++)
		if (!strncmp(s, wy_pre[j], strlen(wy_pre[j]))) p = strlen(wy_pre[j]);
	if (!p || n <= p || n > 63 || s[n - 1] == '.') return 0;
	for (i = p; i < n; i++) {
		if (s[i] >= 'a' && s[i] <= 'z') letter = 1;
		else if (!((s[i] >= '0' && s[i] <= '9') || s[i] == '_' || (s[i] == '.' && s[i - 1] != '.'))) return 0;
	}
	for (j = 0; wy_ext[j]; j++)
		if (n > (l = strlen(wy_ext[j])) && !strcmp(s + n - l, wy_ext[j])) return 0;
	return letter;
}

/* one program's or library's strings */
static void wy_scan(const mimg_t *m, int bin) {
	size_t n = m->cstr_n, k;
	long long o;
	char *s, *e;
	if (!m->cstr_a || !n || (o = a2off(m, m->cstr_a)) < 0) return;
	if (n > sizeof wy_buf - 1) n = sizeof wy_buf - 1;
	if (pread(m->fd, wy_buf, n, (off_t)o) != (ssize_t)n) return;
	wy_buf[n] = 0;
	for (s = wy_buf; s < wy_buf + n; s = e + 1) {
		e = s + strlen(s);
		k = (size_t)(e - s);
		if (k < 4 || k > 63) continue;
		if (wy_class(s, k)) wy_add(WY_CLASS, s, k, bin);
		else if (wy_dev(s, k)) wy_add(WY_DEV, s, k, bin);
		else if (wy_sysctl(s, k)) wy_add(WY_SYSCTL, s, k, bin);
	}
}

/* the folders with programs and plug-ins; files that may be one: no dot in the name, or .dylib */
static const char *const wy_dirs[] = {"/usr", "/System/Library", "/Applications", "/sbin", "/bin", NULL};
static void wy_walk(const char *dir, int depth) {
	DIR *d;
	struct dirent *de;
	struct stat st;
	char f[1400];
	mimg_t m;
	if (depth > 10 || !(d = opendir(dir))) return;
	while ((de = readdir(d))) {
		size_t l = strlen(de->d_name);
		const char *x = strrchr(de->d_name, '.');
		if (wy_files >= 4000 || time(NULL) - wy_t0 > 90) {
			wy_late = 1;
			break;
		}
		if (de->d_name[0] == '.' || l > 200) continue;
		snprintf(f, sizeof f, "%s/%s", dir, de->d_name);
		if (lstat(f, &st)) continue; /* links aren't followed */
		if (S_ISDIR(st.st_mode)) {
			if ((x && !strcmp(x, ".lproj")) || (!depth && (!strcmp(de->d_name, "share") || !strcmp(de->d_name, "include"))))
				continue; /* translations; /usr/share and /usr/include have no programs */
			wy_walk(f, depth + 1);
		} else if (S_ISREG(st.st_mode) && st.st_size >= 4096 && (!x || !strcmp(x, ".dylib"))) {
			if (!img_parse(&m, f, de->d_name)) {
				wy_files++;
				wy_scan(&m, wy_bin_add(de->d_name));
			}
			rd_close(m.fd);
		}
	}
	closedir(d);
}

/* does iOS 4 have it: 1 yes, 0 no, -1 can't tell */
#ifdef TEST
/* in a test, what iOS 4 has: lists in the environment (a,b,c) */
static int t_in(const char *var, const char *s) {
	const char *l = getenv(var), *p;
	size_t n = strlen(s);
	for (p = l; p && (p = strstr(p, s)); p++)
		if ((p == l || p[-1] == ',') && (p[n] == ',' || !p[n])) return 1;
	return 0;
}
static int k_has(const char *c) { return getenv("TEST_KCLASSES") ? t_in("TEST_KCLASSES", c) : -1; }
static int sc_has(const char *s) { return t_in("TEST_SYSCTLS", s); }
#else
static int k_has(const char *c) { /* a class the kernel knows has a kind it is of */
	static int tried;
	static const void *(*sup)(const void *), *(*mk)(const void *, const char *, unsigned int);
	static void (*rel)(const void *);
	const void *s, *u;
	if (!tried) {
		void *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY),
		     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY);
		tried = 1;
		if (io && cf) {
			sup = (const void *(*)(const void *))dlsym(io, "IOObjectCopySuperclassForClass");
			mk = (const void *(*)(const void *, const char *, unsigned int))dlsym(cf, "CFStringCreateWithCString");
			rel = (void (*)(const void *))dlsym(cf, "CFRelease");
		}
		if (!mk || !rel) sup = NULL;
	}
	if (!sup || !(s = mk(NULL, c, 0x08000100u))) return -1;
	u = sup(s);
	rel(s);
	if (u) rel(u);
	return u != NULL;
}
static int sc_has(const char *s) {
	int mib[CTL_MAXNAME];
	size_t n = CTL_MAXNAME;
	return sysctlnametomib(s, mib, &n) == 0;
}
#endif

/* a device file in iOS 4's /dev; a pattern (/dev/disk%d): a file in that folder whose name starts like it */
static int dev_has(const char *s) {
	char p[1100], *pc, *sl;
	struct stat st;
	struct dirent *de;
	DIR *d;
	int found = 0;
	size_t l;
#ifdef TEST
	snprintf(p, sizeof p, "%s/../dev%s", mnt, s + 4);
#else
	snprintf(p, sizeof p, "%s", s);
#endif
	if (!(pc = strchr(p, '%'))) return !stat(p, &st) || errno != ENOENT ? 1 : 0;
	*pc = 0;
	if (!(sl = strrchr(p, '/'))) return 1;
	*sl = 0;
	if (!(d = opendir(p))) return -1;
	for (l = strlen(sl + 1); !found && (de = readdir(d));) found = !strncmp(de->d_name, sl + 1, l);
	closedir(d);
	return found;
}

/* the helper's rules (sbhelper.c: find_alt, safe_part, chip_name, stem): what it gives for a class iOS 4's kernel
 * doesn't have; out: 128 bytes */
static const char *const wy_safe[] = {"clcd", "display", "framebuffer", "surface", "h264",  "jpeg",   "scaler",
                                      "video", "camera", "camin",      "accel",   "gyro", "compass", "prox",
                                      "light", "button", "vibrat",     "multitouch", NULL};
static int wy_is_safe(const char *c) {
	int i;
	for (i = 0; wy_safe[i]; i++)
		if (strcasestr(c, wy_safe[i])) return 1;
	return 0;
}
static void wy_stem(const char *s, char *out) { /* without its chip codes (AppleM2CLCD, AppleH1CLCD: AppleCLCD) */
	size_t n = 0;
	for (; *s && n < 127; s++) {
		if (*s >= '0' && *s <= '9') continue;
		if (*s >= 'A' && *s <= 'Z' && s[1] >= '0' && s[1] <= '9') continue;
		out[n++] = *s;
	}
	out[n] = 0;
}
static int wy_alt(const char *c, char *out) {
	char sa[128], sc[128];
	const char *p;
	int i, n = 0;
	if (!strcmp(c, "IOCoreSurfaceRoot")) {
		if (k_has("IOSurfaceRoot") <= 0) return 0;
		strcpy(out, "IOSurfaceRoot");
		return 1;
	}
	if (strstr(c, "CLCD")) {
		for (i = 0; i < nkparts; i++)
			if (strstr(kparts[i], "CLCD")) {
				strcpy(out, kparts[i]);
				return 1;
			}
		return 0;
	}
	if (!wy_is_safe(c) || strlen(c) > 127) return 0;
	if ((p = strstr(c, "892")) && (p[3] == '0' || p[3] == '2')) { /* the 3GS's chip (8920, 8922): the iPhone 4's (8930) */
		strcpy(out, c);
		out[p - c + 2] = '3', out[p - c + 3] = '0';
		if (k_has(out) > 0) return 1;
	}
	wy_stem(c, sa);
	for (i = 0; i < nkparts; i++) {
		wy_stem(kparts[i], sc);
		if (!strcmp(sa, sc) && strcmp(c, kparts[i]) && wy_is_safe(kparts[i])) {
			if (n++) return 0; /* more than one: the helper doesn't guess */
			strcpy(out, kparts[i]);
		}
	}
	return n;
}

/* names that look like hardware: with a digit (a chip's number), or a word for a part */
static const char *const wy_hw[] = {"clcd", "lcd", "display", "framebuffer", "surface", "h264", "jpeg", "scaler",
                                    "video", "camera", "camin", "accel", "gyro", "compass", "prox", "light", "button",
                                    "vibrat", "haptic", "touch", "audio", "codec", "speaker", "headset", "dock", "hdmi",
                                    "tvout", "rgbout", "backlight", "pmu", "power", "charger", "battery", "baseband",
                                    "modem", "wifi", "wlan", "bcm", "bluetooth", "usb", "otg", "nand", "flash", "spi",
                                    "i2c", "iic", "gpio", "dma", "crypto", "uart", "dart", "clock", "sensor", "sgx",
                                    "mbx", "gpu", "gles", "graphics", "sdio", "ehci", "ohci", "jpeg", "isp", NULL};
/* a function's or a key's name: a word like Get, Key ... in it, followed by a capital, a digit or the end */
static const char *const wy_verbs[] = {"Get", "Set", "Create", "Copy", "Open", "Close", "Release", "Retain", "Register",
                                       "Remove", "Add", "Swap", "Request", "Callback", "Notification", "Notify", "Match",
                                       "Matching", "Key", "Keys", "Property", "Properties", "Count", "Type", "Name",
                                       "Class", "Path", "Debug", "Changed", "Did", "Will", "Should", "Is", "Has",
                                       "Enable", "Disable", "Start", "Stop", "Wait", "Read", "Write", "Send", "Receive",
                                       NULL};
static int wy_verb(const char *s) {
	const char *p;
	int i;
	size_t n;
	for (i = 0; wy_verbs[i]; i++)
		for (n = strlen(wy_verbs[i]), p = s + 1; (p = strstr(p, wy_verbs[i])); p++)
			if (!p[n] || (p[n] >= 'A' && p[n] <= 'Z') || (p[n] >= '0' && p[n] <= '9')) return 1;
	return 0;
}

static int wy_looks_hw(const char *s) {
	int i;
	if (wy_verb(s)) return 0;
	for (i = 0; s[i]; i++)
		if (s[i] >= '0' && s[i] <= '9') return 1;
	for (i = 0; wy_hw[i]; i++)
		if (strcasestr(s, wy_hw[i])) return 1;
	return 0;
}

static int wy_cmp(const void *a, const void *b) { return strcmp(wy[*(const int *)a].s, wy[*(const int *)b].s); }

/* a line: the name, -> what the helper gives, where it is (two of them, and how many more) */
static void wy_line(const wy_t *e, const char *alt) {
	char t[400], c[500];
	size_t n = (size_t)snprintf(t, sizeof t, "%s%s%s: %s", e->s, alt ? " -> " : "", alt ? alt : "", wy_bin[e->w[0]]);
	if (e->n > 1 && n < sizeof t) n += (size_t)snprintf(t + n, sizeof t - n, ", %s", wy_bin[e->w[1]]);
	if (e->n > 2 && n < sizeof t) n += (size_t)snprintf(t + n, sizeof t - n, " (+%d)", e->n - 2);
	if (n >= sizeof t) n = sizeof t - 1;
	n = scrub(t, n, c, sizeof c);
	WF("%.*s\n", (int)n, c);
}

static void W_ways(void) {
	static int idx[WY_CAP];
	static const char *const what[3] = {"parts (IOKit classes)", "device files (/dev)", "kernel settings (sysctl)"};
	char p[1100], path[300], alt[128], line[120], c[200];
	int i, j, kind, nidx, seen[3] = {0, 0, 0}, miss[3] = {0, 0, 0}, unk = 0, hidden = 0, hw;
	size_t start = wl, l;
	mimg_t m;
	printf("checking every way iOS 3 talks to the\nphone (up to 2 minutes)...\n");
	fflush(stdout);
	WF("\n== every way iOS 3 talks to the phone's parts, checked against iOS 4 (read from #5) ==\n");
	wy = calloc(WY_CAP, sizeof *wy);
	wy_bin = calloc(WY_BINS, sizeof *wy_bin);
	if (!wy || !wy_bin) {
		WF("(no memory)\n");
		goto out;
	}
	wy_n = wy_full = wy_nbin = wy_files = wy_libs = wy_late = 0;
	wy_t0 = time(NULL);
	if (!cache3()) /* the libraries */
		for (i = 0; i < ncimg; i++) {
			if (rdstr_off(cache_fd, cimg[i].path, path, sizeof path)) continue;
			memset(&m, 0, sizeof m);
			m.fd = cache_fd, m.in_cache = 1;
			if (cimg[i].a > 0xffffffffu || (m.hdr = a2off(&m, (uint32_t)cimg[i].a)) < 0 || mach_parse(&m)) continue;
			wy_libs++;
			wy_scan(&m, wy_bin_add(strrchr(path, '/') ? strrchr(path, '/') + 1 : path));
		}
	for (i = 0; wy_dirs[i]; i++) /* the programs and plug-ins */
		if (!in3(p, sizeof p, wy_dirs[i])) wy_walk(p, 0);
	for (j = 0; j < WY_CAP; j++) { /* what iOS 4 has */
		int has;
		if (!wy[j].h) continue;
		seen[wy[j].kind]++;
		has = wy[j].kind == WY_CLASS ? k_has(wy[j].s) : wy[j].kind == WY_DEV ? dev_has(wy[j].s) : sc_has(wy[j].s);
		l = strlen(wy[j].s);
		if (scrub(wy[j].s, l, c, sizeof c) != l || memcmp(c, wy[j].s, l)) hidden++; /* never shown */
		else if (has < 0) unk++;
		else if (!has) wy[j].miss = 1, miss[wy[j].kind]++;
	}
	WF("(read: %d libraries in iOS 3's shared cache, %d programs and plug-ins%s%s. Named in them: %d parts, %d device "
	   "files, %d settings; iOS 4 doesn't have %d, %d, %d of them: listed with where they are. \"-> X\": the helper "
	   "gives X instead)\n",
	   wy_libs, wy_files, wy_late ? " (stopped: enough)" : "", wy_full ? " (too many names: the first ones)" : "", seen[0],
	   seen[1], seen[2], miss[0], miss[1], miss[2]);
	if (unk) WF("(%d names: couldn't ask iOS 4)\n", unk);
	if (hidden) WF("(%d names not shown: they have words that are never shown)\n", hidden);
	for (kind = 0; kind < 3; kind++)
		for (hw = 1; hw >= 0; hw--) { /* parts: the ones that look like hardware first, then the others in short */
			if (kind != WY_CLASS && !hw) break;
			for (nidx = 0, j = 0; j < WY_CAP; j++)
				if (wy[j].h && wy[j].miss && wy[j].kind == kind && (kind != WY_CLASS || wy_looks_hw(wy[j].s) == hw))
					idx[nidx++] = j;
			if (!nidx) continue;
			qsort(idx, (size_t)nidx, sizeof *idx, wy_cmp);
			if (kind == WY_CLASS && !hw)
				WF("-- other names like parts iOS 4 doesn't have (most aren't parts: keys, function names): %d --\n", nidx);
			else WF("-- %s iOS 4 doesn't have%s: %d --\n", what[kind], kind == WY_CLASS ? ", that look like hardware" : "", nidx);
			for (i = 0, l = 0; i < nidx; i++) {
				if (wl - start > (size_t)(kind == WY_CLASS && hw ? 9000 : 12000)) {
					if (l) WF("%.*s\n", (int)scrub(line, l, c, sizeof c), c);
					l = 0;
					WF("(and %d more)\n", nidx - i);
					break;
				}
				if (kind == WY_CLASS && !hw) { /* just the names, on lines of up to 100 letters */
					size_t k = strlen(wy[idx[i]].s);
					if (l && l + k + 1 > 100) {
						WF("%.*s\n", (int)scrub(line, l, c, sizeof c), c);
						l = 0;
					}
					if (l) line[l++] = ' ';
					memcpy(line + l, wy[idx[i]].s, k);
					l += k;
				} else wy_line(&wy[idx[i]], kind == WY_CLASS && wy_alt(wy[idx[i]].s, alt) ? alt : NULL);
			}
			if (l) WF("%.*s\n", (int)scrub(line, l, c, sizeof c), c);
		}
out:
	free(wy);
	free(wy_bin);
	wy = NULL, wy_bin = NULL;
}

#ifdef TEST
static long kmsg_now(char *buf, size_t cap) {
	char p[1100];
	snprintf(p, sizeof p, "%s/../kmsg_now.txt", mnt);
	return read_file(p, buf, cap);
}
#else
static long kmsg_now(char *buf, size_t cap) { /* the kernel's messages since iOS 4 started, scrubbed */
	static char raw[65537];
	int n;
	if (!proc_kmsgbuf || (n = proc_kmsgbuf(raw, 65536)) <= 0) return -1;
	if (n > 65536) n = 65536;
	return (long)scrub(raw, (size_t)n, buf, cap);
}
#endif

static time_t boot_time(void) { /* when iOS 4 started, 0 if unknown */
#ifdef TEST
	return getenv("TEST_BOOT") ? (time_t)atol(getenv("TEST_BOOT")) : 0;
#else
	struct timeval bt;
	size_t l = sizeof bt;
	int mib[2] = {CTL_KERN, KERN_BOOTTIME};
	return sysctl(mib, 2, &bt, &l, NULL, 0) ? 0 : bt.tv_sec;
#endif
}

/* the report, then the logs themselves. #5 is still mounted (read-only) if inside */
/* iOS 4's panic logs: in full if the kernel crashed since the last start, else what the newest ones say, a line each */
static void W_panics(void) {
	static wfile_t f[2];
	static char buf[131072];
	int n = newest_files(panic_dirs, 0, "panic", f, 2), i;
	WF("\n== iOS 4 panic logs (the kernel crashed), newest ==\n");
	if (!n) {
		WF("(none)\n");
		return;
	}
	for (i = 0; i < n; i++) {
		char when[32], t[300];
		const char *k;
		stamp(when, sizeof when, f[i].t);
		snprintf(t, sizeof t, "-- %s, %s --", f[i].name, when);
		if (read_file(f[i].path, buf, sizeof buf) < 0) WF("\n%s\n(can't read it)\n", t);
		else if (start_t && f[i].t < start_t) {
			k = strstr(buf, "Debugger message:") ? strstr(buf, "Debugger message:") : strstr(buf, "panic(");
			WF("%s before the last start%s%.*s\n", t, k ? ": " : "", k ? (int)strcspn(k, "\n") : 0, k ? k : "");
		} else
			W_lines(t, buf, 100, 0, 0);
	}
}

/* ---------- the graphics chip (0.1.29) ---------- */

/* iOS 3's graphics driver is refused by iOS 4's kernel: its call 0 to the chip's part (SGXDriver) gets e00002c7,
 * "Mismatched client version found", so iOS 3 has no OpenGL and draws nothing. Here, side by side: what iOS 3's
 * driver sent the chip's part (the helper's "gpu" notes, word by word), what iOS 4's own driver sends it for the
 * same start (gpuprobe, run now: an OpenGL ES start, nothing on the screen), the two drivers' versions and files
 * (names only), and the chip's part's properties in the kernel. Only looks */
static const char *gpuprobe_bin = "/usr/libexec/thr0wback/gpuprobe";
static const char *ios4_root = ""; /* (a test: the folder that stands for iOS 4's /) */

static int in4(char *out, size_t sz, const char *path) { /* a path in iOS 4 */
	int n = snprintf(out, sz, "%s%s", ios4_root, path);
	return n < 0 || (size_t)n >= sz ? -1 : 0;
}

/* a program's output (stdout and stderr) in buf, stopped after secs: its exit status; -2 stopped, -1 not run */
static int run_capture(const char *const argv[], int secs, char *buf, size_t cap) {
	int pfd[2], st, killed = 0;
	size_t len = 0;
	time_t end = time(NULL) + secs;
	pid_t pid;
	buf[0] = 0;
	if (pipe(pfd)) return -1;
	if ((pid = fork()) < 0) {
		close(pfd[0]);
		close(pfd[1]);
		return -1;
	}
	if (pid == 0) {
		int dn = open("/dev/null", O_RDONLY);
		if (dn > 0) dup2(dn, 0), close(dn);
		dup2(pfd[1], 1);
		dup2(pfd[1], 2);
		close(pfd[0]);
		close(pfd[1]);
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	close(pfd[1]);
	for (;;) {
		struct pollfd pf;
		char b[4096];
		ssize_t n;
		int r;
		pf.fd = pfd[0], pf.events = POLLIN, pf.revents = 0;
		r = poll(&pf, 1, 500);
		if (r < 0 && errno != EINTR) break;
		if (r > 0) {
			if ((n = read(pfd[0], b, sizeof b)) > 0) {
				size_t k = (size_t)n < cap - 1 - len ? (size_t)n : cap - 1 - len;
				memcpy(buf + len, b, k);
				buf[len += k] = 0;
			} else if (n == 0 || errno != EINTR)
				break;
		}
		if (time(NULL) >= end) {
			kill(pid, SIGKILL);
			killed = 1;
			break;
		}
	}
	close(pfd[0]);
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	if (killed) return -2;
	return WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : -1;
}

/* 0.1.33, at go: iOS 4's own swap (how it puts a picture on the screen), recorded for the helper in iOS 3 (SCR_SWAP):
 * "gpuprobe swap", while iOS 4 runs. Its swap is held back: none of its calls gets to the kernel, iOS 4's screen
 * doesn't change. The helper sends the same calls in iOS 3 to show its own picture. In the boot log: how many, and
 * gpuprobe's other lines */
static void swap_rec(void) {
	static char buf[1 << 16];
	const char *argv[3];
	char p[1100], *l, *e;
	int st, n = 0, fd;
	if (in3(p, sizeof p, SCR_SWAP)) return;
	(void)unlink(p); /* (an old one: never sent again) */
	if (!os2) L("the screen's redraws: %s (0.1.162)\n", sb_pace ? "55 a second, by gpuprobe (the test, on)" : "55 a second, by the helper");
	if (access(gpuprobe_bin, X_OK)) {
		L("iOS 4's swap: not recorded (gpuprobe isn't there)\n");
		return;
	}
	argv[0] = gpuprobe_bin, argv[1] = "swap", argv[2] = NULL;
	st = run_capture(argv, 10, buf, sizeof buf);
	for (l = buf; (l = strstr(l, "swapmsg ")); l += 8)
		if (l == buf || l[-1] == '\n') n++;
	if (calm_get()) L("the light: %s (calm, 0.1.161)\n", calm_light(buf, sizeof buf) ? "made weaker" : "as it was");
	if ((fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) {
		L("iOS 4's swap: can't write it (%s)\n", strerror(errno));
		return;
	}
	(void)fchmod(fd, 0644); /* (SpringBoard, as mobile, reads it) */
	if (write_all(fd, buf, strlen(buf))) L("iOS 4's swap: can't write it all (%s)\n", strerror(errno));
	close(fd);
	L("iOS 4's swap: %d calls recorded (gpuprobe: %s%d)\n", n, st == -2 ? "stopped after 10 s, " : st == -1 ? "not run, " : "", st);
	for (l = buf; *l; l = e + 1) { /* its other lines */
		if (!(e = strchr(l, '\n'))) break;
		if (strncmp(l, "swapmsg ", 8) && e - l < 300) L("  %.*s\n", (int)(e - l), l);
	}
}

/* 0.1.81: the graphics chip test while iOS 3 runs ("gpuprobe gputest", an iOS 4 program: go's watcher is one, outside
 * iOS 3's folder). On its own (a child of the watcher), so the watcher keeps watching iOS 3 even if the test hangs.
 * Its lines go in gpulog, for the report; the boot log says when it started and ended */
static void gpu_test(long el, long sb_up) {
	static char buf[16384];
	const char *argv[3];
	char head[200], *l;
	int st, fd, n;
	if (access(gpuprobe_bin, X_OK)) {
		L("%5ld gpu test: not run (gpuprobe isn't there)\n", el);
		return;
	}
#ifndef TEST
	{
		pid_t c = fork();
		if (c < 0) {
			L("%5ld gpu test: not run (fork: %s)\n", el, strerror(errno));
			return;
		}
		if (c > 0) return; /* (the watcher: it's reaped when the watcher ends) */
	}
#endif
	L("%5ld gpu test: started\n", el);
	if (logfd >= 0) fsync(logfd);
	argv[0] = gpuprobe_bin, argv[1] = "gputest", argv[2] = NULL;
	buf[0] = 0;
	st = run_capture(argv, 25, buf, sizeof buf);
	{ /* (0.1.82) then what the context asks of a drawable: on its own, as it may stop */
		static char b2[8192];
		const char *a2[4];
		int s2;
		size_t used = strlen(buf);
		a2[0] = gpuprobe_bin, a2[1] = "gputest", a2[2] = "drawable", a2[3] = NULL;
		b2[0] = 0;
		s2 = run_capture(a2, 15, b2, sizeof b2);
		snprintf(buf + used, sizeof buf - used, "%s(gputest drawable: %s%d)\n", b2, s2 == -2 ? "stopped after 15 s, " : s2 == -1 ? "not run, " : "", s2);
	}
	if (sb_up >= 0) n = snprintf(head, sizeof head, "after %ld s of iOS 3 (its home screen up %ld s)", el, sb_up);
	else n = snprintf(head, sizeof head, "after %ld s of iOS 3 (its home screen not up)", el);
	n += snprintf(head + n, sizeof head - (size_t)n, "; gpuprobe: %s%d\n", st == -2 ? "stopped after 25 s, " : st == -1 ? "not run, " : "", st);
	if ((fd = open(gpulog, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) {
		(void)write_all(fd, head, (size_t)n);
		(void)write_all(fd, buf, strlen(buf));
		fsync(fd);
		close(fd);
	}
	l = strstr(buf, "gt the chip draws: ");
	L("%5ld gpu test: ended (%d)%s%.*s\n", el, st, l ? ": " : "", l ? (int)strcspn(l + 3, "\n") : 0, l ? l + 3 : "");
	if (logfd >= 0) fsync(logfd);
#ifndef TEST
	_exit(0);
#endif
}

static void W_scrubbed(const char *text, const char *pre);

/* 0.1.33: iOS 4's swap as go recorded it (SCR_SWAP): its calls (when: their number, their words), gpuprobe's lines */
static void W_swap(void) {
	static char sw[1 << 16];
	static const char *const when_s[4] = {"before it", "SwapBegin's", "SwapSetLayer's", "SwapEnd's"};
	char p[1100], line[1200], *l, *e;
	size_t k = 0;
	int n = 0;
	if (in3(p, sizeof p, SCR_SWAP) || read_file(p, sw, sizeof sw) < 0) {
		WF("iOS 4's swap, recorded at go: none\n");
		return;
	}
	for (l = sw; *l; l = e ? e + 1 : l + strlen(l)) {
		e = strchr(l, '\n');
		if (!strncmp(l, "swapmsg ", 8)) {
			char *x;
			long when = strtol(l + 8, &x, 10), id = strtol(x, &x, 10);
			unsigned long sel = strtoul(x, &x, 16);
			int words = 1;
			while (x < (e ? e : l + strlen(l)) && *x == ' ') {
				char *y;
				(void)strtoul(x, &y, 16);
				if (y == x) break;
				words++, x = y;
			}
			n++;
			if (k < sizeof line - 80)
				k += (size_t)snprintf(line + k, sizeof line - k, "%s%s call %lu%s (%d words)", k ? ", " : "",
				                      when >= 0 && when <= 3 ? when_s[when] : "?", sel, id == 2865 ? "" : id == 2866 ? " [2866]" : " [?]", words);
		}
		if (!e) break;
	}
	WF("iOS 4's swap, recorded at go: %d calls%s%s\n", n, n ? ": " : "", line);
	for (l = sw; *l; l = e + 1) { /* gpuprobe's other lines */
		char t[400];
		if (!(e = strchr(l, '\n'))) break;
		if (strncmp(l, "swapmsg ", 8) && e - l < (long)sizeof t) {
			memcpy(t, l, (size_t)(e - l));
			t[e - l] = 0;
			W_scrubbed(t, "  ");
		}
	}
}

/* a text's lines, each scrubbed, with a prefix */
static void W_scrubbed(const char *text, const char *pre) {
	char line[1300], clean[1400];
	const char *s = text, *e;
	while (s && *s) {
		size_t n;
		e = strchr(s, '\n');
		n = e ? (size_t)(e - s) : strlen(s);
		if (n > sizeof line - 1) n = sizeof line - 1;
		memcpy(line, s, n);
		line[n] = 0;
		scrub(line, n, clean, sizeof clean);
		WF("%s%s\n", pre, clean);
		s = e ? e + 1 : NULL;
	}
}

/* a string value in an Info.plist: XML read here; binary (bplist) through CoreFoundation (dlopen) */
static int plist_str(const char *path, const char *key, char *out, size_t cap) {
	static char buf[65536];
	char want[160];
	const char *p, *v, *e;
	long n = 0;
	int fd = open(path, O_RDONLY);
	out[0] = 0;
	if (fd < 0) return -1;
	while (n < (long)sizeof buf - 1) { /* (not read_file: it drops zero bytes, and a binary plist has them) */
		ssize_t r = read(fd, buf + n, sizeof buf - 1 - (size_t)n);
		if (r < 0 && errno == EINTR) continue;
		if (r <= 0) break;
		n += (long)r;
	}
	close(fd);
	if (n <= 0) return -1;
	if (n >= 8 && !memcmp(buf, "bplist00", 8)) {
#ifdef TEST
		return -1;
#else
		static void *cf;
		static const void *(*mkdata)(const void *, const void *, long), *(*plist)(const void *, const void *, unsigned long, const void **),
		    *(*get)(const void *, const void *), *(*mkstr)(const void *, const char *, unsigned int);
		static unsigned long (*tid)(const void *), (*str_tid)(void), (*dict_tid)(void);
		static unsigned char (*getstr)(const void *, char *, long, unsigned int);
		static void (*rel)(const void *);
		const void *d, *pl, *k, *val;
		int ok = -1;
		if (!cf && (cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY))) {
			mkdata = (const void *(*)(const void *, const void *, long))dlsym(cf, "CFDataCreate");
			plist = (const void *(*)(const void *, const void *, unsigned long, const void **))dlsym(cf, "CFPropertyListCreateFromXMLData");
			get = (const void *(*)(const void *, const void *))dlsym(cf, "CFDictionaryGetValue");
			mkstr = (const void *(*)(const void *, const char *, unsigned int))dlsym(cf, "CFStringCreateWithCString");
			tid = (unsigned long (*)(const void *))dlsym(cf, "CFGetTypeID");
			str_tid = (unsigned long (*)(void))dlsym(cf, "CFStringGetTypeID");
			dict_tid = (unsigned long (*)(void))dlsym(cf, "CFDictionaryGetTypeID");
			getstr = (unsigned char (*)(const void *, char *, long, unsigned int))dlsym(cf, "CFStringGetCString");
			rel = (void (*)(const void *))dlsym(cf, "CFRelease");
		}
		if (!mkdata || !plist || !get || !mkstr || !tid || !str_tid || !dict_tid || !getstr || !rel) return -1;
		if (!(d = mkdata(NULL, buf, n))) return -1;
		pl = plist(NULL, d, 0, NULL);
		rel(d);
		if (!pl) return -1;
		if (tid(pl) == dict_tid() && (k = mkstr(NULL, key, 0x08000100u))) {
			if ((val = get(pl, k)) && tid(val) == str_tid() && getstr(val, out, (long)cap, 0x08000100u)) ok = 0;
			rel(k);
		}
		rel(pl);
		return ok;
#endif
	}
	buf[n < (long)sizeof buf ? n : (long)sizeof buf - 1] = 0;
	snprintf(want, sizeof want, "<key>%s</key>", key);
	if (!(p = strstr(buf, want))) return -1;
	p += strlen(want);
	while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
	if (strncmp(p, "<string>", 8)) return -1;
	v = p + 8;
	if (!(e = strstr(v, "</string>"))) return -1;
	snprintf(out, cap, "%.*s", (int)(e - v), v);
	return 0;
}

static void W_versions(const char *who, int ios3) {
	static const char *const bundles[] = {"/System/Library/Extensions/IMGSGX535GLDriver.bundle", "/System/Library/Frameworks/OpenGLES.framework",
	                                      "/System/Library/Frameworks/OpenGLES.framework/GLEngine.bundle", NULL};
	static const char *const keys[] = {"CFBundleVersion", "CFBundleShortVersionString", NULL};
	char p[1100], rel[600], v[200], clean[300];
	int i, k, any;
	for (i = 0; bundles[i]; i++) {
		const char *nm = strrchr(bundles[i], '/') + 1;
		snprintf(rel, sizeof rel, "%s/Info.plist", bundles[i]);
		if (ios3 ? in3(p, sizeof p, rel) : in4(p, sizeof p, rel)) continue;
		WF("%s %s:", who, nm);
		for (any = 0, k = 0; keys[k]; k++)
			if (!plist_str(p, keys[k], v, sizeof v)) {
				scrub(v, strlen(v), clean, sizeof clean);
				WF(" %s %s", keys[k] + 8, clean), any = 1; /* (without "CFBundle") */
			}
		if (!any && access(p, F_OK)) { /* the folder, or only its Info.plist? */
			char *sl = strrchr(p, '/');
			*sl = 0;
			WF("%s\n", access(p, F_OK) ? " not there" : " no Info.plist");
		} else WF("%s\n", any ? "" : " (can't read its Info.plist)");
	}
}

static int name_cmp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

/* a folder's names (sorted; folders with "/", files with their size), and the names in its folders (depth: how
 * many levels more) */
static void W_dirnames(const char *title, const char *path, int depth) {
	static char names[200][256]; /* (used again by the calls for the folders: those are copied first) */
	char *idx[200], sub[1300], line[1400], dirs[32][256], t[700];
	struct dirent *de;
	struct stat st;
	DIR *d = opendir(path);
	int n = 0, i, nd = 0;
	size_t l;
	if (!d) {
		WF("%s: not there\n", title);
		return;
	}
	while ((de = readdir(d)) && n < 200)
		if (de->d_name[0] != '.') snprintf(names[n], sizeof names[n], "%s", de->d_name), idx[n] = names[n], n++;
	closedir(d);
	qsort(idx, (size_t)n, sizeof *idx, name_cmp);
	l = (size_t)snprintf(line, sizeof line, "%s:", title);
	for (i = 0; i < n && l < sizeof line - 2; i++) {
		snprintf(sub, sizeof sub, "%s/%s", path, idx[i]);
		if (lstat(sub, &st)) continue;
		if (S_ISDIR(st.st_mode)) {
			l += (size_t)snprintf(line + l, sizeof line - l, " %s/", idx[i]);
			if (depth > 0 && nd < 32) snprintf(dirs[nd++], sizeof dirs[0], "%s", idx[i]);
		} else
			l += (size_t)snprintf(line + l, sizeof line - l, " %s (%lld KB)", idx[i], (long long)((st.st_size + 1023) >> 10));
	}
	if (!n) snprintf(line + l, sizeof line - l, " (empty)");
	WF("%s\n", line);
	for (i = 0; i < nd; i++) {
		snprintf(t, sizeof t, "  %s", dirs[i]);
		snprintf(sub, sizeof sub, "%s/%s", path, dirs[i]);
		W_dirnames(t, sub, depth - 1);
	}
}

#ifdef TEST
static void W_sgx_props(void) { WF("(a test: no IOKit)\n"); }
#else
/* the chip's part in the kernel (IOAcceleratorES: SGXDriver): its properties, one level deep */
static void W_sgx_props(void) {
	typedef unsigned int ioo;
	void *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY),
	     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY);
	ioo (*first)(unsigned int, const void *);
	const void *(*matching)(const char *);
	int (*props)(ioo, const void **, const void *, unsigned int), (*rel)(ioo), (*klass)(ioo, char *);
	long (*count)(const void *);
	void (*keys_vals)(const void *, const void **, const void **), (*cfrel)(const void *);
	unsigned long (*tid)(const void *), str_t, num_t, bool_t, data_t, dict_t, arr_t;
	unsigned char (*getstr)(const void *, char *, long, unsigned int), (*numval)(const void *, int, void *), (*boolval)(const void *);
	long (*dlen)(const void *), (*alen)(const void *);
	const unsigned char *(*dbytes)(const void *);
	unsigned long (*t_str)(void), (*t_num)(void), (*t_bool)(void), (*t_data)(void), (*t_dict)(void), (*t_arr)(void);
	const void *d = NULL, *ks[256], *vs[256]; /* (CFDictionaryGetKeysAndValues fills them all: checked below) */
	ioo s;
	char c[128];
	long n, i;
	if (!io || !cf || !(first = (ioo(*)(unsigned int, const void *))dlsym(io, "IOServiceGetMatchingService")) ||
	    !(matching = (const void *(*)(const char *))dlsym(io, "IOServiceMatching")) ||
	    !(props = (int (*)(ioo, const void **, const void *, unsigned int))dlsym(io, "IORegistryEntryCreateCFProperties")) ||
	    !(rel = (int (*)(ioo))dlsym(io, "IOObjectRelease")) || !(klass = (int (*)(ioo, char *))dlsym(io, "IOObjectGetClass")) ||
	    !(count = (long (*)(const void *))dlsym(cf, "CFDictionaryGetCount")) ||
	    !(keys_vals = (void (*)(const void *, const void **, const void **))dlsym(cf, "CFDictionaryGetKeysAndValues")) ||
	    !(cfrel = (void (*)(const void *))dlsym(cf, "CFRelease")) || !(tid = (unsigned long (*)(const void *))dlsym(cf, "CFGetTypeID")) ||
	    !(getstr = (unsigned char (*)(const void *, char *, long, unsigned int))dlsym(cf, "CFStringGetCString")) ||
	    !(numval = (unsigned char (*)(const void *, int, void *))dlsym(cf, "CFNumberGetValue")) ||
	    !(boolval = (unsigned char (*)(const void *))dlsym(cf, "CFBooleanGetValue")) || !(dlen = (long (*)(const void *))dlsym(cf, "CFDataGetLength")) ||
	    !(dbytes = (const unsigned char *(*)(const void *))dlsym(cf, "CFDataGetBytePtr")) ||
	    !(alen = (long (*)(const void *))dlsym(cf, "CFArrayGetCount")) || !(t_str = (unsigned long (*)(void))dlsym(cf, "CFStringGetTypeID")) ||
	    !(t_num = (unsigned long (*)(void))dlsym(cf, "CFNumberGetTypeID")) || !(t_bool = (unsigned long (*)(void))dlsym(cf, "CFBooleanGetTypeID")) ||
	    !(t_data = (unsigned long (*)(void))dlsym(cf, "CFDataGetTypeID")) || !(t_dict = (unsigned long (*)(void))dlsym(cf, "CFDictionaryGetTypeID")) ||
	    !(t_arr = (unsigned long (*)(void))dlsym(cf, "CFArrayGetTypeID"))) {
		WF("(can't use IOKit)\n");
		return;
	}
	str_t = t_str(), num_t = t_num(), bool_t = t_bool(), data_t = t_data(), dict_t = t_dict(), arr_t = t_arr();
	if (!(s = first(0, matching("IOAcceleratorES")))) {
		WF("(no IOAcceleratorES)\n");
		return;
	}
	if (klass(s, c)) snprintf(c, sizeof c, "?");
	if (props(s, &d, NULL, 0) || !d) {
		WF("%s: (can't read its properties)\n", c);
		rel(s);
		return;
	}
	n = count(d);
	WF("%s: %ld properties%s\n", c, n, n > 64 ? " (the first 64)" : "");
	if (n > 256) {
		cfrel(d);
		rel(s);
		return;
	}
	keys_vals(d, ks, vs);
	for (i = 0; i < n && i < 64; i++) {
		char k[128], v[300], line[500], clean[600];
		unsigned long t = tid(vs[i]);
		long long x = 0;
		if (tid(ks[i]) != str_t || !getstr(ks[i], k, sizeof k, 0x08000100u)) continue;
		if (t == str_t) {
			if (!getstr(vs[i], v, sizeof v, 0x08000100u)) snprintf(v, sizeof v, "(text)");
		} else if (t == num_t) {
			numval(vs[i], 4 /* SInt64 */, &x);
			snprintf(v, sizeof v, "%lld (0x%llx)", x, (unsigned long long)x);
		} else if (t == bool_t) snprintf(v, sizeof v, "%s", boolval(vs[i]) ? "yes" : "no");
		else if (t == data_t) {
			long dl = dlen(vs[i]), j;
			size_t l = (size_t)snprintf(v, sizeof v, "data, %ld bytes", dl);
			if (dl <= 16) { /* small ones: the bytes */
				const unsigned char *b = dbytes(vs[i]);
				l += (size_t)snprintf(v + l, sizeof v - l, ":");
				for (j = 0; b && j < dl && l + 4 < sizeof v; j++) l += (size_t)snprintf(v + l, sizeof v - l, " %02x", b[j]);
			}
		} else if (t == dict_t) {
			const void *k2[32], *v2[32];
			long n2 = count(vs[i]), j;
			size_t l = (size_t)snprintf(v, sizeof v, "{%ld:", n2);
			if (n2 <= 32) {
				keys_vals(vs[i], k2, v2);
				for (j = 0; j < n2 && l + 40 < sizeof v; j++) {
					char kk[64];
					long long y = 0;
					if (tid(k2[j]) != str_t || !getstr(k2[j], kk, sizeof kk, 0x08000100u)) continue;
					if (tid(v2[j]) == num_t && numval(v2[j], 4, &y)) l += (size_t)snprintf(v + l, sizeof v - l, " %s=%lld", kk, y);
					else l += (size_t)snprintf(v + l, sizeof v - l, " %s", kk);
				}
			}
			if (l < sizeof v - 2) snprintf(v + l, sizeof v - l, "}");
		} else if (t == arr_t) snprintf(v, sizeof v, "(%ld items)", alen(vs[i]));
		else snprintf(v, sizeof v, "(?)");
		snprintf(line, sizeof line, "  %s = %s", k, v);
		scrub(line, strlen(line), clean, sizeof clean);
		WF("%s\n", clean);
	}
	cfrel(d);
	rel(s);
}
#endif

/* the helper's notes with key (": gpu ", ": screen: ") near their start, each once (the same but for its "SB <s>: ": from
 * SpringBoard's later starts, not shown again), at most cap: how many shown */
static int W_notes(const char *buf, const char *key, int cap) {
	static uint32_t seen_h[1024]; /* (0.1.32) the lines shown, without their "SB <s>: " */
	char l[1300], t[1300];
	const char *s, *e;
	int n = 0, same = 0, more = 0;
	memset(seen_h, 0, sizeof seen_h);
	for (s = buf; s && *s; s = e ? e + 1 : NULL) {
		const char *c;
		size_t len;
		e = strchr(s, '\n');
		len = e ? (size_t)(e - s) : strlen(s);
		if (len > sizeof l - 1) len = sizeof l - 1;
		memcpy(l, s, len);
		l[len] = 0;
		if ((c = strstr(l, key)) && c - l < 12) {
			uint32_t h = 2166136261u, j;
			const char *q;
			for (q = c + 2; *q; q++) h = (h ^ (unsigned char)*q) * 16777619u;
			if (!h) h = 1;
			for (j = h & 1023; seen_h[j] && seen_h[j] != h; j = (j + 1) & 1023) /* never full: 240 of 1024 at most */
				;
			if (seen_h[j] == h) {
				same++;
				continue;
			}
			if (n >= cap) { /* (0.1.34: counted, not shown; not in seen_h, which keeps cap lines at most) */
				more++;
				continue;
			}
			seen_h[j] = h;
			scrub(l, len, t, sizeof t);
			WF("%s\n", t);
			n++;
		}
	}
	if (same) WF("(%d more the same as one above, from SpringBoard's later starts: not shown again)\n", same);
	if (more) WF("(%d more not shown here)\n", more);
	return n;
}

/* (0.1.167) gpuprobe pace's lines, the functions' names after the addresses */
static void W_pace(char *s) {
	uint32_t a[12];
	char fn[400];
	size_t tl;
	int j, n;
	while (*s) {
		char *nl = strchr(s, '\n');
		if (nl) *nl = 0;
		n = hl_frames(s, &tl, a, 12);
		WF("%s\n", s);
		for (j = 0; j < n; j++) {
			frame_name(a[j], fn, sizeof fn);
			WF("       ^ %s\n", fn);
		}
		if (!nl) break;
		s = nl + 1;
	}
}

static void W_paces(void) {
	{ /* (0.1.164) */
		static char pb[24001];
		int pn = read_file(pacelog, pb, sizeof pb);
		if (pn > 0) {
			WF("\n== iOS 3's redraws, and who else redraws, last start (0.1.168) ==\n");
			WF("(gpuprobe did them. So the helper's notes say \"not swapped\": that's meant to be, nothing stopped)\n");
			W_pace(pb);
		}
	}
}

static void W_gpu(int inside) {
	static char buf[1 << 20];
	static char probe[96 << 10];
	char p[1100], mk[64];
	const char *argv[2];
	int st = 0, got = 0;
	char *pm, *ps, *g, *ge;
	WF("\n========== the graphics chip ==========\n");
	WF("(iOS 3's driver says it's version 2, iOS 4's kernel wants 7 (\"Mismatched client version\"): the helper changes it, 0.1.30. Its drawing context, one number in iOS 3, 80 bytes to the shared part in iOS 4: sent iOS 4's way, 0.1.31.1. What each driver sends the chip's part, word by word; and the picture memory, IOSurfaceRoot, 0.1.32; the screen's own parts' too, and what OpenGL ES tells CoreAnimation (\"gpu gl\"), 0.1.32 (2))\n");
	WF("\n-- iOS 4's graphics chip, used from iOS 4 while iOS 3 ran (gpuprobe gputest, last start, 0.1.81) --\n");
	if (read_file(gpulog, buf, sizeof buf) < 0) WF("(none: no start since 0.1.81, or iOS 3 wasn't up long enough)\n");
	else W_scrubbed(buf, "");
	WF("\n-- iOS 3's driver (the helper's notes, last start) --\n");
	if (inside && !in3(p, sizeof p, OUT3) && read_file(p, buf, sizeof buf) >= 0) got = 1;
	if (!got) WF("(none)\n");
	else if (!W_notes(buf, ": gpu ", 240)) WF("(none: the helper wrote none, or it was before 0.1.29)\n");
	/* 0.1.32 (2): the helper's own drawing of the screen, in a section of its own (the all in 1 keeps it) */
	WF("\n== the screen, drawn by the helper with the main chip (last start) ==\n");
	WF("(0.1.32: when nothing has opened the screen 25 s after SpringBoard started, the helper draws SpringBoard's windows itself, with the main chip, not the graphics chip. 0.1.33: it draws in the screen's own picture memory, found the iOS 4 way, and shows it with iOS 4's own swap, recorded at go. 0.1.34: then it turns the screen's light on, to iOS 4's level at go, and checks it at pictures 5, 10, 20 and 40; it looks at its own picture (how much of it isn't black, and whether it got to the screen's memory), and while SpringBoard's windows draw nothing it shows color bars instead. Its mark in iOS 3 (%s): \"drawing\" while it starts and draws its first pictures, \"swap\" while it puts one on the screen, \"light\" while it sets the light, \"ok\" after them; \"drawing\" at a start: SpringBoard stopped while it drew, so it doesn't draw again until the next go, which empties it; \" noswap\": SpringBoard stopped in a swap, so it doesn't swap again in that start; \" nolight\": it stopped while the helper set the light, so the helper leaves the light alone in that start)\n", SCR_MARK);
	if (!got) WF("(none)\n");
	else if (!W_notes(buf, ": screen: ", 230)) WF("(none: the helper didn't start drawing it, or it's older than 0.1.32 (2))\n");
	if (inside && !in3(p, sizeof p, SCR_MARK) && read_file(p, mk, sizeof mk) > 0) {
		mk[strcspn(mk, "\n")] = 0;
		WF("its mark now: %s\n", mk);
	} else if (inside)
		WF("its mark now: empty (it didn't draw), or none\n");
	if (inside) W_swap(); /* (0.1.33) */
	WF("\n-- what iOS 3 set in the kernel's parts (the helper notes the first 40 of each program's start, and 40 more of the screen's light, 0.1.35; iOS 3 sets the screen's light this way, 0.1.34) --\n");
	if (!got) WF("(none)\n");
	else if (!W_notes(buf, ": set properties of ", 140)) WF("(none: iOS 3 set none, or the helper is older than 0.1.34)\n");
	argv[0] = gpuprobe_bin, argv[1] = NULL;
	probe[0] = 0;
	if (!access(gpuprobe_bin, X_OK)) st = run_capture(argv, 20, probe, sizeof probe);
	/* 0.1.32 (2): iOS 4's own screen and OpenGL ES's limits: its screen part, and its "gpu gl" lines (in its driver part
	 * too) */
	WF("\n== iOS 4's own screen and OpenGL ES limits, now (gpuprobe: their sizes, never what the screen shows) ==\n");
	for (g = probe; (g = strstr(g, "gpu gl: ")); g = ge) {
		ge = strchr(g, '\n');
		if (g == probe || g[-1] == '\n') {
			char l[300];
			size_t n = ge ? (size_t)(ge - g) : strlen(g);
			if (n > sizeof l - 1) n = sizeof l - 1;
			memcpy(l, g, n);
			l[n] = 0;
			W_scrubbed(l, "");
		}
		if (!ge) break;
	}
	{ /* (0.1.72) iOS 4's own picture (call 8) and the chip's memories after it, for all in 1 (in its driver part too) */
		static const char *const keys[] = {"SGXDriver 8 ", "a picture of its own", "gpu memory ", "cleared once", NULL};
		const char *q = probe;
		while (*q) {
			const char *qe = strchr(q, '\n');
			size_t n = qe ? (size_t)(qe - q) : strlen(q);
			char l[800];
			int k, hit = 0;
			if (n > sizeof l - 1) n = sizeof l - 1;
			memcpy(l, q, n);
			l[n] = 0;
			for (k = 0; keys[k]; k++) hit |= strstr(l, keys[k]) != NULL;
			if (hit) W_scrubbed(l, "");
			if (!qe) break;
			q = qe + 1;
		}
	}
	if ((ps = strstr(probe, "-- the screen (IOMobileFramebuffer)"))) {
		W_scrubbed(ps, "");
		*ps = 0;
	} else
		WF("(no screen part: gpuprobe isn't there, or it's older than 0.1.32 (2))\n");
	/* 0.1.32: its picture memory part, in a section of its own (the all in 1 keeps it) */
	WF("\n== iOS 4's own picture memory, now (gpuprobe: a 16x16 one, nothing on the screen) ==\n");
	WF("(iOS 3's IOSurface asks for IOCoreSurfaceRoot, which iOS 4 calls IOSurfaceRoot: the helper gives it that. iOS 3's messages to it are with the graphics chip's above: \"gpu call IOSurfaceRoot\")\n");
	if ((pm = strstr(probe, "-- the picture memory (IOSurface) --"))) {
		W_scrubbed(pm, "");
		*pm = 0;
	} else
		WF("(none: gpuprobe isn't there, or it's older than 0.1.32)\n");
	WF("\n== iOS 4's own graphics driver, now (gpuprobe: an OpenGL ES start, nothing on the screen) ==\n");
	if (access(gpuprobe_bin, X_OK)) WF("(gpuprobe isn't there)\n");
	else {
		W_scrubbed(probe, "");
		if (st == -2) WF("(stopped after 20 s)\n");
		else if (st) WF("(gpuprobe ended: %d)\n", st);
	}
	WF("\n-- the drivers' versions --\n");
	if (inside) W_versions("iOS 3", 1);
	W_versions("iOS 4", 0);
	WF("\n-- their files (names) --\n");
	if (inside && !in3(p, sizeof p, "/System/Library/Extensions")) W_dirnames("iOS 3 /System/Library/Extensions", p, 1);
	if (inside && !in3(p, sizeof p, "/System/Library/Frameworks/OpenGLES.framework")) W_dirnames("iOS 3 OpenGLES.framework", p, 1);
	if (!in4(p, sizeof p, "/System/Library/Extensions")) W_dirnames("iOS 4 /System/Library/Extensions", p, 1);
	if (!in4(p, sizeof p, "/System/Library/Frameworks/OpenGLES.framework")) W_dirnames("iOS 4 OpenGLES.framework", p, 1);
	WF("\n-- the chip's part in the kernel (iOS 4's), its properties --\n");
	W_sgx_props();
}

static void W_pod(void) { /* (0.1.169) the iPod, (0.1.178) Linux: the tests, and the last start */
	static const char *const f[5][2] = {{"test.txt", "its tests"}, {"trace.txt", "its steps"}, {"boot.txt", "its last start"}, {"run.txt", "what it did, last start"}, {"show.txt", "its screen, last start"}};
	static char t[60001];
	char q[1100];
	int i, k;
	for (k = 0; k < 2; k++) for (i = 0; i < 5; i++) {
#ifdef TEST
		snprintf(q, sizeof q, "%s/%s/%s", inst_var ? inst_var : "/nowhere", k ? "linux" : "ipod", f[i][0]);
#else
		snprintf(q, sizeof q, "/private/var/%s/%s", k ? "linux" : "ipod", f[i][0]);
#endif
		if (read_file(q, t, sizeof t) > 0) WF("\n== %s: %s (0.1.%d) ==\n", k ? "Linux" : "the iPod", f[i][1], k ? 178 : 174), WA(t, strlen(t));
	}
}
static void web_text(const char *head, int inside) {
	static char big[300000];
	char p[1100], now[32], boot[32] = "?";
	time_t bt = boot_time();
	stamp(now, sizeof now, time(NULL));
	if (bt) stamp(boot, sizeof boot, bt);
	WA(head, strlen(head));
	WF("now: %s, iOS 4 started: %s\n", now, boot);
	WA(sum, sum_len);
	WA(rep, rep_len);
	{ /* (0.1.155) */
		static char t[26000];
		if (read_file(nostart, t, sizeof t) > 0) WF("\n== the last try, it didn't start ==\n"), WA(t, strlen(t)), WA("\n", 1);
	}
	if (os2 && !os1) { /* (0.1.157) */
		static char t[26000];
		if (read_file(ios2go, t, sizeof t) > 0) WF("\n== iOS 2's crashes, last start (go2) ==\n"), WA(t, strlen(t)), WA("\n", 1);
	}
	W_pod(); /* (0.1.169) */
	W_gpu(inside); /* the newest problem first (0.1.29) */
	if (inside) { /* the most important first */
		WF("\n========== SpringBoard ==========\n");
		W_stacks();
		W_ios1();
		W_stuck();
		W_helper();
		W_crashes();
	}
	W_paces(); /* (after SpringBoard's part, which opens the libraries the names are in) */
	W_display();
	if (inside) W_ways();
	WF("\n========== the logs ==========\n");
	if (inside) {
		struct stat st;
		const char *t = "== what iOS 3's programs printed (stdout, stderr) ==";
		if (in3(p, sizeof p, OUT3) || stat(p, &st)) W_lines(t, NULL, 0, 0, 0);
		else if (st.st_size < 98304) W_lines(t, read_file(p, big, 98304) < 0 ? NULL : big, 150, 250, 0);
		else {
			W_lines("== what iOS 3's programs printed, the start ==", read_file(p, big, 49152) < 0 ? NULL : big, 150, 0, 0);
			W_lines("== what iOS 3's programs printed, the end ==", read_tail(p, big, 98304) < 0 ? NULL : big, 0, 250, 0);
			W_problems("== what they printed, problems only, each once ==", read_tail(p, big, sizeof big) < 0 ? NULL : big, 0,
			           150);
		}
		if (in3(p, sizeof p, "/private/var/log/syslog") || stat(p, &st)) W_lines("== iOS 3 syslog ==", NULL, 0, 0, 1);
		else W_lines("== iOS 3 syslog, the end ==", read_tail(p, big, 65536) < 0 ? NULL : big, 0, 150, 1);
		if (!stat(p, &st) && st.st_size > 0)
			W_problems("== iOS 3 syslog, problems only, each once (the last start) ==",
			           read_since(p, syslog_from(), big, sizeof big) < 0 ? NULL : big, 1, 120);
	}
	W_lines("== boot log (ios3_boot go), last start ==", read_file(bootlog, big, sizeof big) < 0 ? NULL : big, 100, 300, 0);
	W_kmsg("== kernel messages, saved during the last start ==", read_file(kmsglog, big, sizeof big) < 0 ? NULL : big, 120);
	W_kmsg("== kernel messages now (iOS 4, since it started) ==", kmsg_now(big, sizeof big) < 0 ? NULL : big, 60);
	W_panics();
	W_lines("== the last update (ios3_boot updates itself) ==", read_tail(upd_log, big, 16384) < 0 ? NULL : big, 0, 80, 0);
	W_lines("== boot log, the start before ==", read_tail(bootlog_old, big, 8192) < 0 ? NULL : big, 0, 30, 0);
	if (!inside)
		WF("\n(couldn't look inside #5: no iOS 3 logs)\n");
	else {
		W_changed();
		W_dir("== iOS 3's /var/log ==", "/private/var/log");
	}
	WF("\n== end ==\n");
}

/* ---------- all in 1 (0.1.29.1): the report packed to fit one chat message ---------- */

/* The chat takes 20,000 letters a message (the parts are 15,000 each). All in 1 is the report gzipped, then in
 * base64 (it looks like random letters), with its sections in order of how much they help, as many as fit in
 * ALL1_MAX letters; its first line names the ones left out (they're in the parts). zlib is iOS 4's own (dlopen):
 * nothing new is linked */
static const char *wkind = "web"; /* web: the report; map: the window server's code (ios3_boot map) */
#define ALL1_MAX    18400
#define ALL1_CHUNKS 64
static char *all1;      /* the text for the all in 1 box (NULL: none) */
static size_t all1_len;
static int (*z_init)(z_stream *, int, int, int, int, int, const char *, int), (*z_defl)(z_stream *, int), (*z_end)(z_stream *);

static int z_load(void) {
	static int tried;
	void *z;
	if (!tried) {
		tried = 1;
#ifdef TEST
		z = dlopen("libz.so.1", RTLD_LAZY);
#else
		if (!(z = dlopen("/usr/lib/libz.1.dylib", RTLD_LAZY))) z = dlopen("/usr/lib/libz.dylib", RTLD_LAZY);
#endif
		if (z) {
			z_init = (int (*)(z_stream *, int, int, int, int, int, const char *, int))dlsym(z, "deflateInit2_");
			z_defl = (int (*)(z_stream *, int))dlsym(z, "deflate");
			z_end = (int (*)(z_stream *))dlsym(z, "deflateEnd");
		}
	}
	return z_init && z_defl && z_end ? 0 : -1;
}

/* the text gzipped into out: its size, or -1 if it needs more than cap bytes */
static long gzip_to(const char *t, size_t len, unsigned char *out, size_t cap) {
	z_stream z;
	long n = -1;
	memset(&z, 0, sizeof z);
	if (z_init(&z, 9, Z_DEFLATED, 15 + 16 /* gzip */, 9, Z_DEFAULT_STRATEGY, "1.2.3", (int)sizeof z) != Z_OK) return -1;
	z.next_in = (unsigned char *)(uintptr_t)t, z.avail_in = (unsigned)len;
	z.next_out = out, z.avail_out = (unsigned)cap;
	if (z_defl(&z, Z_FINISH) == Z_STREAM_END) n = (long)(cap - z.avail_out);
	z_end(&z);
	return n;
}

static size_t b64(const unsigned char *in, size_t n, char *out) {
	static const char a[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t i, o = 0;
	for (i = 0; i + 2 < n; i += 3) {
		unsigned v = (unsigned)in[i] << 16 | (unsigned)in[i + 1] << 8 | in[i + 2];
		out[o++] = a[v >> 18], out[o++] = a[v >> 12 & 63], out[o++] = a[v >> 6 & 63], out[o++] = a[v & 63];
	}
	if (i < n) {
		unsigned v = (unsigned)in[i] << 16 | (i + 1 < n ? (unsigned)in[i + 1] << 8 : 0u);
		out[o++] = a[v >> 18], out[o++] = a[v >> 12 & 63], out[o++] = i + 1 < n ? a[v >> 6 & 63] : '=', out[o++] = '=';
	}
	out[o] = 0;
	return o;
}

/* the report's sections, in the order they go in (the summary, before them all, first); a title: a line's start */
static const struct {
	const char *pre, *name; /* name: for the list of what's left out (NULL: a title line only) */
} all1_sec[] = {{"== the iPod", "the iPod"}, /* (0.1.172: the first) */
                {"== Linux: ", "Linux"}, /* (0.1.181: it was stuck to the iPod's) */
                {"== the last try", "the last try"}, /* (0.1.155) */
                {"== iOS 3's redraws", "iOS 3's redraws"}, /* (0.1.164) */
                {"== iOS 2's crashes", "iOS 2's crashes"}, /* (0.1.157) */
                {"== iOS 1's screen", "iOS 1's screen"}, /* (0.1.152: these were stuck to the section before them, so left out with it) */
                {"== iOS 1: what our helper saw", "iOS 1's helper"},
                {"== iOS 1 tests: its last start", "where iOS 1 stopped"}, /* (0.1.181: left out of the last report) */
                {"== iOS 1 tests", "iOS 1 tests"},
                {"== apps that got stuck", "stuck apps"},
                {"========== the graphics chip", "graphics chip"},
                {"== the screen, drawn by the helper", "the helper's screen"},
                {"== iOS 4's own screen and OpenGL ES limits", "iOS 4's screen"},
                {"== iOS 4's own picture memory", "iOS 4's picture memory"},
                {"== kernel messages, saved", "kernel messages"},
                {"== boot log (ios3_boot go), last start", "boot log"},
                {"== iOS 4 panic logs", "panic logs"},
                {"========== SpringBoard", NULL},
                {"== SpringBoard's crashes", "SpringBoard's crashes"},
                {"== the helper's notes", "helper's notes"},
                {"== iOS 3 crash logs", "crash logs"},
                {"== the phone's display parts", "display parts"},
                {"== kernel messages now", "kernel messages now"},
                {"== iOS 3 syslog, problems only", "syslog problems"},
                {"========== the logs", NULL},
                {"== what iOS 3's programs printed", "what the programs printed"},
                {"== iOS 3 syslog, the end", "syslog end"},
                {"== files iOS 3 changed", "files changed"},
                {"== the last update", "last update"},
                {"== iOS 4's own graphics driver", "iOS 4's graphics driver"},
                {"== boot log, the start before", "boot log before"},
                {"== iOS 3's /var/log", "/var/log"},
                {"== every way iOS 3 talks", "all-ways scan"},
                {"== iOS 1: how it draws", "how iOS 1 draws"},
                {"== end ==", NULL},
                {NULL, NULL}};

/* the chosen sections, in the report's order, into buf: their size */
static size_t all1_join(const char *t, const size_t *st, const size_t *en, const int *in, int n, size_t cut0, char *buf) {
	size_t o = 0;
	int i;
	for (i = 0; i < n; i++)
		if (in[i]) {
			size_t e = i == 0 && cut0 ? cut0 : en[i];
			memcpy(buf + o, t + st[i], e - st[i]), o += e - st[i];
		}
	return o;
}

/* (0.1.181) 1: the iPod or Linux ran after iOS 1's last start: their parts first, as before */
static int pod_newer(void) {
	struct stat a, b;
	char q[1100];
	int k;
	if (stat(ios1go, &a)) return 1;
	for (k = 0; k < 4; k++) {
#ifdef TEST
		snprintf(q, sizeof q, "%s/%s/%s", inst_var ? inst_var : "/nowhere", k & 1 ? "linux" : "ipod", k & 2 ? "run.txt" : "test.txt");
#else
		snprintf(q, sizeof q, "/private/var/%s/%s", k & 1 ? "linux" : "ipod", k & 2 ? "run.txt" : "test.txt");
#endif
		if (!stat(q, &b) && b.st_mtime > a.st_mtime) return 1;
	}
	return 0;
}
static void all1_build(const char *t, size_t len) {
	size_t st[ALL1_CHUNKS], en[ALL1_CHUNKS], p, maxgz, bl, cut0 = 0, ll = 0, kb_in;
	int sec[ALL1_CHUNKS], in[ALL1_CHUNKS], n = 1, i, k;
	unsigned char *gz = NULL;
	char *buf = NULL, left[520];
	long g;
	all1 = NULL, all1_len = 0;
	if (!len || z_load()) return;
	maxgz = 3 * ((size_t)(ALL1_MAX - 700) >> 2); /* base64: 4 letters for 3 bytes; 700 for the first line */
	st[0] = 0, sec[0] = -1;
	for (p = 0; p < len;) { /* (the text ends with a zero byte) */
		const char *nl;
		for (k = 0; all1_sec[k].pre && n < ALL1_CHUNKS; k++)
			if (!strncmp(t + p, all1_sec[k].pre, strlen(all1_sec[k].pre))) {
				en[n - 1] = p, st[n] = p, sec[n] = k, n++;
				break;
			}
		nl = memchr(t + p, '\n', len - p);
		p = nl ? (size_t)(nl - t) + 1 : len;
	}
	en[n - 1] = len;
	memset(in, 0, sizeof in);
	if (!(buf = malloc(len + 1)) || !(gz = malloc(maxgz + 64))) goto out;
	/* the summary: whole, or as much as fits (to a line's end) */
	in[0] = 1;
	if (gzip_to(t, en[0], gz, maxgz) < 0) {
		size_t lo = 0, hi = en[0];
		while (lo + 1 < hi) {
			size_t mid = lo + ((hi - lo) >> 1);
			if (gzip_to(t, mid, gz, maxgz) >= 0) lo = mid;
			else hi = mid;
		}
		while (lo > 0 && t[lo - 1] != '\n') lo--;
		if (!lo) goto out;
		cut0 = lo;
	}
	{ /* then each section, if it still fits; (0.1.105) for iOS 2, the helper's notes first */
		/* (0.1.157) and what its programs printed; iOS 1's parts last when the last start wasn't iOS 1 */
		static const char *const f1[] = {"helper's notes", NULL}, *const f2[] = {"the last try", "iOS 2's crashes", "helper's notes", "what the programs printed", "boot log", NULL};
		const char *const *f = os1 ? f1 : f2;
		int ord[64], no = 1, j, r, w;
		ord[0] = 0; /* the iPod */
		if (os1) /* (0.1.181) iOS 1 was the last one (or only the iPod or Linux came after): its parts, and first where it stood still or stopped */
			for (no = pod_newer(), r = 0; r < 3; r++)
				for (k = 0; all1_sec[k].pre && no < 64; k++)
					if (!strcmp(all1_sec[k].pre, r == 0 ? "== iOS 1 tests: its last start" : r == 1 ? "== iOS 1's screen" : "== iOS 1: what our helper saw")) ord[no++] = k;
		for (j = 0; os2 && f[j]; j++)
			for (k = 0; all1_sec[k].pre && no < 64; k++)
				if (all1_sec[k].name && !strcmp(all1_sec[k].name, f[j])) ord[no++] = k;
		for (r = 0; r < 2; r++)
			for (k = 0; all1_sec[k].pre && no < 64; k++) {
				w = !os1 && (strstr(all1_sec[k].pre, "iOS 1") != NULL);
				for (j = 0; j < no && ord[j] != k; j++)
					;
				if (j == no && w == r) ord[no++] = k;
			}
		for (j = 0; j < no; j++)
		for (i = 1, k = ord[j]; i < n; i++)
			if (sec[i] == k) {
				in[i] = 1;
				bl = all1_join(t, st, en, in, n, cut0, buf);
				if (gzip_to(buf, bl, gz, maxgz) < 0) in[i] = 0;
			}
	}
	left[0] = 0;
	if (cut0) ll += (size_t)snprintf(left + ll, sizeof left - ll, ", the summary's end");
	for (i = 1; i < n; i++)
		if (!in[i] && all1_sec[sec[i]].name && ll < sizeof left - 40)
			ll += (size_t)snprintf(left + ll, sizeof left - ll, ", %s", all1_sec[sec[i]].name);
	bl = all1_join(t, st, en, in, n, cut0, buf);
	if ((g = gzip_to(buf, bl, gz, maxgz)) < 0 || !(all1 = malloc((size_t)g * 2 + 1100))) goto out;
	kb_in = (bl + 1023) >> 10;
	all1_len = (size_t)snprintf(all1, 1000, "ios3_boot %s %s, all in 1: %lu of %lu KB, packed (%s%s)\n", VERSION, wkind,
	                            (unsigned long)kb_in, (unsigned long)((len + 1023) >> 10), left[0] ? "left out, in the parts:" : "all of it",
	                            left[0] ? left + 1 : "");
	all1_len += b64(gz, (size_t)g, all1 + all1_len);
out:
	free(buf);
	free(gz);
}

/* the page: the text in parts of at most PART bytes (the chat takes 20,000 letters a message), each in its own box
 * with its own Copy button. A part ends after a blank line (where a "== ... ==" title starts) in its second half
 * if it has one, else at the end of a line */
#define PART  15000
#define PARTS 64
static int wparts;               /* how many */

static int web_cuts(const char *t, size_t len, size_t *cut) {
	size_t at = 0, k, end;
	int n = 0;
	while (n < PARTS) {
		if (len - at <= PART || n == PARTS - 1) {
			cut[n++] = len;
			break;
		}
		end = at + PART;
		for (k = end; k > at + PART / 2 && !(t[k - 1] == '\n' && t[k - 2] == '\n'); k--)
			;
		if (k <= at + PART / 2)
			for (k = end; k > at + 1 && t[k - 1] != '\n'; k--)
				;
		if (k <= at + 1) k = end;
		cut[n++] = k;
		at = k;
	}
	return n;
}

static char *web_html(const char *text, size_t len, size_t *out_len) {
	static const char top[] =
	    "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
	    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>ios3_boot</title>"
	    "<style>body{font:17px -apple-system,Helvetica,sans-serif;margin:12px;background:#fff;color:#000}"
	    "button{font-size:22px;padding:14px 28px;border:0;border-radius:12px;background:#0a7cff;color:#fff;margin-top:22px}"
	    ".m{display:block;margin:8px 0;font-weight:bold}"
	    "textarea{width:100%;box-sizing:border-box;height:25vh;font:11px Menlo,monospace}</style>"
	    /* (0.1.70) copy on iPhone, iPad (iPadOS says it's a Mac) and computers: the clipboard API where the page may
	     * use it, else a box of its own (not read-only, 16px so iOS doesn't zoom) selected and copied; if that
	     * doesn't work either, the report's box is left selected, so the menu's Copy is one tap */
	    "<script>function said(m,ok){m.textContent=ok?'Copied! Paste it in the chat and send it.':"
	    "'Selected: tap Copy (or tap in the box, Select All, Copy).';}"
	    "function cp(n){var t=document.getElementById('t'+n),m=document.getElementById('m'+n),v=t.value,ok=false;"
	    "if(navigator.clipboard&&window.isSecureContext){navigator.clipboard.writeText(v).then(function(){said(m,true);},"
	    "function(){cp2(t,m,v);});return;}cp2(t,m,v);}"
	    "function cp2(t,m,v){var ok=false,x=document.createElement('textarea');x.value=v;"
	    "x.setAttribute('style','position:fixed;top:0;left:0;width:2px;height:2px;padding:0;border:0;font-size:16px;opacity:0.01');"
	    "document.body.appendChild(x);try{x.focus();x.select();var r=document.createRange();r.selectNodeContents(x);"
	    "var s=window.getSelection();s.removeAllRanges();s.addRange(r);x.setSelectionRange(0,v.length);"
	    "ok=document.execCommand('copy');}catch(e){}document.body.removeChild(x);"
	    "if(!ok){try{t.readOnly=false;t.focus();t.setSelectionRange(0,v.length);ok=document.execCommand('copy');"
	    "}catch(e){}t.readOnly=true;}if(ok)t.blur();said(m,ok);}</script>"
	    "</head><body>";
	static const char bottom[] = "<p>That's all.</p><p><a href=\"/report.txt\">all of it as plain text</a></p></body></html>";
	static size_t cut[PARTS];
	size_t i, o, at = 0, cap;
	int k;
	char *h;
	wparts = web_cuts(text, len, cut);
	cap = sizeof top + sizeof bottom + len * 5 + all1_len + (size_t)wparts * 400 + 2000;
	if (!(h = malloc(cap))) return NULL;
	memcpy(h, top, sizeof top - 1);
	o = sizeof top - 1;
	if (all1) { /* (letters, digits, + / = and a first line without < > &: nothing to change for the page) */
		o += (size_t)snprintf(h + o, cap - o,
		                      "<p><b>Tap Copy all in 1, paste it in the chat and send it. That's all.</b></p>"
		                      "<button onclick=\"cp(0)\">Copy all in 1</button><span class=\"m\" id=\"m0\"></span>"
		                      "<textarea id=\"t0\" readonly style=\"height:14vh\">");
		memcpy(h + o, all1, all1_len), o += all1_len;
		o += (size_t)snprintf(h + o, cap - o,
		                      "</textarea><p>It looks like random letters: it's the report packed small, so it fits in one "
		                      "message.</p><p style=\"margin-top:40px\">Only if you're asked for the whole report: it's "
		                      "%d part%s. Copy part 1, paste it and send it. Then part 2, and so on.</p>",
		                      wparts, wparts == 1 ? "" : "s");
	} else
		o += (size_t)snprintf(h + o, cap - o,
		                      "<p><b>%d part%s. Copy part 1, paste it in the chat and send it. Then part 2, and so on.</b></p>",
		                      wparts, wparts == 1 ? "" : "s");
	for (k = 0; k < wparts; k++) {
		o += (size_t)snprintf(h + o, cap - o,
		                      "<button onclick=\"cp(%d)\">Copy part %d of %d</button><span class=\"m\" id=\"m%d\"></span>"
		                      "<textarea id=\"t%d\" readonly>ios3_boot %s %s, part %d of %d\n",
		                      k + 1, k + 1, wparts, k + 1, k + 1, VERSION, wkind, k + 1, wparts);
		for (i = at; i < cut[k]; i++) {
			unsigned char c = (unsigned char)text[i];
			const char *e = c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : NULL;
			if (e) memcpy(h + o, e, strlen(e)), o += strlen(e);
			else h[o++] = (char)(c < 32 && c != '\n' && c != '\t' ? '?' : c);
		}
		memcpy(h + o, "</textarea>", 11), o += 11;
		at = cut[k];
	}
	memcpy(h + o, bottom, sizeof bottom - 1);
	o += sizeof bottom - 1;
	h[o] = 0;
	*out_len = o;
	return h;
}

/* answers one request; 1 if the page or the text went out */
static int web_reply(int c, const char *html, size_t hl, const char *text, size_t tl) {
	char req[2048], hdr[256];
	size_t got = 0, bl = hl;
	struct timeval tv = {3, 0};
	const char *body = html, *type = "text/html; charset=utf-8", *st = "200 OK";
	int n, one = 1, fl;
	if ((fl = fcntl(c, F_GETFL)) >= 0) fcntl(c, F_SETFL, fl & ~O_NONBLOCK); /* BSD: accept() passes it on */
	setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	tv.tv_sec = 20;
	setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#ifdef SO_NOSIGPIPE
	setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
	(void)one;
	while (got < sizeof req - 1) {
		ssize_t r = recv(c, req + got, sizeof req - 1 - got, 0);
		if (r <= 0) break;
		got += (size_t)r;
		req[got] = 0;
		if (strstr(req, "\r\n\r\n") || strstr(req, "\n\n")) break;
	}
	req[got] = 0;
	if (strncmp(req, "GET ", 4)) return 0;
	if (!strncmp(req + 4, "/report.txt", 11)) body = text, bl = tl, type = "text/plain; charset=utf-8";
	else if (strncmp(req + 4, "/ ", 2) && strncmp(req + 4, "/?", 2) && strncmp(req + 4, "/index", 6))
		body = "not here\n", bl = 9, type = "text/plain", st = "404 Not Found";
	n = snprintf(hdr, sizeof hdr,
	             "HTTP/1.0 %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\nCache-Control: no-store\r\n"
	             "Connection: close\r\n\r\n",
	             st, type, (unsigned long)bl);
	if (write_all(c, hdr, (size_t)n) || write_all(c, body, bl)) return 0;
	return st[0] == '2';
}

/* this phone's Wi-Fi address (en0 if it has one; not the phone network, pdp_ip: no one nearby can reach that) */
static int my_ip(char *ip, size_t sz) {
	struct ifaddrs *ifa, *i;
	int found = 0;
	ip[0] = 0;
	if (getifaddrs(&ifa)) return 0;
	for (i = ifa; i; i = i->ifa_next) {
		int en0;
		if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || (i->ifa_flags & IFF_LOOPBACK) ||
		    !(i->ifa_flags & IFF_UP) || !strncmp(i->ifa_name, "pdp_ip", 6))
			continue;
		en0 = !strcmp(i->ifa_name, "en0");
		if (found && !en0) continue;
		if (inet_ntop(AF_INET, &((struct sockaddr_in *)(void *)i->ifa_addr)->sin_addr, ip, (socklen_t)sz)) found = 1;
		if (found && en0) break;
	}
	freeifaddrs(ifa);
#ifdef TEST
	if (!found) snprintf(ip, sz, "127.0.0.1"), found = 1;
#endif
	return found;
}

/* FD_SET and FD_ISSET by hand: the SDK's macros call a check that only iOS 14 and later have.
 * Bit fd of the set is bit fd & 7 of byte fd >> 3 (ARM and the test computer are little-endian) */
static void fd_on(int fd, fd_set *set) { ((unsigned char *)set)[fd >> 3] |= (unsigned char)(1u << (fd & 7)); }
static int fd_is(int fd, const fd_set *set) { return ((const unsigned char *)set)[fd >> 3] >> (fd & 7) & 1; }

/* ios3_boot map: only how iOS 3's window server starts (its code, read from #5): a few parts to send */
static void map_text(const char *head, int inside) {
	char now[32];
	stamp(now, sizeof now, time(NULL));
	WA(head, strlen(head));
	WF("now: %s\n", now);
	if (!inside) WF("\n(couldn't look inside #5: iOS 3's libraries are there)\n");
	else {
		W_map();
		W_names(); /* (in the report until 0.1.25) */
	}
	WF("\n== end ==\n");
}

static int web(int map) {
	char head[200], ip[64];
	char *html;
	size_t hl;
	int inside, s, port, one = 1, sent = 0, in_open = 1, fl;
	time_t end;
	struct sockaddr_in a;
	wkind = map ? "map" : "web";
	printf("ios3_boot %s %s: gathering...\n", VERSION, wkind);
	inside = gather(head, sizeof head);
	if (map) {
		printf("Reading iOS 3's screen code\n(a minute or two)...\n");
		fflush(stdout);
		map_text(head, inside);
	} else web_text(head, inside);
	unmount5();
	if (!map) (void)save_report(head); /* ios3_boot p1, p2 ... work too */
	if (wb) all1_build(wb, wl);
	if (!wb || !(html = web_html(wb, wl, &hl))) {
		printf("Out of memory.\n");
		return 1;
	}
	if (!my_ip(ip, sizeof ip)) {
		printf("No Wi-Fi: turn on Wi-Fi on this\niPhone, then try again.\n");
		free(html);
		return 1;
	}
	if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
		printf("socket: %s\n", strerror(errno));
		free(html);
		return 1;
	}
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	for (port = 8080; port < 8090; port++) {
		memset(&a, 0, sizeof a);
		a.sin_family = AF_INET;
		a.sin_port = htons((unsigned short)port);
		a.sin_addr.s_addr = htonl(INADDR_ANY);
		if (bind(s, (struct sockaddr *)&a, sizeof a) == 0) break;
	}
	if (port == 8090 || listen(s, 8)) {
		printf("Can't open a port: %s\n", strerror(errno));
		close(s);
		free(html);
		return 1;
	}
	if ((fl = fcntl(s, F_GETFL)) >= 0) fcntl(s, F_SETFL, fl | O_NONBLOCK);
	signal(SIGPIPE, SIG_IGN);
	printf("\nReady (%lu KB, %d part%s)! On the phone\n"
	       "you chat on (same Wi-Fi), open\n"
	       "Safari and go to:\n\n"
	       "   http://%s:%d\n\n"
	       "%s"
	       "Keep this screen on: tap it now and\n"
	       "then. Press Return here when done.\n",
	       (unsigned long)(wl >> 10), wparts, wparts == 1 ? "" : "s", ip, port,
	       all1 ? "Tap Copy all in 1, paste it in the\nchat and send it.\n"
	            : "Tap Copy part 1, paste it in the\nchat and send it. Then part 2, and so on.\n");
	end = time(NULL) + 900;
#ifdef TEST
	if (getenv("TEST_WEB_SECS")) end = time(NULL) + atoi(getenv("TEST_WEB_SECS"));
#endif
	while (time(NULL) < end) {
		fd_set rd;
		struct timeval tv = {1, 0};
		int r;
		memset(&rd, 0, sizeof rd);
		fd_on(s, &rd);
		if (in_open) fd_on(0, &rd);
		r = select(s + 1, &rd, NULL, NULL, &tv);
		if (r < 0) {
			if (errno == EINTR) continue;
			if (errno == EBADF && in_open) { /* no keyboard: stop at the time limit */
				in_open = 0;
				continue;
			}
			printf("select: %s\n", strerror(errno));
			break;
		}
		if (r == 0) continue;
		if (in_open && fd_is(0, &rd)) {
			char b[64];
			if (read(0, b, sizeof b) > 0) break; /* Return */
			in_open = 0;
		}
		if (fd_is(s, &rd)) {
			struct sockaddr_in from;
			socklen_t froml = sizeof from;
			char who[64] = "?";
			int c = accept(s, (struct sockaddr *)&from, &froml);
			if (c < 0) continue;
			inet_ntop(AF_INET, &from.sin_addr, who, sizeof who);
			if (web_reply(c, html, hl, wb, wl)) printf("sent to %s\n", who), sent++;
			close(c);
		}
	}
	close(s);
	free(html);
	printf("Stopped (sent %d time%s).\n", sent, sent == 1 ? "" : "s");
	return 0;
}

/* ---------- update: the newest version from the Cydia repo, by itself (0.1.18) ---------- */

#define PKG       "com.throwback.app" /* (0.1.80: one package, the app and its tools; was com.thr0wback.decryptrootfs) */
#define REPO_WORD "omar-coderlegacyiphone" /* in the repo's address in Cydia's sources (any case) */
#define REPO_LINE "deb http://omar-coderlegacyiphone.github.io/Cydia-repo/ ./" /* if Cydia's sources don't have it */

static char upd_out[32768]; /* the log: what apt-get said */
static size_t upd_len;

static void U(const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vadd(upd_out, sizeof upd_out, &upd_len, fmt, ap);
	va_end(ap);
}

static void upd_raw(const char *b, size_t n) {
	size_t cap = sizeof upd_out - 1;
	if (n > cap / 2) b += n - cap / 2, n = cap / 2;
	if (upd_len + n > cap) { /* full: the older part goes */
		memmove(upd_out, upd_out + upd_len - cap / 4, cap / 4);
		upd_len = cap / 4;
	}
	memcpy(upd_out + upd_len, b, n);
	upd_out[upd_len += n] = 0;
}

static void upd_save(void) {
	int fd;
	unlink(upd_log);
	if ((fd = open(upd_log, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return;
	(void)write_all(fd, upd_out, upd_len);
	close(fd);
}

/* runs a program, what it prints going into the log. Its exit code; -1 if it didn't run, -2 if it took longer
 * than secs (0: no limit) and was stopped */
/* (0.1.74) what apt-get gets inserted, so TLS fix works for its https part as in Cydia: MobileSubstrate's loader (where
 * this phone has it), and TLS fix's own parts themselves (any .dylib with TLS or SSL in its name), so it works even if the
 * loader is somewhere else. "" if none. 0.1.70-0.1.73 looked in one place only and found nothing there */
static const char *ins_list(void) {
	static char l[1024];
	static int done;
	static const char *const dl = "/Library/MobileSubstrate/DynamicLibraries";
	struct dirent *e;
	DIR *d;
	size_t n = 0;
	int k;
	if (done) return l;
	done = 1;
	for (k = 0; sub_loaders[k]; k++)
		if (!access(sub_loaders[k], R_OK)) {
			n = (size_t)snprintf(l, sizeof l, "%s", sub_loaders[k]);
			break;
		}
	if ((d = opendir(dl))) {
		while ((e = readdir(d))) {
			const char *x = e->d_name;
			size_t xl = strlen(x);
			char p[400];
			if (xl < 7 || strcmp(x + xl - 6, ".dylib") || (!strcasestr(x, "tls") && !strcasestr(x, "ssl"))) continue;
			snprintf(p, sizeof p, "%s/%s", dl, x);
			if (access(p, R_OK) || n + strlen(p) + 2 >= sizeof l) continue;
			n += (size_t)snprintf(l + n, sizeof l - n, "%s%s", n ? ":" : "", p);
		}
		closedir(d);
	}
	return l;
}

static int run_log(const char *const argv[], int secs) {
	int pfd[2], st, killed = 0, i;
	time_t end = time(NULL) + secs;
	pid_t pid;
	U("$");
	for (i = 0; argv[i]; i++) U(" %s", argv[i]);
	if (strstr(argv[0], "apt") && *ins_list()) U(" (inserted, for TLS fix: %s)\n", ins_list());
	else if (strstr(argv[0], "apt")) U(" (nothing to insert for TLS fix)\n");
	else U("\n");
	if (pipe(pfd)) return -1;
	if ((pid = fork()) < 0) {
		close(pfd[0]);
		close(pfd[1]);
		return -1;
	}
	if (pid == 0) {
		int dn = open("/dev/null", O_RDONLY);
		if (dn > 0) dup2(dn, 0), close(dn);
		dup2(pfd[1], 1);
		dup2(pfd[1], 2);
		close(pfd[0]);
		close(pfd[1]);
		setenv("PATH", "/usr/sbin:/usr/bin:/sbin:/bin", 1); /* dpkg and its scripts */
		/* (0.1.70) apt-get with MobileSubstrate in it, as Cydia has it: then TLS fix works in apt's https part too
		 * (without it, iOS 4's own TLS is too old for the repo: "SSL: -9836"). (0.1.74) TLS fix's parts too, see ins_list() */
		if (strstr(argv[0], "apt") && *ins_list()) setenv("DYLD_INSERT_LIBRARIES", ins_list(), 1);
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	close(pfd[1]);
	for (;;) {
		struct pollfd pf;
		char b[4096];
		ssize_t n;
		int r;
		pf.fd = pfd[0], pf.events = POLLIN, pf.revents = 0;
		r = poll(&pf, 1, 1000);
		if (r < 0 && errno != EINTR) break;
		if (r > 0) {
			if ((n = read(pfd[0], b, sizeof b)) > 0) upd_raw(b, (size_t)n);
			else if (n == 0 || errno != EINTR) break;
		}
		if (secs && time(NULL) >= end) {
			kill(pid, SIGKILL);
			killed = 1;
			break;
		}
	}
	close(pfd[0]);
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	if (killed) return -2;
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* the repo's line in a sources file ("deb http://...github.io/Cydia-repo/ ./"), 1 if it has one */
static int src_in(const char *path, char *out, size_t cap) {
	char line[1024];
	int found = 0;
	FILE *f = fopen(path, "r");
	if (!f) return 0;
	while (!found && fgets(line, sizeof line, f)) {
		char *t = line;
		while (*t == ' ' || *t == '\t') t++;
		t[strcspn(t, "\r\n")] = 0;
		if (!strncmp(t, "deb ", 4) && strcasestr(t, REPO_WORD) && strlen(t) < cap) {
			memcpy(out, t, strlen(t) + 1);
			found = 1;
		}
	}
	fclose(f);
	return found;
}

static int find_src(char *out, size_t cap) {
	char p[1100];
	struct dirent *e;
	int found = 0;
	DIR *d = opendir(apt_parts);
	if (d) {
		while (!found && (e = readdir(d))) {
			size_t n = strlen(e->d_name);
			if (n > 5 && !strcmp(e->d_name + n - 5, ".list")) {
				snprintf(p, sizeof p, "%s/%s", apt_parts, e->d_name);
				found = src_in(p, out, cap);
			}
		}
		closedir(d);
	}
	return found || src_in(apt_list, out, cap);
}

/* this package's installed version, from dpkg's list ("" if it isn't installed) */
static void inst_ver(char *out, size_t cap) {
	char line[4096], ver[64] = "";
	int ours = 0, installed = 0;
	FILE *f = fopen(dpkg_status, "r");
	out[0] = 0;
	if (!f) return;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!line[0]) { /* the end of a package's part */
			if (ours) break;
		} else if (!strncmp(line, "Package: ", 9)) {
			ours = !strcmp(line + 9, PKG);
			ver[0] = 0, installed = 0;
		} else if (ours && !strncmp(line, "Version: ", 9))
			snprintf(ver, sizeof ver, "%.60s", line + 9);
		else if (ours && !strncmp(line, "Status: ", 8))
			installed = strstr(line, " installed") != NULL;
	}
	fclose(f);
	if (ours && installed) snprintf(out, cap, "%s", ver);
}

/* the sources file for apt-get: only the repo */
static int write_src(const char *src) {
	char f[1100];
	int fd, r;
	snprintf(f, sizeof f, "%s/src.list", upd_dir);
	if ((fd = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return -1;
	r = write_all(fd, src, strlen(src)) || write_all(fd, "\n", 1);
	return close(fd) || r ? -1 : 0;
}

/* a backup: a copy of each version's .deb found in dir goes to backup_dir (the oldest go when there are more
 * than 6), so an older version can always be put back: dpkg -i, then touch the no_update file */
static void keep_debs(const char *dir) {
	char a[1100], b[1100], old[1100];
	struct dirent *e;
	struct stat st;
	time_t ot;
	int n;
	DIR *d = opendir(dir);
	if (!d) return;
	mkdir(backup_dir, 0755);
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name);
		if (strncmp(e->d_name, PKG "_", sizeof PKG) || l < 5 || strcmp(e->d_name + l - 4, ".deb")) continue;
		snprintf(b, sizeof b, "%s/%s", backup_dir, e->d_name);
		if (!stat(b, &st)) continue; /* kept already */
		snprintf(a, sizeof a, "%s/%s", dir, e->d_name);
		if (!copy_file(a, b, 0644, 0, 0)) U("kept a copy: %s\n", b);
	}
	closedir(d);
	do {
		old[0] = 0, ot = 0, n = 0;
		if (!(d = opendir(backup_dir))) return;
		while ((e = readdir(d))) {
			size_t l = strlen(e->d_name);
			if (l < 5 || strcmp(e->d_name + l - 4, ".deb")) continue;
			snprintf(a, sizeof a, "%s/%s", backup_dir, e->d_name);
			if (stat(a, &st)) continue;
			n++;
			if (!old[0] || st.st_mtime < ot) ot = st.st_mtime, snprintf(old, sizeof old, "%s", a);
		}
		closedir(d);
	} while (n > 6 && old[0] && !unlink(old));
}

/* asks the repo for a newer version and installs it, with apt-get and only that repo: its own sources, lists
 * and download folder in upd_dir, so Cydia's lists and caches aren't touched. If a newer one got installed, it
 * starts in this one's place (with THR0WBACK_UPDATED, so it doesn't ask again). Backups: the repo's address
 * built in if Cydia's sources don't have it; https if http doesn't work; a copy of each version kept on the
 * phone; and if anything goes wrong, this version goes on as it is */
static void self_update(char **argv) {
	char src[1100], v0[64], v1[64], now[32], f[1100], o_src[1100], o_parts[1100], o_lists[1100], o_cache[1100];
	const char *why = NULL, *say = NULL;
	size_t from;
	int r, k, lim = 120;
	static const char *const dirs[] = {"", "/parts", "/lists", "/lists/partial", "/cache", "/cache/archives",
	                                   "/cache/archives/partial", NULL};
	const char *upd[] = {apt_bin, "-q", "-o", o_src, "-o", o_parts, "-o", o_lists, "-o", o_cache,
	                     "-o", "Acquire::http::Timeout=20", "-o", "Acquire::https::Timeout=20", "update", NULL};
	const char *ins[] = {apt_bin, "-q", "-y", "-o", "APT::Get::Remove=0", "-o", "APT::Get::AllowUnauthenticated=1",
	                     "-o", o_src, "-o", o_parts, "-o", o_lists, "-o", o_cache,
	                     "-o", "Acquire::http::Timeout=20", "-o", "Acquire::https::Timeout=20", "install", PKG, NULL};
	if (getenv("THR0WBACK_UPDATED")) {
		unsetenv("THR0WBACK_UPDATED");
		return;
	}
#ifdef TEST
	if (getenv("TEST_UPD_SECS")) lim = atoi(getenv("TEST_UPD_SECS"));
#endif
	upd_len = 0;
	stamp(now, sizeof now, time(NULL));
	U("ios3_boot %s update, %s\n", VERSION, now);
	inst_ver(v0, sizeof v0);
	U("installed: %s\n", v0[0] ? v0 : "(not in dpkg's list)");
	if (!access(no_update, F_OK)) {
		U("result: off (%s is there)\n", no_update);
		upd_save();
		printf("Updates are off (%s\nis there).\n\n", no_update);
		return;
	}
	printf("Looking for a new version...\n");
	if (access(apt_bin, X_OK)) {
		why = "can't: no apt-get";
		say = "Can't: no apt-get here. In Cydia,\ninstall \"APT 0.7 Strict\".";
	} else {
		if (!find_src(src, sizeof src)) {
			snprintf(src, sizeof src, "%s", REPO_LINE);
			U("Cydia's sources don't have the repo: the built-in address\n");
		}
		U("source: %s\n", src);
		for (k = 0; dirs[k]; k++) {
			snprintf(f, sizeof f, "%s%s", upd_dir, dirs[k]);
			mkdir(f, 0755);
		}
		if (write_src(src)) {
			U("%s/src.list: %s\n", upd_dir, strerror(errno));
			why = "can't: can't write in /tmp";
			say = "Can't: can't write in /tmp.";
		}
	}
	if (!why) {
		char *h;
		snprintf(o_src, sizeof o_src, "Dir::Etc::SourceList=%s/src.list", upd_dir);
		snprintf(o_parts, sizeof o_parts, "Dir::Etc::SourceParts=%s/parts/", upd_dir);
		snprintf(o_lists, sizeof o_lists, "Dir::State::Lists=%s/lists/", upd_dir);
		snprintf(o_cache, sizeof o_cache, "Dir::Cache=%s/cache/", upd_dir);
		r = run_log(upd, lim);
		U("(exit %d)\n", r);
		if (r && r != -2 && r != 127 && (h = strstr(src, "http://")) && strlen(src) + 1 < sizeof src) {
			memmove(h + 5, h + 4, strlen(h + 4) + 1); /* a backup: the same address with https */
			h[4] = 's';
			U("trying https: %s\n", src);
			if (!write_src(src)) {
				r = run_log(upd, lim);
				U("(exit %d)\n", r);
			}
		}
		if (r == 127 || r == -1) {
			why = "can't: apt-get didn't start";
			say = "Can't: apt-get didn't start.";
		} else if (r) {
			why = r == -2 ? "can't: the repo took too long" : "can't reach the repo";
			say = "Can't check for a new version from here (Cydia can: Refresh there).";
		} else {
			keep_debs(cydia_debs); /* the version that's in now, if Cydia still has its .deb */
			from = upd_len;
			r = run_log(ins, lim * 3); /* no division: see nap_us() */
			U("(exit %d)\n", r);
			inst_ver(v1, sizeof v1);
			if (v1[0] && strcmp(v0, v1)) {
				snprintf(f, sizeof f, "%s/cache/archives", upd_dir);
				keep_debs(f);
				U("result: updated %s -> %s\n", v0[0] ? v0 : "?", v1);
				upd_save();
				printf("Got %s! Starting it...\n\n", v1);
				setenv("THR0WBACK_UPDATED", "1", 1);
				execv(self_bin, argv);
				printf("Couldn't start it: %s.\nType the same again.\n", strerror(errno));
				exit(1);
			}
			if (r) {
				int lock = from <= upd_len && strstr(upd_out + from, "lock") != NULL;
				why = lock ? "can't install: Cydia is busy" : "can't install it";
				say = lock ? "Can't install it now: Cydia is busy.\nClose Cydia, then try again."
				           : "Can't install it (why is in the\nreport). Update it in Cydia this time.";
			}
		}
	}
	if (why) {
		U("result: %s\n", why);
		printf("%s\nGoing on with this one (%s).\n\n", say, VERSION);
	} else {
		U("result: newest (%s)\n", v0[0] ? v0 : VERSION);
		printf("You have the newest (%s).\n\n", v0[0] ? v0 : VERSION);
	}
	upd_save();
}

/* ---------- (0.1.78) install and erase: the app's Install iOS 3 screen and its Delete button ----------
 * install: iOS 3.1.3 (iPhone2,1, 7E18) from Apple's own server (plain HTTP: iOS 4's TLS is too old for HTTPS), its
 * system disk image taken out of it (its CRC checked), decrypted with the published key (decrypt_rootfs), unpacked
 * (unpack_ios3), copied onto #5 and checked file by file (ios3_disk install), then got ready (prep). Each step leaves a
 * mark in the work folder: run again after a stop, it goes on where it was. The big files go as soon as the next step
 * has what it needs. It needs #5 (ios3_disk make, step 1) already there: the app doesn't make it yet.
 * erase: iOS 3 off #5 (ios3_disk erase): #5 stays, empty */
#define IPSW_HOST "appldnld.apple.com"
static const char *inst_work = "/private/var/tmp/ios3prep", *inst_folder = "/private/var/ios3", *inst_var = "/private/var";
static const char *inst_host = IPSW_HOST, *inst_port = "80";
static unsigned long long inst_size;
/* (0.1.154) every iPhone version from 1.0 to 3.1.3: Apple's own files, their system disks and the published keys to them
 * (theapplewiki.com). iOS 1's for the first iPhone, iOS 2's for the 3G, iOS 3's for the 3GS. One of each family is in use,
 * in its family's folder; the others wait next to it (0.1.156). install-<version> gets one; install, install2 and install1 the ones tested first (3.1.3, 2.2.1, 1.0) */
typedef struct {
	int fam;
	const char *v, *path;
	unsigned long long size;
	const char *dmg, *key;
} ver_t;
static const ver_t vers[] = {
	{1, "1.0", "/iPhone/061-3538.20070629.B7vXa/iPhone1,1_1.0_1A543a_Restore.ipsw", 95604348ull,
	 "694-5262-39.dmg", "28c909fc6d322fa18940f03279d70880e59a4507998347c70d5b8ca7ef090ecccc15e82d"},
	{1, "1.0.1", "/iPhone/061-3614.20070731.Nt6Y7/iPhone1,1_1.0.1_1C25_Restore.ipsw", 95627958ull,
	 "694-5281-6.dmg", "7d5962d0b582ec2557c2cade50de90f4353a1c1de07b74212513fef9cc71fb890574bfe5"},
	{1, "1.0.2", "/iPhone/061-3823.20070821.vormd/iPhone1,1_1.0.2_1C28_Restore.ipsw", 95627324ull,
	 "694-5298-5.dmg", "7d5962d0b582ec2557c2cade50de90f4353a1c1de07b74212513fef9cc71fb890574bfe5"},
	{1, "1.1.1", "/iPhone/061-3883.20070927.In76t/iPhone1,1_1.1.1_3A109a_Restore.ipsw", 159668150ull,
	 "022-3602-17.dmg", "f45de7637a62b200950e550f4144696d7ff3dc5f0b19c8efdf194c88f3bc2fa808fea3b3"},
	{1, "1.1.2", "/iPhone/061-4037.20071107.5Bghn/iPhone1,1_1.1.2_3B48b_Restore.ipsw", 167927501ull,
	 "022-3725-1.dmg", "70e11d7209602ada5b15fbecc1709ad4910d0ad010bb9a9125b78f9f50e25f3e05c595e2"},
	{1, "1.1.3", "/iPhone/061-4061.20080115.4Fvn7/iPhone1,1_1.1.3_4A93_Restore.ipsw", 169950551ull,
	 "022-3743-100.dmg", "11070c11d93b9be5069b643204451ed95aad37df7b332d10e48fd3d23c62fca517055816"},
	{1, "1.1.4", "/iPhone/061-4313.20080226.Sw39i/iPhone1,1_1.1.4_4A102_Restore.ipsw", 169946442ull,
	 "022-3894-4.dmg", "d0a0c0977bd4b6350b256d6650ec9eca419b6f961f593e74b7e5b93e010b698ca6cca1fe"},
	{2, "2.0", "/iPhone/061-4955.20080710.bgt53/iPhone1,2_2.0_5A347_Restore.ipsw", 235957125ull,
	 "018-3782-2.dmg", "2cfca55aabb22fde7746e6a034f738b7795458be9902726002a8341995558990f41e3755"},
	{2, "2.0.1", "/iPhone/061-5134.20080729.Q2W3E/iPhone1,2_2.0.1_5B108_Restore.ipsw", 261224227ull,
	 "018-3880-4.dmg", "2cfca55aabb22fde7746e6a034f738b7795458be9902726002a8341995558990f41e3755"},
	{2, "2.0.2", "/iPhone/061-5241.20080818.t5Fv3/iPhone1,2_2.0.2_5C1_Restore.ipsw", 260761030ull,
	 "018-3978-1.dmg", "31e3ff09ff046d5237187346ee893015354d2135e3f0f39480be63dd2a18444961c2da5d"},
	{2, "2.1", "/iPhone/061-5198.20080909.K3294/iPhone1,2_2.1_5F136_Restore.ipsw", 249341655ull,
	 "018-3940-43.dmg", "562ca0f7963eafb462da74a9c1f01a45c30a7eb5f1f493feceecae03ee6521a334f4ff68"},
	{2, "2.2", "/iPhone/061-5778.20081120.Aqw4R/iPhone1,2_2.2_5G77_Restore.ipsw", 258342348ull,
	 "018-4380-1.dmg", "dc39d88afe4cbd8a3f36824b8fd68acf04ac72718c09100816c5cb89889b8079e96802f0"},
	{2, "2.2.1", "/iPhone/061-5828.20090127.aQLi8/iPhone1,2_2.2.1_5H11_Restore.ipsw", 258359073ull,
	 "018-4451-16.dmg", "ee4eeeb62240c1378c739696dff9fef2c88834e98877f55a29c147e7d5b137967197392a"},
	{3, "3.0", "/iPhone/061-6582.20090617.LlI87/iPhone2,1_3.0_7A341_Restore.ipsw", 312292933ull,
	 "018-5302-002.dmg", "7d779fed28961506ca9443de210224f211790192b2a2308b8bc0e7d4a2ca61a68e26200e"},
	{3, "3.0.1", "/iPhone/061-6976.20090731.Vgbt5/iPhone2,1_3.0.1_7A400_Restore.ipsw", 312330244ull,
	 "018-5799-001.dmg", "3d98a932238a55f6cea07e4ce430187e3837f0f02eaaf01bd7d07399f9f07f64795a16ac"},
	{3, "3.1", "/iPhone/061-6609.20090909.mwws4/iPhone2,1_3.1_7C144_Restore.ipsw", 321011474ull,
	 "018-5344-086.dmg", "b9cd10dd88ab615c1963e8aa04950b12dd64e0e5b11ea63c79a02af6db62334c710d21da"},
	{3, "3.1.2", "/iPhone/061-7270.20091008.phn32/iPhone2,1_3.1.2_7D11_Restore.ipsw", 321015700ull,
	 "018-6029-014.dmg", "47d76295817f74953f8e557b4917fe2201e9778a9900e43fbf311a83f176fe521b996a4b"},
	{3, "3.1.3", "/iPhone/061-7472.20100202.8tugj/iPhone2,1_3.1.3_7E18_Restore.ipsw", 305122343ull,
	 "018-6483-022.dmg", "9b3fd35bad7d5307d85ce4b38b8e56bd680ef5a72a8f3b615f8d4f16c14bdcf3c3b24c6c"},
	{0, NULL, NULL, 0, NULL, NULL}};
static const ver_t *ver_now, *ver_want, *ver_fam[4]; /* the one in the folder (else the family's first), the one asked for, each family's */
static const char *ipsw_path, *raw_dmg, *fs_key;
static unsigned long os_min_files = 15000;
static const char *t_decrypt = "/usr/bin/decrypt_rootfs", *t_unpack = "/usr/bin/unpack_ios3", *t_disk = "/usr/bin/ios3_disk", *t_rm = "/bin/rm";
static const char *inst_lock = "/private/var/tmp/ios3install.lock";
/* one install or erase at a time (the app closed and opened again while one runs: the new one only says so). Held
 * until the tool ends. 1: got it, 0: another one has it */
static int inst_lock_get(int want) {
	static int fd = -1;
	int f;
	if (fd >= 0) return 1;
	if ((f = open(inst_lock, O_RDWR | O_CREAT, 0600)) < 0) return 1; /* (no lock file: no lock) */
	if (flock(f, LOCK_EX | LOCK_NB)) return close(f), 0;
	if (want) fd = f;
	else flock(f, LOCK_UN), close(f);
	return 1;
}
static int auto_yes; /* (0.1.78) asked once already (install): prep's question is answered yes */
static int auto_yes_set(void) { return auto_yes; }
static unsigned le16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static unsigned long le32(const unsigned char *p) {
	return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static int inst_path(char *out, size_t sz, const char *name) { return snprintf(out, sz, "%s/%s", inst_work, name) >= (int)sz ? -1 : 0; }
static int inst_has(const char *name) {
	char p[1024];
	struct stat st;
	return !inst_path(p, sizeof p, name) && stat(p, &st) == 0;
}
static void inst_mark(const char *name) {
	char p[1024];
	int fd;
	if (inst_path(p, sizeof p, name)) return;
	if ((fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) fsync(fd), close(fd);
}
static unsigned long long var_free_mb(void) {
	struct statvfs f;
#ifdef TEST
	if (getenv("TEST_VAR_MB")) return strtoull(getenv("TEST_VAR_MB"), NULL, 10);
#endif
	return statvfs(inst_var, &f) ? 0ull : ((unsigned long long)f.f_bavail * (unsigned long long)f.f_frsize) >> 20;
}

/* a program, its output going to ours (the app shows it), in: what it reads (NULL: nothing). Its exit code; -1 */
static int run_tool(const char *const argv[], const char *in) {
	int pfd[2] = {-1, -1}, st;
	pid_t pid;
	if (in && pipe(pfd)) return -1;
	if ((pid = fork()) < 0) {
		if (in) close(pfd[0]), close(pfd[1]);
		return -1;
	}
	if (pid == 0) {
		int dn;
		if (in) dup2(pfd[0], 0), close(pfd[0]), close(pfd[1]);
		else if ((dn = open("/dev/null", O_RDONLY)) > 0) dup2(dn, 0), close(dn);
		dup2(1, 2);
		setenv("PATH", "/usr/sbin:/usr/bin:/sbin:/bin", 1);
		execv(argv[0], (char *const *)argv);
		printf("can't start %s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}
	if (in) {
		size_t l = strlen(in);
		close(pfd[0]);
		if (write(pfd[1], in, l) != (ssize_t)l) { /* (it may not read it all) */ }
		close(pfd[1]);
	}
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* the file from Apple's server into out (plain HTTP/1.0; what's already there is kept: the rest asked for with a
 * Range). 0 when it has all of want's bytes */
static int http_once(const char *out, unsigned long long want, int *pct) {
	struct addrinfo hints, *res = NULL, *a;
	char req[600], hb[4096];
	unsigned long long have = 0;
	struct stat st;
	struct timeval tv;
	int s = -1, fd = -1, code = 0, r = -1;
	size_t hl = 0;
	ssize_t n;
	char *body = NULL;
	static char buf[65536];
	if (stat(out, &st) == 0) have = (unsigned long long)st.st_size;
	if (have > want) (void)unlink(out), have = 0;
	if (have == want) return 0;
	memset(&hints, 0, sizeof hints);
	hints.ai_family = AF_INET, hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(inst_host, inst_port, &hints, &res) || !res) {
		printf("can't find %s (is Wi-Fi on?)\n", inst_host);
		return -1;
	}
	for (a = res; a && s < 0; a = a->ai_next) {
		if ((s = socket(a->ai_family, a->ai_socktype, a->ai_protocol)) < 0) continue;
		tv.tv_sec = 30, tv.tv_usec = 0;
		setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
		setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
		if (connect(s, a->ai_addr, a->ai_addrlen)) close(s), s = -1;
	}
	freeaddrinfo(res);
	if (s < 0) {
		printf("can't connect to %s\n", inst_host);
		return -1;
	}
	n = snprintf(req, sizeof req, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: ios3_boot\r\nRange: bytes=%llu-\r\nConnection: close\r\n\r\n",
	             ipsw_path, inst_host, have);
	if (write(s, req, (size_t)n) != n) goto out;
	while (hl < sizeof hb - 1) { /* the answer's head */
		if ((n = read(s, hb + hl, sizeof hb - 1 - hl)) <= 0) goto out;
		hl += (size_t)n, hb[hl] = 0;
		if ((body = strstr(hb, "\r\n\r\n"))) break;
	}
	if (!body || sscanf(hb, "HTTP/%*d.%*d %d", &code) != 1) goto out;
	body += 4;
	if (code == 200) have = 0; /* (no Range: from the start) */
	else if (code != 206) {
		printf("the server said %d\n", code);
		goto out;
	}
	if ((fd = open(out, O_WRONLY | O_CREAT | (code == 200 ? O_TRUNC : O_APPEND), 0644)) < 0) goto out;
	n = (ssize_t)(hb + hl - body);
	if (n > 0) memcpy(buf, body, (size_t)n); /* (the body's start came with the head) */
	for (;;) {
		if (n > 0) {
			if (write(fd, buf, (size_t)n) != n) {
				printf("can't write: %s\n", strerror(errno));
				goto out;
			}
			have += (unsigned long long)n;
			{
				int p = *pct < 0 ? 0 : *pct; /* (counted up, not divided: no 64-bit division call on the phone) */
				while (p < 100 && have * 100ull >= want * (unsigned long long)(p + 1)) p++;
				if (p >= *pct + 2 || have == want) {
					*pct = p;
					printf("downloading: %d%% (%llu of %llu MB)\n", p, have >> 20, want >> 20);
				}
			}
		}
		if (have >= want) break;
		if ((n = read(s, buf, sizeof buf)) <= 0) break;
	}
	r = have == want ? 0 : -1;
out:
	if (fd >= 0) fsync(fd), close(fd);
	close(s);
	return r;
}
static int http_get(const char *out, unsigned long long want) {
	int tries, pct = -2;
	for (tries = 0; tries < 30; tries++) {
		if (!http_once(out, want, &pct)) return 0;
		printf("the download stopped: trying again (%d)...\n", tries + 1);
		sleep(tries < 5 ? 3 : 10);
	}
	return -1;
}

/* name, out of the zip (the IPSW) into out: stored or deflated (zlib, dlopen), its CRC32 and size checked */
static int zip_get(const char *zip, const char *name, const char *out) {
	static unsigned char in[65536], ob[65536];
	unsigned char tail[66000], lh[30], *p, *e;
	int (*i_init)(z_stream *, int, const char *, int), (*i_inf)(z_stream *, int), (*i_end)(z_stream *);
	unsigned long (*z_crc)(unsigned long, const unsigned char *, unsigned);
	unsigned long crc = 0, want_crc = 0;
	unsigned long long size, csize = 0, usize = 0, off = 0, got = 0, left;
	int fd = open(zip, O_RDONLY), ofd = -1, method = -1, found = 0, r = -1, zr = Z_OK, zon = 0;
	size_t tl, nl = strlen(name);
	struct stat st;
	z_stream z;
	char tmp[1100];
	void *zl = dlopen("/usr/lib/libz.1.dylib", RTLD_LAZY);
	if (!zl) zl = dlopen("/usr/lib/libz.dylib", RTLD_LAZY);
	if (!zl) zl = dlopen("libz.so.1", RTLD_LAZY);
	i_init = zl ? (int (*)(z_stream *, int, const char *, int))dlsym(zl, "inflateInit2_") : NULL;
	i_inf = zl ? (int (*)(z_stream *, int))dlsym(zl, "inflate") : NULL;
	i_end = zl ? (int (*)(z_stream *))dlsym(zl, "inflateEnd") : NULL;
	z_crc = zl ? (unsigned long (*)(unsigned long, const unsigned char *, unsigned))dlsym(zl, "crc32") : NULL;
	if (fd < 0 || fstat(fd, &st) || !i_init || !i_inf || !i_end || !z_crc) {
		printf("can't open the download%s\n", zl ? "" : " (no zlib)");
		goto out;
	}
	size = (unsigned long long)st.st_size;
	tl = size < sizeof tail ? (size_t)size : sizeof tail;
	if (pread(fd, tail, tl, (off_t)(size - tl)) != (ssize_t)tl) goto bad;
	for (p = tail + tl - 22; p >= tail && !(p[0] == 'P' && p[1] == 'K' && p[2] == 5 && p[3] == 6); p--)
		;
	if (p < tail) goto bad;
	{ /* the central directory: the entry named name */
		unsigned long long cd = le32(p + 16), cl = le32(p + 12);
		unsigned char *c, *ce;
		if (cl > (64u << 20) || cd + cl > size || !(c = malloc((size_t)cl + 1))) goto bad;
		if (pread(fd, c, (size_t)cl, (off_t)cd) != (ssize_t)cl) {
			free(c);
			goto bad;
		}
		for (e = c, ce = c + cl; e + 46 <= ce && le32(e) == 0x02014b50u; e += 46 + le16(e + 28) + le16(e + 30) + le16(e + 32))
			if (nl && e + 46 + le16(e + 28) <= ce && (name[nl - 1] == '*' ? le16(e + 28) >= nl - 1 && !memcmp(e + 46, name, nl - 1) : le16(e + 28) == nl && !memcmp(e + 46, name, nl))) { /* (0.1.169: "Firmware*") */
				method = le16(e + 10), want_crc = le32(e + 16), csize = le32(e + 20), usize = le32(e + 24), off = le32(e + 42);
				found = 1;
				break;
			}
		free(c);
	}
	if (!found || (method != 0 && method != 8)) {
		printf("the download has no %s\n", name);
		goto out;
	}
	if (pread(fd, lh, 30, (off_t)off) != 30 || le32(lh) != 0x04034b50u) goto bad;
	off += 30ull + le16(lh + 26) + le16(lh + 28);
	if (off + csize > size) goto bad;
	snprintf(tmp, sizeof tmp, "%s.part", out);
	if ((ofd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) {
		printf("can't write %s: %s\n", tmp, strerror(errno));
		goto out;
	}
	memset(&z, 0, sizeof z);
	if (method == 8) {
		if (i_init(&z, -15, ZLIB_VERSION, (int)sizeof z) != Z_OK) goto bad;
		zon = 1;
	}
	for (left = csize; left > 0 || (method == 8 && zr != Z_STREAM_END);) {
		size_t k = left < sizeof in ? (size_t)left : sizeof in;
		if (k && pread(fd, in, k, (off_t)off) != (ssize_t)k) goto bad;
		off += k, left -= k;
		if (method == 0) {
			crc = z_crc(crc, in, (unsigned)k);
			if (write(ofd, in, k) != (ssize_t)k) goto wfail;
			got += k;
			continue;
		}
		z.next_in = in, z.avail_in = (unsigned)k;
		do {
			size_t m;
			z.next_out = ob, z.avail_out = sizeof ob;
			zr = i_inf(&z, Z_NO_FLUSH);
			if (zr != Z_OK && zr != Z_STREAM_END && zr != Z_BUF_ERROR) goto bad;
			m = sizeof ob - z.avail_out;
			crc = z_crc(crc, ob, (unsigned)m);
			if (m && write(ofd, ob, m) != (ssize_t)m) goto wfail;
			got += m;
		} while (z.avail_out == 0 && zr != Z_STREAM_END);
		if (!k && zr != Z_STREAM_END) goto bad;
	}
	if (got != usize || crc != want_crc) {
		printf("%s: its check didn't match (%llu of %llu bytes): the download is damaged\n", name, got, usize);
		goto out;
	}
	if (fsync(ofd) || close(ofd) || rename(tmp, out)) {
		ofd = -1;
		goto wfail;
	}
	ofd = -1;
	r = 0;
	goto out;
wfail:
	printf("can't write %s: %s\n", out, strerror(errno));
	goto out;
bad:
	printf("the download isn't a whole IPSW\n");
out:
	if (zon) i_end(&z);
	if (ofd >= 0) close(ofd), unlink(tmp);
	if (fd >= 0) close(fd);
	return r;
}

/* the unpacked folder looks whole (from an earlier unpack): its start program and SpringBoard, and its files */
static unsigned long count_files(const char *dir, int depth) {
	DIR *d = depth < 40 ? opendir(dir) : NULL;
	struct dirent *e;
	unsigned long n = 0;
	char p[1024];
	struct stat st;
	if (!d) return 0;
	while ((e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		n++;
		if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) < (int)sizeof p && !lstat(p, &st) && S_ISDIR(st.st_mode)) n += count_files(p, depth + 1);
	}
	closedir(d);
	return n;
}
static int folder_whole(void) {
	char a[1024], b[1024];
	struct stat st;
	snprintf(a, sizeof a, "%s/sbin/launchd", inst_folder);
	snprintf(b, sizeof b, "%s/System/Library/CoreServices/SpringBoard.app/SpringBoard", inst_folder);
	return !stat(a, &st) && !stat(b, &st) && count_files(inst_folder, 0) >= os_min_files;
}
/* (0.1.137) iOS 1's test puts the devices (devfs) in its folder's /dev: off again (one left by a test that was stopped
 * too). 1: none there */
#ifdef TEST
static int dev_gone(void) { return !getenv("TEST_DEV_STAYS"); }
#else
static int dev_gone(void) {
	char d[1100];
	struct statfs f;
	struct stat st;
	int i;
	if (!os2 && !os3f) return 1; /* (0.1.148: iOS 2's and iOS 3's folders too) */
	if (snprintf(d, sizeof d, "%s/dev", inst_folder) >= (int)sizeof d) return 0;
	if (lstat(d, &st)) return errno == ENOENT;
	if (!S_ISDIR(st.st_mode)) return 1; /* (a link: never followed) */
	for (i = 0; i < 5; i++) {
		if (statfs(d, &f)) return 0;
		if (strcmp(f.f_fstypename, "devfs")) return 1;
		if (unmount(d, 0) && unmount(d, MNT_FORCE)) usleep(200000);
	}
	return 0;
}
#endif
static void rm_rf(const char *p) {
	const char *argv[] = {t_rm, "-rf", p, NULL};
	if (p && !strcmp(p, inst_folder) && !dev_gone()) {
		printf("the devices are still in its folder:\nnot deleted. Restart the iPhone, then\ntry again.\n");
		return;
	}
	if (p && *p && strcmp(p, "/") && strcmp(p, inst_var)) (void)run_tool(argv, NULL);
}

#ifdef TEST
static int disk5_there(void) { return os2 || os3f || !getenv("TEST_NO_P5"); }
static void unmount_ours(void) {}
#else
static int disk5_there(void) { /* (0.1.92: iOS 2 is in a folder: always room) */
	struct stat st;
	if (os2 || os3f) return 1;
	return stat(s2_dev, &st) == 0;
}
static void unmount_ours(void) { /* #5, if ios3_boot (prep, go's checks) left it mounted on its own place */
	char on[1024];
	int ro = 0;
	if (os2) return; /* (#6: nothing of ours mounts it but ios2_disk, which unmounts it itself) */
	if (mounted_on("/dev/disk0s5", on, sizeof on, &ro) && !strcmp(on, mnt)) (void)unmount(mnt, 0);
}
#endif

/* (0.1.92) iOS 2 is in a folder on iOS 4's storage (/private/var/ios2), not on its own space: a new space has to
 * be one empty piece at the end of iOS 4's storage, and most phones' ends aren't empty. Installed: its record
 * (written when the folder was checked) and a whole folder */
static int os_ok(void) {
	struct stat st;
	if (!os2 && !os3f) return step2_ok();
	{ /* (0.1.150: its record was written after every file was counted: not again at each start) */
		char a[1100], b[1100];
		if (snprintf(a, sizeof a, "%s/sbin/launchd", inst_folder) < (int)sizeof a &&
		    snprintf(b, sizeof b, "%s/System/Library/CoreServices/SpringBoard.app/SpringBoard", inst_folder) < (int)sizeof b &&
		    !stat(step2_file, &st) && !stat(a, &st) && !stat(b, &st))
			return 1;
	}
	snprintf(s2_why, sizeof s2_why, "%s isn't installed", os_name);
	return 0;
}
static const ver_t *ver_find(const char *v, size_t n) {
	int i;
	for (i = 0; vers[i].fam; i++)
		if (strlen(vers[i].v) == n && !strncmp(vers[i].v, v, n)) return &vers[i];
	return NULL;
}
static const ver_t *ver_first(int fam) { return ver_find(fam == 1 ? "1.0" : fam == 2 ? "2.2.1" : "3.1.3", fam == 1 ? 3 : 5); }
static int ver_isfirst(void) { return ver_now == ver_first(ver_now->fam); }
static void ver_use(const ver_t *v) {
	static char full[24];
	static const char *s3, *t3, *b3;
	snprintf(full, sizeof full, "iOS %s", v->v);
	os_full = full, ipsw_path = v->path, raw_dmg = v->dmg, fs_key = v->key;
#ifdef TEST
	if (!getenv("TEST_IPSW_SIZE"))
#endif
		inst_size = v->size;
	os_min_files = v->fam == 1 ? 1000 : v->fam == 2 ? (v == ver_first(2) ? 5000 : 4000) : v == ver_first(3) ? 15000 : 8000;
#ifdef TEST
	if (getenv("TEST_MIN_FILES")) os_min_files = strtoul(getenv("TEST_MIN_FILES"), NULL, 10);
#endif
	if (v->fam == 3) { /* iOS 3.0's loader can't read the file format 3.1 brought: helpers of its own (ios2glue/build.sh) */
		if (!s3) s3 = shim_src, t3 = test_src, b3 = sb_src;
		if (!strncmp(v->v, "3.0", 3)) {
#ifdef TEST
			static char p[3][1024];
			snprintf(p[0], sizeof p[0], "%s/ios30-pid1.dylib", inst_var), snprintf(p[1], sizeof p[1], "%s/ios30-pidtest", inst_var);
			snprintf(p[2], sizeof p[2], "%s/ios30-sb.dylib", inst_var), shim_src = p[0], test_src = p[1], sb_src = p[2];
#else
			shim_src = "/usr/libexec/thr0wback/ios30/pid1.dylib", test_src = "/usr/libexec/thr0wback/ios30/pidtest";
			sb_src = "/usr/libexec/thr0wback/ios30/sb.dylib";
#endif
		} else shim_src = s3, test_src = t3, sb_src = b3;
	}
}
/* which version is in the family's folder (its record says it: "iOS 2.0.1 in ..."); none, or iOS 3 on #5: the first one */
static void ver_mine(int fam) {
	char b[200];
	const ver_t *v = NULL;
	if ((fam < 3 || os3f) && read_file(step2_file, b, sizeof b) > 0 && !strncmp(b, "iOS ", 4)) v = ver_find(b + 4, strspn(b + 4, "0123456789."));
	if (!v || v->fam != fam) v = ver_first(fam);
	ver_use(ver_now = ver_fam[fam] = v);
}
/* (0.1.156) each version keeps its own folder: the one in use is the family's (/private/var/ios2), the others are next to
 * it (/private/var/ios2-2.2.1), whole, with their settings and apps. Changing to one is two renames on the same storage.
 * Its record goes along inside it (KEEP_REC), so a change that is cut off (the battery) is put right the next time */
#define KEEP_REC "/.thr0wback-record"
static int os2_record(void);
static int keep_path(char *out, size_t sz, const ver_t *v, const char *in) {
	return snprintf(out, sz, "%s-%s%s", inst_folder, v->v, in) >= (int)sz ? -1 : 0;
}
static int keep_has(const ver_t *v) {
	char a[1100], b[1100];
	struct stat st;
	return !keep_path(a, sizeof a, v, "/sbin/launchd") && !keep_path(b, sizeof b, v, "/System/Library/CoreServices/SpringBoard.app/SpringBoard") &&
	       !stat(a, &st) && !stat(b, &st);
}
static void keep_heal(void) {
	char r[1100];
	struct stat st;
	if (snprintf(r, sizeof r, "%s" KEEP_REC, inst_folder) >= (int)sizeof r || lstat(r, &st) || !S_ISREG(st.st_mode)) return;
	if (inst_lock_get(0)) (void)rename(r, step2_file); /* (not while an install or a change runs) */
}
/* the one in use gets out of the way, whole. 0: done; -1: nothing changed */
static int keep_put(const ver_t *v) {
	char to[1100], r[1100], b[1200];
	struct stat st;
	int fd, n, ok;
	if (keep_path(to, sizeof to, v, "") || snprintf(r, sizeof r, "%s" KEEP_REC, inst_folder) >= (int)sizeof r) return -1;
	if (!dev_gone()) return printf("the devices are still in its folder.\nRestart the iPhone, then try again.\n"), -1;
	if (!lstat(to, &st)) return printf("there's already a folder for iOS %s:\n%s\n", v->v, to), -1;
	if ((n = snprintf(b, sizeof b, "iOS %s in %s\n", v->v, inst_folder)) >= (int)sizeof b) return -1;
	(void)unlink(r);
	if ((fd = open(r, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) return printf("can't write in its folder: %s\n", strerror(errno)), -1;
	ok = !write_all(fd, b, (size_t)n) && !fsync(fd);
	if (close(fd) || !ok || rename(inst_folder, to)) {
		printf("can't keep its folder: %s\n", strerror(errno));
		(void)unlink(r);
		return -1;
	}
	(void)unlink(step2_file);
	return 0;
}
/* a kept one comes back (nothing is in the family's folder). 0: done; -1: it's still where it was */
static int keep_get(const ver_t *v) {
	char from[1100], r[1100];
	struct stat st;
	if (keep_path(from, sizeof from, v, "") || snprintf(r, sizeof r, "%s" KEEP_REC, inst_folder) >= (int)sizeof r) return -1;
	if (!lstat(inst_folder, &st)) return printf("%s is in the way\n", inst_folder), -1;
	if (rename(from, inst_folder)) return printf("can't use its folder: %s\n", strerror(errno)), -1;
	if (rename(r, step2_file)) {
		ver_use(v);
		if (os2_record()) return (void)rename(inst_folder, from), -1;
	}
	ver_mine(v->fam);
	return 0;
}
static int space3; /* iOS 3.1.3 is on #5 too, a spare (its record; not looked at again) */
static void keep_say(void) { /* status: the versions that wait in their own folders */
	int i, n = 0;
	printf("kept:");
	for (i = 0; vers[i].fam; i++)
		if (vers[i].fam == ver_now->fam && !(s2_ok && &vers[i] == ver_now && (os2 || os3f)) && (keep_has(&vers[i]) || (space3 && os3f && &vers[i] == ver_first(3)))) printf(" %s", vers[i].v), n++;
	printf("%s\n", n ? "" : " none");
}
/* the version a stopped install was getting (NULL: none stopped; before 0.1.154 only the first ones could be) */
static const ver_t *ver_work(void) {
	char p[1100], b[40];
	const ver_t *v = NULL;
	if (!inst_has(".started")) return NULL;
	if (!inst_path(p, sizeof p, ".ver") && read_file(p, b, sizeof b) > 0) v = ver_find(b, strspn(b, "0123456789."));
	return v && v->fam == ver_now->fam ? v : ver_first(ver_now->fam);
}
static int ver_mark(const ver_t *v) {
	char p[1100];
	int fd, ok;
	if (inst_path(p, sizeof p, ".ver") || (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return -1;
	ok = !write_all(fd, v->v, strlen(v->v)) && !fsync(fd);
	return close(fd) || !ok ? -1 : 0;
}
static int os2_record(void) {
	char b[1200];
	int fd, n, ok;
	n = snprintf(b, sizeof b, "%s in %s: %lu files\n", os_full, inst_folder, count_files(inst_folder, 0));
	if (n < 0 || n >= (int)sizeof b) n = snprintf(b, sizeof b, "%s in its folder\n", os_full);
	if ((fd = open(step2_file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return -1;
	ok = write(fd, b, (size_t)n) == n && !fsync(fd);
	return close(fd) || !ok ? -1 : 0;
}

/* (0.1.148) iOS 3's place: its folder if it's there (its record says so); else #5, if step 2 put it there; else (not
 * installed) the folder: a new one needs no partition */
static void os3_folder(int on) {
	static const char *old_rec, *old_mnt;
#ifdef TEST
	static char rec[1024];
	snprintf(rec, sizeof rec, "%s/step2-ios3-folder.txt", inst_var);
#else
	static const char rec[] = "/private/var/root/thr0wback-ios3-folder.txt";
#endif
	if (!old_rec) old_rec = step2_file, old_mnt = mnt;
	os3f = on;
	step2_file = on ? rec : old_rec, mnt = on ? inst_folder : old_mnt;
	os_part = on ? "its folder" : "#5", os_room = on ? "a folder" : "1 GB";
}
static void os3_setup(void) {
	char p[1100];
	struct stat st;
	os3_folder(0);
	space3 = !stat(step2_file, &st) && disk5_there(); /* (0.1.156) */
	os3_folder(1);
	keep_heal();
	if (!stat(step2_file, &st) && !in3(p, sizeof p, "/sbin/launchd") && !stat(p, &st)) { /* (counting its files takes seconds: os_ok, later) */
		s2_ok = 1;
		ver_mine(3);
		return;
	}
	os3_folder(0);
	if (!(s2_ok = os_ok())) os3_folder(1);
	ver_mine(3);
}
/* a new iOS 3's folder: its list of disks names none (iOS 4's have the same names as an iOS 3 phone's own) */
static int os3_nodisks(void) {
	static const char none[] = "# iOS 3 runs in a folder of iOS 4's storage: it has no disks of its own\n";
	char a[1100], b[1100];
	struct stat st;
	int fd, ok;
	if (in3(a, sizeof a, "/private/etc/fstab") || in3(b, sizeof b, "/private/etc/fstab.orig")) return -1;
	if (!lstat(a, &st) && (lstat(b, &st) ? rename(a, b) : unlink(a))) return -1;
	if ((fd = open(a, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) return -1;
	ok = !write_all(fd, none, sizeof none - 1) && !fsync(fd);
	return close(fd) || !ok ? -1 : 0;
}

/* (0.1.91) the commands for iOS 2: its places, its file, its key, its space (#6) */
static void os2_setup(void) {
#ifdef TEST
	static char iw[1024], iff[1024], rec[1024], tk[1024];
	snprintf(iw, sizeof iw, "%s/ios2prep", inst_var), inst_work = iw;
	snprintf(iff, sizeof iff, "%s/ios2", inst_var), inst_folder = iff;
	snprintf(rec, sizeof rec, "%s/step2-ios2.txt", inst_var), step2_file = rec;
	snprintf(tk, sizeof tk, "%s/t_disk2", inst_var), t_disk = tk;
#else
	inst_work = "/private/var/tmp/ios2prep", inst_folder = "/private/var/ios2";
	step2_file = "/private/var/root/thr0wback-ios2-folder.txt"; /* (0.1.92: install writes it, the folder checked) */
	t_disk = "/usr/bin/ios2_disk";
#endif
	os2 = 1, os3f = 0;
	mnt = inst_folder; /* (0.1.93) go2, prep2 and the report work in iOS 2's folder */
	model_src = "N82AP.plist";
#ifdef TEST
	{
		static char ss[1024], ts[1024], sbs[1024];
		snprintf(ss, sizeof ss, "%s/ios2-pid1.dylib", inst_var), shim_src = ss;
		snprintf(ts, sizeof ts, "%s/ios2-pidtest", inst_var), test_src = ts;
		snprintf(sbs, sizeof sbs, "%s/ios2-sb.dylib", inst_var), sb_src = sbs;
	}
#else
	shim_src = "/usr/libexec/thr0wback/ios2/pid1.dylib"; /* (0.1.93: armv6, the old file format: iOS 2's dyld) */
	test_src = "/usr/libexec/thr0wback/ios2/pidtest";
	sb_src = "/usr/libexec/thr0wback/ios2/sb.dylib";
#endif
	s2_dev = "/dev/rdisk0s6";
	os_name = "iOS 2", os_part = "its folder", os_room = "a folder", os_cmd = "2";
	keep_heal(); /* (0.1.156) */
	ver_mine(2); /* (0.1.154) */
}

static void os1_setup(void) { /* (0.1.135) iOS 2's way (a folder), its own places */
	os2_setup();
#ifdef TEST
	static char iw[1024], iff[1024], rec[1024];
	snprintf(iw, sizeof iw, "%s/ios1prep", inst_var), inst_work = iw;
	snprintf(iff, sizeof iff, "%s/ios1", inst_var), inst_folder = iff;
	snprintf(rec, sizeof rec, "%s/step2-ios1.txt", inst_var), step2_file = rec;
#else
	inst_work = "/private/var/tmp/ios1prep", inst_folder = "/private/var/ios1";
	step2_file = "/private/var/root/thr0wback-ios1-folder.txt";
#endif
	os1 = 1;
	mnt = inst_folder;
	os_name = "iOS 1", os_cmd = "1";
	model_src = "M68AP.plist"; /* (0.1.141: the only iPhone it knows) */
#ifdef TEST
	{
		static char ss[1024], ts[1024], sbs[1024], g[1024];
		snprintf(ss, sizeof ss, "%s/ios1-pid1.dylib", inst_var), shim_src = ss;
		snprintf(ts, sizeof ts, "%s/ios1-pidtest", inst_var), test_src = ts;
		snprintf(sbs, sizeof sbs, "%s/ios1-sb.dylib", inst_var), sb_src = sbs;
		snprintf(g, sizeof g, "%s/ios1-go.txt", inst_var), ios1go = g;
	}
#else
	shim_src = "/usr/libexec/thr0wback/ios1/pid1.dylib";
	test_src = "/usr/libexec/thr0wback/ios1/pidtest";
	sb_src = "/usr/libexec/thr0wback/ios1/sb.dylib"; /* (0.1.146: sb1.c) */
#endif
	keep_heal();
	ver_mine(1);
}

/* (0.1.150) delay0 (now), delay3, delay5, delay10 */
static int delay_cmd(const char *n) {
	int fd = open(delay_file, O_WRONLY | O_CREAT | O_TRUNC, 0644), ok;
	if (fd < 0) return printf("FAILED: can't save it: %s\n", strerror(errno)), 1;
	ok = !write_all(fd, n, strlen(n)) && !fsync(fd);
	if (close(fd) || !ok) return printf("FAILED: can't save it.\n"), 1;
	printf("delay: %d\n", delay_get());
	return 0;
}

/* (0.1.161) calm0, calm1 */
static int calm_cmd(const char *n) {
	int fd = open(calm_file, O_WRONLY | O_CREAT | O_TRUNC, 0644), ok;
	if (fd < 0) return printf("FAILED: can't save it: %s\n", strerror(errno)), 1;
	ok = !write_all(fd, n, 1) && !fsync(fd);
	if (close(fd) || !ok) return printf("FAILED: can't save it.\n"), 1;
	printf("calm: %d\n", calm_get());
	return 0;
}

/* (0.1.176) vib0 to vib3 */
static int vib_cmd(const char *n) {
	int fd, ok;
	if (n[0] < '0' || n[0] > '3' || n[1]) return printf("Usage: vib0, vib1, vib2 or vib3\n"), 1;
	if ((fd = open(vib_file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) return printf("FAILED: can't save it: %s\n", strerror(errno)), 1;
	ok = !write_all(fd, n, 1) && !fsync(fd);
	if (close(fd) || !ok) return printf("FAILED: can't save it.\n"), 1;
	printf("vib: %d\n", vib_get());
	return 0;
}

/* (0.1.162) fast0, fast1 */
static int fast_cmd(const char *n) {
	int fd = open(fast_file, O_WRONLY | O_CREAT | O_TRUNC, 0644), ok;
	if (fd < 0) return printf("FAILED: can't save it: %s\n", strerror(errno)), 1;
	ok = !write_all(fd, n, 1) && !fsync(fd);
	if (close(fd) || !ok) return printf("FAILED: can't save it.\n"), 1;
	printf("fast: %d\n", fast_get());
	return 0;
}

static int status_cmd(void) {
	s2_ok = os_ok();
	const ver_t *w = ver_work(); /* (0.1.154: a stopped install of another version: the one in the folder still starts) */
	printf("installed: %s\n", s2_ok && (!w || w != ver_now) ? "yes" : "no"); /* (an install stopped half way: no) */
	printf("version: %s\n", s2_ok ? ver_now->v : "none");
	printf("getting: %s\n", w ? w->v : "none");
	keep_say(); /* (0.1.156) */
	if (!os2) printf("place: %s\n", !s2_ok ? "none" : os3f ? "folder" : "space"); /* (0.1.148) */
	printf("room: %s\n", disk5_there() ? "yes" : "no");
	printf("work: %s\n", inst_has(".started") ? "yes" : "no");
	printf("free: %llu MB\n", var_free_mb());
	printf("running: %s\n", inst_lock_get(0) ? "no" : "yes");
	printf("delay: %d\n", delay_get()); /* (0.1.150) */
	printf("calm: %d\n", calm_get()); /* (0.1.161) */
	printf("fast: %d\n", fast_get()); /* (0.1.162) */
	printf("vib: %d\n", vib_get()); /* (0.1.176) */
	printf("device: %s %s\n", dev_name(), dev_build()); /* (0.1.159) */
	if (!os2 && os3f && s2_ok && !w && inst_lock_get(0)) { /* (0.1.160) what iOS 3 left in the shared folder, back in iOS 4 */
		shared_sync();
		if (sh_note[0]) printf("shared: %s\n", sh_note);
	}
	if (!disk5_there()) { /* (0.1.80) no #5 yet: can it be made (ios3_disk's own read-only checks)? */
		const char *argv[] = {t_disk, NULL};
		static char out[16384];
		char *r, *w;
		int st = run_capture(argv, 90, out, sizeof out);
		r = strstr(out, "RESULT: ");
		w = strstr(out, " !! ");
		if (w) w[4 + strcspn(w + 4, "\n")] = 0;
		if (st < 0 || !r) printf("make: no\nwhy: %s didn't answer\n", os2 ? "ios2_disk" : "ios3_disk");
		else if (!strncmp(r + 8, "READY for step 1", 16) || !strncmp(r + 8, "step 1 half", 11)) printf("make: ready\n");
		else if (!strncmp(r + 8, "step 1", 6) || !strncmp(r + 8, "READY for step 2", 16) || !strncmp(r + 8, "step 2", 6))
			printf("make: restart\n"); /* (made: the kernel sees #5 after a restart) */
		else printf("make: no\nwhy: %s\n", w ? w + 4 : os2 ? "see ios2_disk" : "see ios3_disk");
	}
	return 0;
}

static int erase_cmd(void) {
	const char *argv[] = {t_disk, "erase", NULL};
	int r;
	printf("ios3_boot %s erase%s\n", VERSION, os_cmd);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN);
	if (!inst_lock_get(1)) {
		printf("NOT STARTED: an iOS is being installed\nright now. Wait for it to end.\n");
		return 1;
	}
	if (os2 || os3f) { /* (0.1.92: the folder, the record and an install's leftovers) */
		struct stat st;
		if (stat(inst_folder, &st) && stat(inst_work, &st) && stat(step2_file, &st)) {
			printf("%s isn't on this phone: nothing to\ndelete.\n", os_name);
			return 0;
		}
		printf("It erases %s's folder: it and\neverything in it. The other versions and\niOS 4 aren't changed.\n", os_full);
		if (!ask_yes()) {
			printf("Nothing done.\n");
			return 1;
		}
		(void)unlink(step2_file);
		rm_rf(inst_folder);
		rm_rf(inst_work);
		if (!stat(inst_folder, &st)) {
			printf("FAILED: %s's folder is still there.\n", os_name);
			return 1;
		}
		if (os3f) {
			os3_folder(0);
			if (os_ok()) {
				printf("DELETED: iOS 3's folder. Its old copy on\n#5 is still there: it starts that one.\n");
				return 0;
			}
		}
		printf("DELETED: %s is off this phone.\n", os_name);
		return 0;
	}
	if (!disk5_there()) {
		printf("There's no %s: nothing to delete.\n", os_part);
		return 1;
	}
	printf("It erases %s: %s and everything on\nit. %s stays, empty, for %s again.\niOS 4 isn't changed.\n", os_part, os_name, os_part, os_name);
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	unmount_ours();
	r = run_tool(argv, "yes\n");
	if (r == 0) {
		rm_rf(inst_folder); /* (an install's leftovers too: a stopped one's download is 300 MB) */
		rm_rf(inst_work);
		printf("DELETED: %s is off this phone.\nIts %s stays, empty.\n", os_name, os_room);
	}
	return r ? 1 : 0;
}

/* (0.1.80) iOS 3's space (#5), from the app: ios3_disk make (step 1: 1 GB from the end of iOS 4's storage, only if
 * it's empty; no file moves), then a restart */
static int make_cmd2(void) {
	const char *argv[] = {t_disk, "make", NULL};
	int r;
	printf("ios3_boot %s make%s\n", VERSION, os_cmd);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN);
	if (!inst_lock_get(1)) {
		printf("NOT STARTED: an iOS is being installed\nright now. Wait for it to end.\n");
		return 1;
	}
	if (os2 || os3f) { /* (0.1.92) */
		printf("%s needs no space made: it goes in\na folder. Tap Install.\n", os_name);
		return 0;
	}
	if (disk5_there()) {
		printf("%s's space is already there.\n", os_name);
		return 0;
	}
	r = run_tool(argv, "yes\n");
	if (r == 0) printf("MADE: %s's space is there. Restart\nthe phone, then open Thr0wback again.\n", os_name);
	return r ? 1 : 0;
}
static int make_cmd(void) {
	if (is_ipod()) return printf("NOT MADE: the iPod touch 4 is only a test, so its storage is never split. Install iOS 3 in a folder.\n"), 1; /* (0.1.159) */
	return make_cmd2();
}

/* (0.1.148) move: iOS 3 from #5 to its folder (ios3_disk out: a copy, every file checked). #5 is only read: it stays, a
 * spare, and it's the one that starts again if the folder is deleted */
static int move_cmd(void) {
	const char *argv[] = {t_disk, "out", NULL};
	char nw[1100], old[1100];
	struct stat st;
	int r;
	printf("ios3_boot %s move\n", VERSION);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN);
	if (!inst_lock_get(1)) {
		printf("NOT STARTED: an iOS is being installed\nright now. Wait for it to end.\n");
		return 1;
	}
	if (os3f) {
		printf(s2_ok ? "MOVED: iOS 3 is in its folder already.\n" : "NOT STARTED: iOS 3 isn't installed.\n");
		return !s2_ok;
	}
	if (snprintf(nw, sizeof nw, "%s.new", inst_folder) >= (int)sizeof nw || snprintf(old, sizeof old, "%s.old", inst_folder) >= (int)sizeof old) return 1;
	printf("It copies iOS 3 from its space (#5) to a\nfolder, %s, and checks\nevery file. The one on #5 stays, a spare.\niOS 4 isn't changed.\n", inst_folder);
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	if (!lstat(inst_folder, &st)) { /* (an unpacked one from an old install, or somebody's own: kept, under another name) */
		if (rmdir(inst_folder) && (!lstat(old, &st) || rename(inst_folder, old))) {
			printf("NOT STARTED: there are already an\nios3 and an ios3.old folder in\n%s.\n", inst_var);
			return 1;
		}
		if (!lstat(old, &st)) printf("(the ios3 folder that was there is\nios3.old now)\n");
	}
	rm_rf(nw); /* (a copy that was stopped: only this makes ios3.new) */
	if ((r = run_tool(argv, "yes\n"))) {
		rm_rf(nw);
		printf("FAILED: the copy (exit %d). iOS 3 is\nstill in its space, as before.\n", r);
		return 1;
	}
	os3_folder(1);
	if (!folder_whole() || os2_record()) {
		os3_folder(0);
		printf("FAILED: checking the folder. iOS 3 is\nstill in its space, as before.\n");
		return 1;
	}
	printf("MOVED: iOS 3 is in its folder. Slide to\nstart it.\n");
	return 0;
}

/* ---------- 0.1.135: iOS 1.0 in a folder: can its programs run on iOS 4's kernel at all? ---------- */

/* iOS 1's programs are from before code signing: none has a signature, and iOS 4's kernel doesn't start a program
 * without one. So each program and library in iOS 1's folder (only there) gets a plain one of its own, as ldid makes
 * for everything built for jailbroken phones: a list of each 4 KB page's SHA-1, at the file's end. Then the tests:
 * the test program and iOS 1's own launchctl (its help text: it changes nothing), with iOS 1's loader and, if iOS 2 is
 * on the phone, with iOS 2's (iOS 1's own can't tell the kernel about a library's signature: it doesn't know them) */
static void sha1_(const unsigned char *d, size_t n, unsigned char out[20]) {
	uint32_t h[5] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u}, w[80];
	unsigned char t[128];
	size_t full = n / 64, rest = n % 64, tl = rest < 56 ? 64 : 128, b, i;
	memset(t, 0, sizeof t);
	memcpy(t, d + full * 64, rest);
	t[rest] = 0x80;
	for (i = 0; i < 8; i++) t[tl - 1 - i] = (unsigned char)((unsigned long long)n * 8 >> (8 * i));
	for (b = 0; b < full + tl / 64; b++) {
		const unsigned char *p = b < full ? d + b * 64 : t + (b - full) * 64;
		uint32_t a = h[0], c1 = h[1], c = h[2], dd = h[3], e = h[4], f, k, x;
		for (i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
		for (; i < 80; i++) x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], w[i] = x << 1 | x >> 31;
		for (i = 0; i < 80; i++) {
			if (i < 20) f = (c1 & c) | (~c1 & dd), k = 0x5a827999u;
			else if (i < 40) f = c1 ^ c ^ dd, k = 0x6ed9eba1u;
			else if (i < 60) f = (c1 & c) | (c1 & dd) | (c & dd), k = 0x8f1bbcdcu;
			else f = c1 ^ c ^ dd, k = 0xca62c1d6u;
			x = (a << 5 | a >> 27) + f + e + k + w[i];
			e = dd, dd = c, c = c1 << 30 | c1 >> 2, c1 = a, a = x;
		}
		h[0] += a, h[1] += c1, h[2] += c, h[3] += dd, h[4] += e;
	}
	for (i = 0; i < 20; i++) out[i] = (unsigned char)(h[i / 4] >> (24 - 8 * (i % 4)));
}
static void be32p(unsigned char *p, uint32_t v) { p[0] = (unsigned char)(v >> 24), p[1] = (unsigned char)(v >> 16), p[2] = (unsigned char)(v >> 8), p[3] = (unsigned char)v; }
static void le32p(unsigned char *p, uint32_t v) { p[3] = (unsigned char)(v >> 24), p[2] = (unsigned char)(v >> 16), p[1] = (unsigned char)(v >> 8), p[0] = (unsigned char)v; }

typedef struct { uint32_t cpu, sub, type, room, link_at, link_off, link_fsz, link_vsz, objc1, objc2, sig; } mo_t;
/* what's in a 32-bit program's or library's header: 1 if it is one */
static int mo_read(const unsigned char *b, size_t n, mo_t *m) {
	uint32_t nc, cs, at = 28, i, first = 0xffffffffu;
	memset(m, 0, sizeof *m);
	if (n < 4096 || le32(b) != 0xfeedfaceu) return 0;
	m->cpu = (uint32_t)le32(b + 4), m->sub = (uint32_t)le32(b + 8), m->type = (uint32_t)le32(b + 12), nc = (uint32_t)le32(b + 16), cs = (uint32_t)le32(b + 20);
	if (cs > n - 28 || nc > 4096) return 0;
	for (i = 0; i < nc; i++) {
		uint32_t c, l;
		if (at + 8 > 28 + cs) return 0;
		c = (uint32_t)le32(b + at), l = (uint32_t)le32(b + at + 4);
		if (l < 8 || (l & 3) || l > 28 + cs - at) return 0;
		if (c == 1 && l >= 56) { /* a segment */
			uint32_t ns = (uint32_t)le32(b + at + 48), j, off = (uint32_t)le32(b + at + 32);
			if (ns > 1000 || ns * 68 > l - 56) return 0;
			if (!strncmp((const char *)b + at + 8, "__LINKEDIT", 16))
				m->link_at = at, m->link_vsz = (uint32_t)le32(b + at + 28), m->link_off = off, m->link_fsz = (uint32_t)le32(b + at + 36);
			else if (off && off < first && le32(b + at + 36)) first = off;
			if (!strncmp((const char *)b + at + 8, "__OBJC", 16)) m->objc1 = 1;
			for (j = 0; j < ns; j++) {
				const unsigned char *s = b + at + 56 + 68 * j;
				uint32_t so = (uint32_t)le32(s + 40), ty = (uint32_t)le32(s + 56) & 0xff;
				if (!strncmp((const char *)s, "__objc_classlist", 16)) m->objc2 = 1;
				if (so && le32(s + 36) && ty != 1 && ty != 12 && so < first) first = so; /* (not one without bytes in the file) */
			}
		} else if (c == 0x1d) m->sig = 1;
		at += l;
	}
	m->room = first != 0xffffffffu && first > at ? first - at : 0;
	if (at != 28 + cs) return 0;
	return 1;
}
/* 1 signed now, 0 not one that needs it, -1 it couldn't be (why) */
static int mo_sign(const char *path, const char **why) {
	struct stat st;
	unsigned char *b = NULL, *cd;
	mo_t m;
	const char *id = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	size_t n, code, pages, idl = strlen(id) + 1, cdl, hoff, total, sigl, i;
	uint32_t cs;
	char tmp[1200];
	int fd = open(path, O_RDONLY), r = -1;
	*why = "can't read it";
	if (fd < 0) return -1;
	if (fstat(fd, &st) || !S_ISREG(st.st_mode)) goto out;
	n = (size_t)st.st_size, r = 0;
	if (n < 4096 || st.st_size > (off_t)(64 << 20)) goto out;
	{
		unsigned char h[4];
		if (pread(fd, h, 4, 0) != 4 || le32(h) != 0xfeedfaceu) goto out;
	}
	r = -1;
	code = (n + 15) & ~(size_t)15, pages = (code + 4095) / 4096;
	hoff = 44 + idl + 40, cdl = hoff + 20 * pages; /* two special hashes: (none, the requirements) */
	total = 28 + cdl + 12, sigl = (total + 15) & ~(size_t)15;
	*why = "no memory";
	if (!(b = calloc(1, code + sigl))) goto out;
	*why = "can't read it";
	if (pread(fd, b, n, 0) != (ssize_t)n) goto out;
	if (!mo_read(b, n, &m)) { *why = "its header is odd"; goto out; }
	if (m.sig || (m.type != 2 && m.type != 6 && m.type != 7 && m.type != 8)) { r = 0; goto out; }
	if (!m.link_at || (size_t)m.link_off + m.link_fsz != n) { *why = "its last part isn't at its end"; goto out; }
	if (m.room < 16) { *why = "no room in its header"; goto out; }
	cs = (uint32_t)le32(b + 20);
	le32p(b + 28 + cs, 0x1d), le32p(b + 32 + cs, 16), le32p(b + 36 + cs, (uint32_t)code), le32p(b + 40 + cs, (uint32_t)sigl);
	le32p(b + 16, (uint32_t)le32(b + 16) + 1), le32p(b + 20, cs + 16);
	{
		uint32_t fs = (uint32_t)(code + sigl - m.link_off), vs = (fs + 4095) & ~4095u;
		le32p(b + m.link_at + 36, fs);
		if (vs > m.link_vsz) le32p(b + m.link_at + 28, vs);
	}
	be32p(b + code, 0xfade0cc0u), be32p(b + code + 4, (uint32_t)total), be32p(b + code + 8, 2);
	be32p(b + code + 12, 0), be32p(b + code + 16, 28), be32p(b + code + 20, 2), be32p(b + code + 24, (uint32_t)(28 + cdl));
	cd = b + code + 28;
	be32p(cd, 0xfade0c02u), be32p(cd + 4, (uint32_t)cdl), be32p(cd + 8, 0x20001), be32p(cd + 12, 0), be32p(cd + 16, (uint32_t)hoff);
	be32p(cd + 20, 44), be32p(cd + 24, 2), be32p(cd + 28, (uint32_t)pages), be32p(cd + 32, (uint32_t)code);
	cd[36] = 20, cd[37] = 1, cd[38] = 0, cd[39] = 12; /* SHA-1, 4 KB pages */
	memcpy(cd + 44, id, idl);
	be32p(cd + cdl, 0xfade0c01u), be32p(cd + cdl + 4, 12), be32p(cd + cdl + 8, 0); /* the requirements: none */
	sha1_(cd + cdl, 12, cd + hoff - 40);
	for (i = 0; i < pages; i++) sha1_(b + i * 4096, code - i * 4096 < 4096 ? code - i * 4096 : 4096, cd + hoff + 20 * i);
	*why = "can't write it";
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", path) >= (int)sizeof tmp) goto out;
	close(fd);
	unlink(tmp);
	if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto out;
	if (write_all(fd, b, code + sigl) || fchown(fd, st.st_uid, st.st_gid) || fchmod(fd, st.st_mode & 07777) || close(fd) || (fd = -1, rename(tmp, path))) {
		(void)unlink(tmp);
		goto out;
	}
	r = 1;
out:
	if (fd >= 0) close(fd);
	free(b);
	return r;
}
static struct { unsigned done, bad; char first[160]; } sgn;
static void sign_all(const char *dir, int depth) {
	DIR *d = depth < 40 ? opendir(dir) : NULL;
	struct dirent *e;
	char p[1024];
	struct stat st;
	const char *why;
	if (!d) return;
	while ((e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || strstr(e->d_name, ".thr0wback-new") || (!depth && !strcmp(e->d_name, "dev"))) continue;
		if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p || lstat(p, &st)) continue;
		if (S_ISDIR(st.st_mode)) sign_all(p, depth + 1);
		else if (S_ISREG(st.st_mode)) {
			int r = mo_sign(p, &why);
			if (r > 0) sgn.done++;
			else if (r < 0 && !sgn.bad++) snprintf(sgn.first, sizeof sgn.first, "%s: %s", e->d_name, why);
		}
	}
	closedir(d);
}

/* ---------- (0.1.151) Import IPA: an app from a file on iOS 4 into iOS 3's and iOS 2's folder ----------
 * ios3_boot ipas          lists the .ipa files in the places apps and iFile put them (each with a number)
 * ios3_boot ipa-<n>-<t>   puts file n in iOS 3 (t 3), iOS 2 (2) or both (b), or takes it out again (r)
 * It goes in /Applications, as Cydia's apps do. It never replaces an app that isn't an imported one (they have a mark).
 * An app that is locked (bought: encrypted for one account), or made for a newer iOS or another chip, is refused. */
#define IPA_MAX 40
#define IPA_MARK "Thr0wback-import.txt"
static const char *ipa_list = "/private/var/root/thr0wback-ipas.txt";
static struct { char path[700]; time_t t; } ipaf[IPA_MAX];
static int nipaf;

typedef struct {
	int fd, n;
	unsigned long long size;
	unsigned char *cd;
	size_t cl;
	int (*init)(z_stream *, int, const char *, int), (*inf)(z_stream *, int), (*end)(z_stream *);
	unsigned long (*crc)(unsigned long, const unsigned char *, unsigned);
} zf_t;
typedef struct { char name[700]; int method, flags, link; unsigned long long csize, usize, off; unsigned long crc; } ze_t;
static void zf_close(zf_t *z) {
	if (z->fd >= 0) close(z->fd);
	free(z->cd), z->cd = NULL, z->fd = -1;
}
static int zf_open(zf_t *z, const char *path) {
	unsigned char *tail = NULL, *p;
	size_t tl;
	struct stat st;
	void *l = dlopen("/usr/lib/libz.1.dylib", RTLD_LAZY);
	memset(z, 0, sizeof *z);
	if (!l) l = dlopen("/usr/lib/libz.dylib", RTLD_LAZY);
	if (!l) l = dlopen("libz.so.1", RTLD_LAZY);
	if ((z->fd = open(path, O_RDONLY | O_NONBLOCK)) < 0 || !l) return zf_close(z), -1;
	z->init = (int (*)(z_stream *, int, const char *, int))dlsym(l, "inflateInit2_"), z->inf = (int (*)(z_stream *, int))dlsym(l, "inflate");
	z->end = (int (*)(z_stream *))dlsym(l, "inflateEnd"), z->crc = (unsigned long (*)(unsigned long, const unsigned char *, unsigned))dlsym(l, "crc32");
	if (!z->init || !z->inf || !z->end || !z->crc || fstat(z->fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 22 || !(tail = malloc(66000))) goto bad;
	z->size = (unsigned long long)st.st_size;
	tl = z->size < 66000 ? (size_t)z->size : 66000;
	if (pread(z->fd, tail, tl, (off_t)(z->size - tl)) != (ssize_t)tl) goto bad;
	for (p = tail + tl - 22; p >= tail && le32(p) != 0x06054b50u; p--)
		;
	if (p < tail) goto bad;
	{
		unsigned long long cd = le32(p + 16), cl = le32(p + 12);
		z->n = (int)le16(p + 10);
		if (cl > (16u << 20) || cd + cl > z->size || z->n > 30000 || !(z->cd = malloc((size_t)cl + 1))) goto bad;
		if (pread(z->fd, z->cd, (size_t)cl, (off_t)cd) != (ssize_t)cl) goto bad;
		z->cl = (size_t)cl;
	}
	free(tail);
	return 0;
bad:
	free(tail);
	zf_close(z);
	return -1;
}
/* the next entry (at: 0 first): 1 one, 0 no more, -1 damaged */
static int zf_next(const zf_t *z, size_t *at, ze_t *e) {
	const unsigned char *c = z->cd + *at;
	size_t nl;
	if (*at + 46 > z->cl) return *at == z->cl ? 0 : -1;
	if (le32(c) != 0x02014b50u) return -1;
	nl = le16(c + 28);
	if (*at + 46 + nl > z->cl || nl >= sizeof e->name || memchr(c + 46, 0, nl)) return -1;
	memcpy(e->name, c + 46, nl), e->name[nl] = 0;
	e->flags = (int)le16(c + 8), e->method = (int)le16(c + 10), e->crc = le32(c + 16), e->csize = le32(c + 20), e->usize = le32(c + 24), e->off = le32(c + 42);
	e->link = c[5] == 3 && ((le32(c + 38) >> 16) & 0170000) == 0120000;
	*at += 46 + nl + le16(c + 30) + le16(c + 32);
	return 1;
}
/* an entry's bytes, to a file (fd) or to memory (m, usize bytes). 0 good */
static int zf_get(const zf_t *z, const ze_t *e, int fd, unsigned char *m) {
	static unsigned char in[65536], ob[65536];
	unsigned char lh[30];
	unsigned long long off, left, got = 0;
	unsigned long crc = 0;
	z_stream s;
	int zr = Z_OK, r = -1;
	if ((e->flags & 1) || (e->method != 0 && e->method != 8) || pread(z->fd, lh, 30, (off_t)e->off) != 30 || le32(lh) != 0x04034b50u) return -1;
	off = e->off + 30ull + le16(lh + 26) + le16(lh + 28);
	if (off + e->csize > z->size) return -1;
	memset(&s, 0, sizeof s);
	if (e->method == 8 && z->init(&s, -15, ZLIB_VERSION, (int)sizeof s) != Z_OK) return -1;
	for (left = e->csize; left > 0 || (e->method == 8 && zr != Z_STREAM_END);) {
		size_t k = left < sizeof in ? (size_t)left : sizeof in;
		if (e->method == 8 && zr == Z_STREAM_END) goto out;
		if (!k && e->method == 8 && s.avail_out) goto out; /* (it ends too early) */
		if (k && pread(z->fd, in, k, (off_t)off) != (ssize_t)k) goto out;
		off += k, left -= k;
		s.next_in = in, s.avail_in = (unsigned)k;
		do {
			const unsigned char *o = in;
			size_t g = k;
			if (e->method == 8) {
				s.next_out = ob, s.avail_out = sizeof ob;
				zr = z->inf(&s, Z_NO_FLUSH);
				if (zr != Z_OK && zr != Z_STREAM_END && zr != Z_BUF_ERROR) goto out;
				o = ob, g = sizeof ob - s.avail_out;
			}
			if (got + g > e->usize) goto out;
			crc = z->crc(crc, o, (unsigned)g);
			if (m) memcpy(m + got, o, g);
			else if (g && write_all(fd, o, g)) goto out;
			got += g;
		} while (e->method == 8 && zr == Z_OK && !s.avail_out);
	}
	if (got == e->usize && crc == e->crc) r = 0;
out:
	if (e->method == 8) z->end(&s);
	return r;
}

/* ----- Info.plist, the two kinds: XML and binary ----- */
typedef struct { const unsigned char *b; size_t n, tab; int os, rs; unsigned long long num, top; } bp_t;
static unsigned long long bp_int(const unsigned char *p, int n) {
	unsigned long long v = 0;
	while (n-- > 0) v = v << 8 | *p++;
	return v;
}
static int bp_open(bp_t *p, const unsigned char *b, size_t n) {
	unsigned long long t;
	if (n < 40 || memcmp(b, "bplist0", 7)) return -1;
	p->b = b, p->n = n - 32, p->os = b[n - 26], p->rs = b[n - 25];
	p->num = bp_int(b + n - 24, 8), p->top = bp_int(b + n - 16, 8), t = bp_int(b + n - 8, 8);
	if (p->os < 1 || p->os > 8 || p->rs < 1 || p->rs > 8 || p->num > n || t > p->n || p->num * (unsigned)p->os > p->n - t) return -1;
	p->tab = (size_t)t;
	return 0;
}
/* object i: its kind (the high half of its first byte), its count and where its bytes start. -1 bad */
static int bp_obj(const bp_t *p, unsigned long long i, unsigned long long *cnt, size_t *at) {
	unsigned long long o;
	int k, c;
	if (i >= p->num) return -1;
	o = bp_int(p->b + p->tab + (size_t)i * (size_t)p->os, p->os);
	if (o >= p->tab) return -1;
	k = p->b[o] >> 4, c = p->b[o] & 15, o++;
	if (k != 1 && c == 15 && k >= 4) {
		int l;
		if (o >= p->tab || p->b[o] >> 4 != 1) return -1;
		l = 1 << (p->b[o] & 15), o++;
		if (l > 8 || o + (unsigned)l > p->tab) return -1;
		*cnt = bp_int(p->b + o, l), o += (unsigned)l;
	} else *cnt = (unsigned long long)c;
	if (*cnt > p->n) return -1;
	{
		unsigned long long len = k == 1 ? 1ull << (c < 4 ? c : 4) : k == 5 || k == 4 ? *cnt : k == 6 ? *cnt * 2 : k == 10 ? *cnt * (unsigned)p->rs : k == 13 ? *cnt * 2 * (unsigned)p->rs : 0;
		if (o + len > p->tab) return -1;
	}
	*at = (size_t)o;
	return k;
}
static int bp_str(const bp_t *p, unsigned long long i, char *out, size_t sz) {
	unsigned long long c, j;
	size_t at, l = 0;
	int k = bp_obj(p, i, &c, &at);
	if (k != 5 && k != 6) return -1;
	for (j = 0; j < c && l + 4 < sz; j++) {
		unsigned u = k == 5 ? p->b[at + j] : (unsigned)p->b[at + 2 * j] << 8 | p->b[at + 2 * j + 1];
		if (u < 0x80) out[l++] = (char)u;
		else if (u < 0x800) out[l++] = (char)(0xc0 | u >> 6), out[l++] = (char)(0x80 | (u & 63));
		else if (u >= 0xd800 && u < 0xe000) out[l++] = '?';
		else out[l++] = (char)(0xe0 | u >> 12), out[l++] = (char)(0x80 | ((u >> 6) & 63)), out[l++] = (char)(0x80 | (u & 63));
	}
	out[l] = 0;
	return 0;
}
/* the string at key, or an array's (or one) number(s) as a list "1 2". 0 there */
static int pl_get(const unsigned char *b, size_t n, const char *key, char *out, size_t sz) {
	bp_t p;
	out[0] = 0;
	if (!bp_open(&p, b, n)) {
		unsigned long long c, i;
		size_t at;
		char k[128];
		if (bp_obj(&p, p.top, &c, &at) != 13) return -1;
		for (i = 0; i < c; i++) {
			unsigned long long v, vc, j;
			size_t va, l = 0;
			int kd;
			if (bp_str(&p, bp_int(b + at + i * (unsigned)p.rs, p.rs), k, sizeof k) || strcmp(k, key)) continue;
			v = bp_int(b + at + (c + i) * (unsigned)p.rs, p.rs);
			if (!bp_str(&p, v, out, sz)) return 0;
			kd = bp_obj(&p, v, &vc, &va);
			if (kd == 1) return snprintf(out, sz, "%llu", bp_int(b + va, 1 << (vc < 3 ? vc : 3))), 0;
			if (kd != 10) return -1;
			for (j = 0; j < vc && l + 24 < sz; j++) {
				unsigned long long e = bp_int(b + va + j * (unsigned)p.rs, p.rs), ec;
				size_t ea;
				char s[24];
				if (bp_str(&p, e, s, sizeof s)) {
					if (bp_obj(&p, e, &ec, &ea) != 1) continue;
					snprintf(s, sizeof s, "%llu", bp_int(b + ea, 1 << (ec < 3 ? ec : 3)));
				}
				l += (size_t)snprintf(out + l, sz - l, "%s%s", l ? " " : "", s);
			}
			return 0;
		}
		return -1;
	}
	{ /* XML (b ends with a 0) */
		char k[160];
		const char *s, *e;
		size_t l = 0;
		snprintf(k, sizeof k, "<key>%s</key>", key);
		if (!(s = strstr((const char *)b, k))) return -1;
		s += strlen(k), s += strspn(s, " \t\r\n");
		if (!strncmp(s, "<array>", 7)) {
			e = strstr(s, "</array>");
			for (s += 7; e && s < e && l + 24 < sz;) {
				const char *v = strchr(s, '>');
				if (!v || v >= e) break;
				if (v[1] >= '0' && v[1] <= '9') l += (size_t)snprintf(out + l, sz - l, "%s%d", l ? " " : "", atoi(v + 1));
				s = v + 1;
			}
			return 0;
		}
		if (strncmp(s, "<string>", 8) && strncmp(s, "<integer>", 9)) return -1;
		s = strchr(s, '>') + 1;
		if (!(e = strchr(s, '<'))) return -1;
		while (s < e && l + 2 < sz) {
			if (!strncmp(s, "&amp;", 5)) out[l++] = '&', s += 5;
			else if (!strncmp(s, "&lt;", 4)) out[l++] = '<', s += 4;
			else if (!strncmp(s, "&gt;", 4)) out[l++] = '>', s += 4;
			else out[l++] = *s++;
		}
		out[l] = 0;
		return 0;
	}
}

typedef struct {
	zf_t z;
	char dir[260], name[128], id[160], exe[200], min[24], fam[64]; /* dir: "X.app" */
	unsigned long long total;
} ipa_t;
static void clean_line(char *s) {
	for (; *s; s++)
		if ((unsigned char)*s < ' ' || *s == 127 || *s == '|') *s = ' ';
}
static int plain_name(const char *s) { /* one name, not a way out of its folder */
	return s[0] && strcmp(s, ".") && strcmp(s, "..") && !strchr(s, '/');
}
/* opens an IPA and reads what it is. why: what's wrong */
static int ipa_open(ipa_t *a, const char *path, const char **why) {
	ze_t e;
	size_t at = 0;
	int r;
	unsigned char *b;
	memset(a, 0, sizeof *a);
	*why = "it's damaged, or not an IPA";
	if (zf_open(&a->z, path)) return -1;
	while ((r = zf_next(&a->z, &at, &e)) > 0) {
		const char *s;
		size_t l;
		a->total += e.usize;
		if (strncmp(e.name, "Payload/", 8) || !(s = strchr(e.name + 8, '/')) || strcmp(s, "/Info.plist")) continue;
		l = (size_t)(s - e.name - 8);
		if (l < 5 || l >= sizeof a->dir || strncmp(s - 4, ".app", 4) || a->dir[0]) continue;
		memcpy(a->dir, e.name + 8, l), a->dir[l] = 0;
		if (e.usize > (4u << 20) || !(b = calloc(1, (size_t)e.usize + 1))) goto bad;
		if (zf_get(&a->z, &e, -1, b)) {
			free(b);
			goto bad;
		}
		(void)pl_get(b, (size_t)e.usize, "CFBundleIdentifier", a->id, sizeof a->id);
		(void)pl_get(b, (size_t)e.usize, "CFBundleExecutable", a->exe, sizeof a->exe);
		(void)pl_get(b, (size_t)e.usize, "MinimumOSVersion", a->min, sizeof a->min);
		(void)pl_get(b, (size_t)e.usize, "UIDeviceFamily", a->fam, sizeof a->fam);
		if (pl_get(b, (size_t)e.usize, "CFBundleDisplayName", a->name, sizeof a->name) || !a->name[0] || strchr(a->name, '$')) (void)pl_get(b, (size_t)e.usize, "CFBundleName", a->name, sizeof a->name);
		free(b);
		if (!a->name[0]) snprintf(a->name, sizeof a->name, "%.*s", (int)(l - 4 > 120 ? 120 : l - 4), a->dir);
	}
	if (r < 0) goto bad;
	*why = "there's no app in it";
	if (!a->dir[0] || !plain_name(a->dir) || a->dir[0] == '.' || !plain_name(a->exe) || !a->id[0]) goto bad;
	clean_line(a->name), clean_line(a->min);
	return 0;
bad:
	zf_close(&a->z);
	return -1;
}
static int ver_cmp(const char *a, const char *b) {
	int i;
	for (i = 0; i < 4; i++) {
		int x = atoi(a), y = atoi(b);
		if (x != y) return x < y ? -1 : 1;
		a += strspn(a, "0123456789"), b += strspn(b, "0123456789");
		a += *a == '.', b += *b == '.';
	}
	return 0;
}
/* what stops it in this iOS (o 3 or 2): NULL nothing its Info.plist knows */
static const char *ipa_stops(const ipa_t *a, int o) {
	static char w[80];
	if (!strncmp(a->id, "com.apple.", 10)) return "it's one of Apple's own";
	if (a->fam[0] && !strchr(a->fam, '1')) return "it's only for iPad";
	if (a->min[0] && ver_cmp(a->min, ver_fam[o] ? ver_fam[o]->v : ver_first(o)->v) > 0) return snprintf(w, sizeof w, "it needs iOS %s", a->min), w;
	return NULL;
}

static void ipa_scan(const char *dir, int depth) {
	DIR *d = opendir(dir);
	struct dirent *e;
	struct stat st;
	char p[700];
	if (!d) return;
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name);
		if (e->d_name[0] == '.' || !strcmp(e->d_name, "DCIM") || !strcmp(e->d_name, "iTunes_Control") || !strcmp(e->d_name, "PhotoData")) continue;
		if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p || strpbrk(p, "\r\n") || lstat(p, &st)) continue;
		if (S_ISDIR(st.st_mode)) {
			if (depth > 0 && !(l > 4 && !strcmp(e->d_name + l - 4, ".app"))) ipa_scan(p, depth - 1);
		} else if (S_ISREG(st.st_mode) && l > 4 && !strcasecmp(e->d_name + l - 4, ".ipa")) {
			int i, j;
			for (i = 0; i < nipaf && ipaf[i].t >= st.st_mtime; i++) /* the newest first */
				;
			if (i >= IPA_MAX) continue;
			if (nipaf < IPA_MAX) nipaf++;
			for (j = nipaf - 1; j > i; j--) ipaf[j] = ipaf[j - 1];
			snprintf(ipaf[i].path, sizeof ipaf[i].path, "%s", p), ipaf[i].t = st.st_mtime;
		}
	}
	closedir(d);
}
/* is this app in the folder now, put there by us: 1; another one with that name: -1 */
static int ipa_in(const char *dir) {
	char p[1100], q[1200];
	struct stat st;
	if (snprintf(p, sizeof p, "%s/Applications/%s", mnt, dir) >= (int)sizeof p || lstat(p, &st)) return 0;
	snprintf(q, sizeof q, "%s/" IPA_MARK, p);
	return S_ISDIR(st.st_mode) && !lstat(q, &st) ? 1 : -1;
}
static int ipas_cmd(void) {
#ifdef TEST
	const char *const at[] = {inst_var, NULL};
	static const int dp[] = {1};
#else
	static const char *const at[] = {"/private/var/mobile/Documents", "/private/var/mobile/Media", "/private/var/mobile/Downloads", "/private/var/mobile/Library/Downloads",
	                                 "/private/var/mobile/Applications", "/private/var/root/Documents", "/private/var/mobile", "/private/var/root", NULL};
	static const int dp[] = {3, 4, 3, 3, 3, 2, 0, 0};
#endif
	int i, k, fd, in[IPA_MAX][2], three, two = 0;
	static ipa_t a;
	const char *why;
	for (i = 0; at[i]; i++) ipa_scan(at[i], dp[i]);
	if ((fd = open(ipa_list, O_WRONLY | O_CREAT | O_TRUNC, 0600)) < 0) return printf("FAILED: can't save the list: %s\n", strerror(errno)), 1;
	for (i = 0; i < nipaf; i++)
		if (write_all(fd, ipaf[i].path, strlen(ipaf[i].path)) || write_all(fd, "\n", 1)) break;
	close(fd);
	memset(in, 0, sizeof in);
	os3_setup(), three = os_ok();
	for (k = 0; k < 2; k++) {
		if (k) os2_setup(), two = os_ok();
		for (i = 0; i < nipaf; i++)
			if (!ipa_open(&a, ipaf[i].path, &why)) in[i][k] = ipa_in(a.dir) == 1, zf_close(&a.z);
	}
	printf("has: %s%s\n", three ? "3" : "", two ? "2" : "");
	for (i = 0; i < nipaf; i++) {
		const char *f = strrchr(ipaf[i].path, '/') + 1;
		char file[100];
		snprintf(file, sizeof file, "%s", f), clean_line(file);
		if (ipa_open(&a, ipaf[i].path, &why)) printf("ipa: %d|%s||%s|\n", i, file, why);
		else {
			int no2 = ipa_stops(&a, 2) != NULL;
			const char *w = ipa_stops(&a, 3); /* (last: its words are in one place) */
			printf("ipa: %d|%s|%s%s|%s|%s%s\n", i, a.name, w ? "" : "3", no2 ? "" : "2", w ? w : a.min, in[i][0] ? "3" : "", in[i][1] ? "2" : "");
			zf_close(&a.z);
		}
	}
	printf("ipas: %d\n", nipaf);
	return 0;
}

/* the program for this iOS: one kind of code, not locked, signed. NULL good */
static const char *ipa_program(const char *path, int o) {
	static char w[200];
	unsigned char h[4096], *b = NULL;
	int fd = open(path, O_RDONLY), j;
	ssize_t n;
	uint32_t i, nf, off = 0, len = 0, best = 0, cs, at, nc;
	struct stat st;
	const char *why = "its program can't be read", *sw;
	if (fd < 0 || fstat(fd, &st) || (n = pread(fd, h, sizeof h, 0)) < 32) goto out;
	if (be32(h) == 0xcafebabeu) {
		nf = be32(h + 4);
		if (nf < 1 || nf > 20 || 8 + nf * 20 > (uint32_t)n) goto out;
		for (i = 0; i < nf; i++) {
			const unsigned char *f = h + 8 + 20 * i;
			uint32_t sub = be32(f + 4) & 0xffffff;
			if (be32(f) != 12 || (sub != 6 && sub != 9 && sub != 0) || (sub == 9 && o == 2) || sub + 1 <= best) continue;
			best = sub + 1, off = be32(f + 8), len = be32(f + 12);
		}
		why = o == 2 ? "it's not made for iOS 2's chip (armv6)" : "it's made for a newer chip";
		if (!best) goto out;
	} else {
		len = (uint32_t)st.st_size;
		why = "it's made for a newer chip";
		if (le32(h) != 0xfeedfaceu || le32(h + 4) != 12) goto out;
		i = (uint32_t)le32(h + 8) & 0xffffff;
		if (i != 0 && i != 6 && i != 9) goto out;
		why = "it's not made for iOS 2's chip (armv6)";
		if (i == 9 && o == 2) goto out;
	}
	why = "its program is damaged";
	if (len < 4096 || len > (64u << 20) || (unsigned long long)off + len > (unsigned long long)st.st_size || !(b = malloc(len))) goto out;
	if (pread(fd, b, len, off) != (ssize_t)len || le32(b) != 0xfeedfaceu || le32(b + 4) != 12) goto out;
	nc = (uint32_t)le32(b + 16), cs = (uint32_t)le32(b + 20);
	if (cs > len - 28 || nc > 4096) goto out;
	for (i = 0, at = 28; i < nc; i++) {
		uint32_t c, l;
		if (at + 8 > 28 + cs) goto out;
		c = (uint32_t)le32(b + at), l = (uint32_t)le32(b + at + 4);
		if (l < 8 || l > 28 + cs - at) goto out;
		if (c == 0x21 && l >= 20 && le32(b + at + 16)) { why = "it's locked: bought in the App Store,\nit only runs where it was bought"; goto out; }
		if (o == 2 && (c == 0x22 || c == 0x80000022u)) { why = "it's built for iOS 3.1 or newer"; goto out; }
		at += l;
	}
	if (off || len != (uint32_t)st.st_size) { /* only the part for this phone */
		int t = open(path, O_WRONLY | O_TRUNC);
		why = "can't write its program";
		if (t < 0) goto out;
		j = write_all(t, b, len);
		if (close(t) || j) goto out;
	}
	if (mo_sign(path, &sw) < 0) { snprintf(w, sizeof w, "its program can't be signed (%s)", sw), why = w; goto out; }
	why = NULL;
out:
	if (fd >= 0) close(fd);
	free(b);
	return why;
}
static int mk_dirs(char *p, size_t from) { /* every folder of p after from (p's last part is a file) */
	size_t i;
	for (i = from; p[i]; i++)
		if (p[i] == '/') {
			p[i] = 0;
			if (mkdir(p, 0755) && errno != EEXIST) return p[i] = '/', -1;
			p[i] = '/';
		}
	return 0;
}
/* puts it in the iOS that's set up now. NULL good */
static const char *ipa_put(ipa_t *a, int o) {
	static char w[300];
	char work[1100], app[1500], p[2300], q[1500];
	const char *why;
	size_t at = 0, pl = strlen(a->dir) + 9, wl;
	struct stat st;
	unsigned long long fr, all;
	ze_t e;
	int r, fd, was;
	if ((why = ipa_stops(a, o))) return why;
	if ((was = ipa_in(a->dir)) < 0) return "that iOS has its own app with this name";
	if (in3(q, sizeof q, "/Applications") || lstat(q, &st) || !S_ISDIR(st.st_mode)) return "its Applications folder isn't there";
	if (a->total > (700ull << 20)) return "it's too big";
	if (!space5(&fr, &all) && fr < a->total + (30ull << 20)) return "not enough free space";
	if (in3(work, sizeof work, "/Thr0wback") || (mkdir(work, 0755) && errno != EEXIST) || in3(work, sizeof work, "/Thr0wback/import.new")) return "can't make a folder";
	rm_rf(work);
	if (mkdir(work, 0755) || snprintf(app, sizeof app, "%s/%s", work, a->dir) >= (int)sizeof app || mkdir(app, 0755)) return "can't make a folder";
	wl = strlen(app) + 1;
	while ((r = zf_next(&a->z, &at, &e)) > 0) {
		const char *rel, *s;
		size_t l = strlen(e.name);
		if (strncmp(e.name, "Payload/", 8) || l <= pl || strncmp(e.name + 8, a->dir, pl - 9) || e.name[pl - 1] != '/') continue;
		rel = e.name + pl;
		why = "it has a file with a strange name";
		for (s = rel; *s;) { /* never out of its folder */
			size_t k = strcspn(s, "/");
			if (!k || (k == 1 && s[0] == '.') || (k == 2 && s[0] == '.' && s[1] == '.')) goto bad;
			s += k, s += *s == '/';
		}
		if (e.link || !strcmp(rel, IPA_MARK)) continue; /* (old apps' only link names their signature's list) */
		why = "can't write its files";
		if (snprintf(p, sizeof p, "%s/%s", app, rel) >= (int)sizeof p || mk_dirs(p, wl)) goto bad;
		if (p[strlen(p) - 1] == '/') continue;
		if ((fd = open(p, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) goto bad;
		r = zf_get(&a->z, &e, fd, NULL);
		(void)fchmod(fd, strcmp(rel, a->exe) ? 0644 : 0755);
		if (close(fd) || r) { why = "it's damaged (or the phone is full)"; goto bad; }
	}
	why = "it's damaged";
	if (r < 0) goto bad;
	snprintf(p, sizeof p, "%s/%s", app, a->exe);
	if ((why = ipa_program(p, o))) goto bad;
	(void)chmod(p, 0755);
	sign_all(app, 1); /* (its own libraries, if it has any) */
	why = "can't write its files";
	snprintf(p, sizeof p, "%s/" IPA_MARK, app);
	if ((fd = open(p, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) goto bad;
	r = write_all(fd, a->id, strlen(a->id));
	if (close(fd) || r) goto bad;
	snprintf(q, sizeof q, "%s/Applications/%s", mnt, a->dir);
	if (was) rm_rf(q); /* (an imported one: this one takes its place) */
	if (rename(app, q)) { snprintf(w, sizeof w, "can't put it in Applications: %s", strerror(errno)), why = w; goto bad; }
	rm_rf(work);
	return NULL;
bad:
	rm_rf(work);
	return why;
}
/* that iOS makes its list of apps again at its next start; and the folder apps save their files in */
static void ipa_fresh(void) {
	char p[1100];
	if (!in3(p, sizeof p, "/private/var/mobile/Library/Caches/com.apple.mobile.installation.plist")) (void)unlink(p);
	if (!in3(p, sizeof p, "/private/var/mobile/Documents") && !mkdir(p, 0755) && lchown(p, 501, 501)) { /* (it stays root's then) */ }
}

/* ---------- (0.1.160) the shared folder: one folder in iOS 4 and in iOS 3 ----------
 * /private/var/mobile/Media/Shared is in both. iOS 3 only sees its own folder, so its Shared can't be iOS 4's: at each start
 * of iOS 3, and each time the app opens in iOS 4, what's new on one side gets a second name on the other (a hard link: the
 * same file, no space used; iOS 3 on #5 gets a copy). What was the same last time is written down inside iOS 3's folder, so
 * something deleted on one side goes on the other too, but only if it wasn't changed since. Links and names that start with
 * a dot are never touched. In iOS 3 the app Shared (shared/) shows it */
static const char *shared4 = "/private/var/mobile/Media/Shared", *shared_src = "/usr/libexec/thr0wback/Shared.app";
#define SHARED3 "/private/var/mobile/Media/Shared"
#define SHARED_LIST "/Thr0wback/shared.txt"
#define SHARED_MAX 3000
static char *sh_was;    /* the names that were the same last time, "\nname\n..." (NULL: no list) */
static time_t sh_at;    /* and when */
static int sh_new, sh_gone, sh_bad, sh_n;
static char sh_note[160];
static int sh_had(const char *rel) {
	char k[1100];
	return sh_was && snprintf(k, sizeof k, "\n%s\n", rel) < (int)sizeof k && strstr(sh_was, k) != NULL;
}
static int sh_mkdir(const char *p) { /* iOS's own user's, as everything in Media */
	if (mkdir(p, 0755)) return errno == EEXIST ? 0 : -1;
	if (lchown(p, 501, 501)) { /* (it stays root's then: it can still be read) */ }
	return 0;
}
static int sh_put(const char *a, const char *b, const struct stat *st) { /* file a as b too */
	struct timeval t[2];
	if (!(st->st_mode & S_IROTH)) (void)chmod(a, (st->st_mode & 07777) | 0444);
	if (!link(a, b)) return 0;
	if (errno != EXDEV || st->st_size > (50 << 20) || copy_file(a, b, 0644, 501, 501)) return -1;
	memset(t, 0, sizeof t), t[0].tv_sec = t[1].tv_sec = st->st_mtime;
	(void)utimes(b, t);
	return 0;
}
/* folder a/rel against b/rel: what's in a. out: where the names go (the last round) */
static void sh_walk(const char *a, const char *b, const char *rel, int depth, FILE *out) {
	char pa[1100], pb[1100], rl[1100];
	struct dirent *e;
	struct stat sa, sb;
	DIR *d;
	if (snprintf(pa, sizeof pa, "%s/%s", a, rel) >= (int)sizeof pa || !(d = opendir(pa))) return;
	while ((e = readdir(d))) {
		size_t l = strlen(e->d_name);
		int there;
		if (e->d_name[0] == '.' || strchr(e->d_name, '\n') || (l > 14 && !strcmp(e->d_name + l - 14, ".thr0wback-new"))) continue;
		if (snprintf(rl, sizeof rl, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name) >= (int)sizeof rl ||
		    snprintf(pa, sizeof pa, "%s/%s", a, rl) >= (int)sizeof pa || snprintf(pb, sizeof pb, "%s/%s", b, rl) >= (int)sizeof pb || lstat(pa, &sa)) {
			sh_bad++;
			continue;
		}
		if (!S_ISDIR(sa.st_mode) && !S_ISREG(sa.st_mode)) continue;
		if (++sh_n > 3 * SHARED_MAX) break;
		there = !lstat(pb, &sb);
		if (S_ISDIR(sa.st_mode)) {
			if (depth > 5) { sh_bad++; continue; }
			if (there && !S_ISDIR(sb.st_mode)) { sh_bad++; continue; } /* (a file with the folder's name: both stay) */
			if (!there && !sh_had(rl) && (out || sh_mkdir(pb))) { sh_bad++; continue; }
			if (!there && sh_had(rl) && !out) { /* deleted there: what's in it and wasn't changed goes, then the folder if it's empty */
				sh_walk(a, b, rl, depth + 1, out);
				if (lstat(pb, &sb) && !rmdir(pa)) sh_gone++;
				continue;
			}
			if (out && there) fprintf(out, "%s\n", rl);
			sh_walk(a, b, rl, depth + 1, out);
			continue;
		}
		if (out) {
			if (there && S_ISREG(sb.st_mode)) fprintf(out, "%s\n", rl);
			continue;
		}
		if (!there) {
			char *s;
			if (sh_had(rl) && sa.st_mtime <= sh_at) { /* deleted there */
				if (unlink(pa)) sh_bad++;
				else sh_gone++;
				continue;
			}
			for (s = pb + strlen(b) + 1; (s = strchr(s, '/')); s++) { *s = 0; (void)sh_mkdir(pb); *s = '/'; } /* (its folder was deleted there) */
			if (sh_put(pa, pb, &sa)) sh_bad++;
			else sh_new++;
			continue;
		}
		if (!S_ISREG(sb.st_mode) || (sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino) || (sa.st_mtime == sb.st_mtime && sa.st_size == sb.st_size)) continue;
		if (sa.st_mtime < sb.st_mtime) continue; /* (the other round does it) */
		{ /* changed here: it takes the other's place. The other was changed too: it stays, as name.old */
			char old[1110], nw[1120];
			snprintf(old, sizeof old, "%s.old", pb), snprintf(nw, sizeof nw, "%s.thr0wback-new", pb);
			(void)unlink(nw);
			if (sh_put(pa, nw, &sa)) { sh_bad++; continue; }
			if ((!sh_was || !sh_had(rl) || sb.st_mtime > sh_at) && rename(pb, old)) { (void)unlink(nw), sh_bad++; continue; }
			if (rename(nw, pb)) sh_bad++;
			else sh_new++;
		}
	}
	closedir(d);
}
static int sh_dir(const char *p) { struct stat st; return !lstat(p, &st) && S_ISDIR(st.st_mode); }
static void shared_sync(void) {
	static const char *const up[] = {"/private/var/mobile", "/private/var/mobile/Media"};
	char b[1100], lf[1100], tmp[1200], up4[1100], *s;
	int had4 = sh_dir(shared4), had3, i;
	struct stat st;
	long n;
	FILE *f;
	sh_new = sh_gone = sh_bad = sh_n = 0, sh_note[0] = 0;
	snprintf(up4, sizeof up4, "%s", shared4);
	if ((s = strrchr(up4, '/'))) *s = 0;
	if (in3(b, sizeof b, SHARED3) || in3(lf, sizeof lf, SHARED_LIST) || !sh_dir(up4)) return;
	for (i = 0; i < 2; i++)
		if (in3(tmp, sizeof tmp, up[i]) || (!sh_dir(tmp) && (i == 0 || sh_mkdir(tmp)))) return;
	had3 = sh_dir(b);
	if (sh_mkdir(shared4) || sh_mkdir(b) || !sh_dir(shared4) || !sh_dir(b)) { snprintf(sh_note, sizeof sh_note, "its folder can't be made"); return; }
	if (!had4) { /* the first time: says what it's for */
		static const char hi[] = "This is the shared folder.\n\nIn iOS 4: put files in /var/mobile/Media/Shared (with iFile or a computer).\n"
		                         "In iOS 3: open the app Shared. They're there.\n\nIt works the other way too.\n";
		int fd;
		snprintf(tmp, sizeof tmp, "%s/Read me.txt", shared4);
		if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0644)) >= 0) {
			(void)write_all(fd, hi, sizeof hi - 1);
			if (fchown(fd, 501, 501)) { /* (root's then) */ }
			close(fd);
		}
	}
	/* one of the two is new: nothing was deleted, it's only empty */
	if (had4 && had3 && !stat(lf, &st) && st.st_size < (4 << 20) && (sh_was = malloc((size_t)st.st_size + 2))) {
		sh_was[0] = '\n', n = read_file(lf, sh_was + 1, (size_t)st.st_size + 1);
		if (n < 0) free(sh_was), sh_was = NULL;
		sh_at = st.st_mtime;
	}
	sh_walk(shared4, b, "", 0, NULL);
	if (sh_n <= 3 * SHARED_MAX) sh_n = 0, sh_walk(b, shared4, "", 0, NULL);
	free(sh_was), sh_was = NULL;
	(void)unlink(lf);
	if (sh_n > 3 * SHARED_MAX) { snprintf(sh_note, sizeof sh_note, "too many files (more than %d)", SHARED_MAX); return; }
	sh_n = 0;
	if (in3(tmp, sizeof tmp, "/Thr0wback") || (!sh_dir(tmp) && mkdir(tmp, 0755))) return;
	snprintf(tmp, sizeof tmp, "%s.new", lf);
	if ((f = fopen(tmp, "w"))) {
		int e;
		sh_walk(shared4, b, "", 0, f);
		e = fflush(f) || fsync(fileno(f)) || ferror(f);
		if (fclose(f) || e || rename(tmp, lf)) (void)unlink(tmp);
	}
	snprintf(sh_note, sizeof sh_note, "%d in it, %d new, %d deleted%s", sh_n, sh_new, sh_gone, sh_bad ? ", some couldn't be shared" : "");
}
/* the app Shared into iOS 3 (again when it's a newer one). 1: there */
static int shared_app(void) {
	static const char *const fs[] = {"Info.plist", "Icon.png", "Shared", NULL};
	static char x[262144], y[262144];
	char a[1100], b[1100];
	struct stat st;
	long n, m;
	int i, nw = 0;
	if (in3(b, sizeof b, "/Applications/Shared.app")) return 0;
	if (!lstat(b, &st)) { /* another app with this name: never touched */
		if (!S_ISDIR(st.st_mode) || in3(b, sizeof b, "/Applications/Shared.app/Info.plist") ||
		    (read_file(b, x, sizeof x) > 0 && !strstr(x, "com.thr0wback.shared"))) return 0;
	} else if (stat(shared_src, &st) || mkdir(b, 0755)) return 0;
	for (i = 0; fs[i]; i++) {
		int fa, fb, same = 0;
		char rel[100];
		snprintf(a, sizeof a, "%s/%s", shared_src, fs[i]), snprintf(rel, sizeof rel, "/Applications/Shared.app/%s", fs[i]);
		if (in3(b, sizeof b, rel)) return 0;
		if ((fa = open(a, O_RDONLY)) < 0) return 0;
		n = read(fa, x, sizeof x), close(fa);
		if ((fb = open(b, O_RDONLY)) >= 0) m = read(fb, y, sizeof y), close(fb), same = n > 0 && n == m && !memcmp(x, y, (size_t)n);
		if (same) continue;
		if (copy_file(a, b, i == 2 ? 0755 : 0644, 0, 0)) return 0;
		nw = 1;
	}
	if (nw) ipa_fresh();
	return 1;
}
static void shared_go(void) { /* at iOS 3's start: never stops it */
	int app = shared_app();
	shared_sync();
	printf("Shared folder: %s\n", sh_note[0] ? sh_note : "not there");
	(void)app;
}
static int ipa_ok_cmd(const char *c) { /* ipa-<0 to 39>-<3, 2, b or r> */
	int n = 0;
	if (strncmp(c, "ipa-", 4)) return 0;
	for (c += 4; *c >= '0' && *c <= '9' && n < 3; c++) n++;
	return n > 0 && n < 3 && c[0] == '-' && c[1] && strchr("32br", c[1]) && !c[2];
}
static int ipa_cmd(const char *c) {
	static ipa_t a;
	static char lb[IPA_MAX * 702];
	int n = atoi(c + 4), t = c[strlen(c) - 1], k, good = 0, i;
	char *s = lb, *e;
	const char *why;
	char err[600];
	printf("ios3_boot %s import\n", VERSION);
	if (!inst_lock_get(1)) return printf("FAILED: an iOS is being installed right now.\n"), 1;
	if (read_file(ipa_list, lb, sizeof lb) < 0) return printf("FAILED: no list yet.\n"), 1;
	for (i = 0; i < n && (s = strchr(s, '\n')); i++) s++;
	if (!s || !(e = strchr(s, '\n'))) return printf("FAILED: that file isn't in the list.\n"), 1;
	*e = 0;
	if (ipa_open(&a, s, &why)) return printf("FAILED: %s.\n", why), 1;
	for (k = 3; k >= 2; k--) {
		if (t != 'b' && t != 'r' && t != '0' + k) continue;
		if (k == 3) os3_setup();
		else os2_setup();
		if (!os_ok()) {
			if (t != 'r') printf("%s: not installed\n", os_name);
			continue;
		}
		if (mount5(1, err, sizeof err)) {
			printf("%s: %s\n", os_name, err);
			continue;
		}
		if (t == 'r') {
			char p[1500];
			if (ipa_in(a.dir) == 1) {
				snprintf(p, sizeof p, "%s/Applications/%s", mnt, a.dir);
				rm_rf(p), ipa_fresh();
				if (!ipa_in(a.dir)) good++, printf("%s: taken out\n", os_name);
			}
		} else {
			printf("%s: importing...\n", os_name);
			if ((why = ipa_put(&a, k))) printf("%s: no, %s\n", os_name, why);
			else ipa_fresh(), good++, printf("%s: imported\n", os_name);
		}
		sync();
		unmount5();
	}
	zf_close(&a.z);
	if (good) printf("DONE: %s\n", a.name);
	else printf("FAILED: %s\n", a.name);
	return !good;
}

static const char *ios1test = "/private/var/root/thr0wback-ios1-test.txt";
static const char *ios1dyld2 = "/private/var/ios2/usr/lib/dyld"; /* iOS 2's own loader, if it's on the phone */
#define DYLD1_KEEP "/usr/lib/dyld.ios1"
static char t1f[24000];
static size_t t1n;
static void T1(const char *fmt, ...) {
	va_list ap;
	int k;
	if (t1n >= sizeof t1f - 1) return;
	va_start(ap, fmt);
	k = vsnprintf(t1f + t1n, sizeof t1f - t1n, fmt, ap);
	va_end(ap);
	if (k > 0) t1n += (size_t)k;
	if (t1n > sizeof t1f - 1) t1n = sizeof t1f - 1;
}
/* ---------- (0.1.137) iOS 1's own loader's start ---------- */
/* iOS 4's kernel stops reading iOS 1's loader (dyld) at its start registers (LC_UNIXTHREAD): error 85, the program
 * then runs at 0. The folder's copy gets them written the way iOS 2's has them: kind 1, 17 numbers, all 0 but where
 * it starts (its own __dyld_start) */
/* the value of the name nm in the file b: 1 found */
static int sym_find(const unsigned char *b, size_t n, const char *nm, uint32_t *v) {
	uint32_t nc = (uint32_t)le32(b + 16), at = 28, i, so = 0, sn = 0, to = 0, ts = 0;
	size_t nl = strlen(nm) + 1;
	for (i = 0; i < nc && (size_t)at + 24 <= n; i++) {
		uint32_t l = (uint32_t)le32(b + at + 4);
		if (le32(b + at) == 2) so = (uint32_t)le32(b + at + 8), sn = (uint32_t)le32(b + at + 12), to = (uint32_t)le32(b + at + 16), ts = (uint32_t)le32(b + at + 20);
		if (l < 8 || l > n - at) break;
		at += l;
	}
	if (!sn || so > n || (unsigned long long)sn * 12 > n - so || to > n || ts > n - to) return 0;
	for (i = 0; i < sn; i++) {
		const unsigned char *s = b + so + 12 * (size_t)i;
		uint32_t x = (uint32_t)le32(s);
		if ((s[4] & 0xe0) || (s[4] & 0x0e) != 0x0e || x >= ts || nl > ts - x || memcmp(b + to + x, nm, nl)) continue;
		*v = (uint32_t)le32(s + 8);
		return 1;
	}
	return 0;
}
/* the signature's sums again for the first bytes (its own kind only: mo_sign's): 1 done */
static int mo_resum(unsigned char *b, size_t n, size_t bytes) {
	uint32_t nc = (uint32_t)le32(b + 16), at = 28, i, o = 0, z = 0, ho, ns, lim, co;
	unsigned char *cd;
	for (i = 0; i < nc && (size_t)at + 16 <= n; i++) {
		uint32_t l = (uint32_t)le32(b + at + 4);
		if (le32(b + at) == 0x1d) o = (uint32_t)le32(b + at + 8), z = (uint32_t)le32(b + at + 12);
		if (l < 8 || l > n - at) return 0;
		at += l;
	}
	if (!o || o > n || z > n - o || z < 28 + 44) return 0;
#define BE(p) ((uint32_t)(p)[0] << 24 | (uint32_t)(p)[1] << 16 | (uint32_t)(p)[2] << 8 | (uint32_t)(p)[3])
	co = BE(b + o + 16); /* (0.1.138: ldid's has 3 parts, so not always at 28) */
	if (BE(b + o) != 0xfade0cc0u || BE(b + o + 12) || co < 20 || co > z - 44) return 0;
	cd = b + o + co;
	ho = BE(cd + 16), ns = BE(cd + 28), lim = BE(cd + 32);
	if (BE(cd) != 0xfade0c02u || cd[36] != 20 || cd[37] != 1 || cd[39] != 12 || lim > o || ns != (lim + 4095) / 4096 ||
	    ho > z - co || (unsigned long long)ns * 20 > z - co - ho)
		return 0;
#undef BE
	for (i = 0; i < ns && (size_t)i * 4096 < bytes; i++) sha1_(b + i * 4096, lim - i * 4096 < 4096 ? lim - i * 4096 : 4096, cd + ho + 20 * i);
	return 1;
}
/* 1 written anew, 0 it was right already, -1 it couldn't (why). say: its commands, for the report */
static int dy_fix(const char *path, const char **why) {
	unsigned char *b = NULL;
	struct stat st;
	size_t n;
	mo_t m;
	char tmp[1200];
	uint32_t nc, cs, at, i, k, ua = 0, ul = 0, txt = 0, txe = 0, pc = 0, d;
	int fd = open(path, O_RDONLY), r = -1, right;
	*why = "can't read it";
	if (fd < 0) return -1;
	if (fstat(fd, &st) || st.st_size < 4096 || st.st_size > (off_t)(8 << 20) || !(b = calloc(1, (size_t)st.st_size))) goto out;
	n = (size_t)st.st_size;
	if (pread(fd, b, n, 0) != (ssize_t)n) goto out;
	*why = "its header is odd";
	if (!mo_read(b, n, &m) || m.type != 7) goto out;
	nc = (uint32_t)le32(b + 16), cs = (uint32_t)le32(b + 20);
	T1(" iOS 1's loader:");
	for (at = 28, i = 0; i < nc; i++) { /* (mo_read checked their sizes) */
		uint32_t c = (uint32_t)le32(b + at), l = (uint32_t)le32(b + at + 4);
		if (c == 1 && l >= 56) {
			T1(" [%.16s %lx+%lx file %lx+%lx prot %lx/%lx]", (char *)b + at + 8, le32(b + at + 24), le32(b + at + 28), le32(b + at + 32),
			   le32(b + at + 36), le32(b + at + 40), le32(b + at + 44));
			if (!strncmp((char *)b + at + 8, "__TEXT", 16)) txt = (uint32_t)le32(b + at + 24), txe = txt + (uint32_t)le32(b + at + 28);
		} else
			T1(" [cmd %lx, %lu]", (unsigned long)c, (unsigned long)l);
		if (c == 5 || c == 4) {
			if (!ua) ua = at, ul = l;
			T1(":");
			for (k = 8; k + 4 <= l && k < 8 + 26 * 4; k += 4) T1(" %lx", le32(b + at + k));
		}
		at += l;
	}
	T1("\n");
	*why = "no start registers in it";
	if (!ua) goto out;
	if (!sym_find(b, n, "__dyld_start", &pc) && ul >= 16 + 64 && le32(b + ua + 8) == 1) pc = (uint32_t)le32(b + ua + 16 + 60);
	*why = "where it starts isn't known";
	pc &= ~1u;
	if (!pc || pc < txt || pc >= txe) goto out;
	right = ul == 84 && le32(b + ua) == 5 && le32(b + ua + 8) == 1 && le32(b + ua + 12) == 17 && le32(b + ua + 16 + 60) == pc;
	for (k = 0; k < 17 && right; k++)
		if (k != 15 && le32(b + ua + 16 + 4 * k)) right = 0;
	if (right) {
		r = 0;
		goto out;
	}
	d = ul < 84 ? 84 - ul : 0; /* (longer ones stay as long: 0 after) */
	*why = "no room in its header";
	if (ul > 84) goto shrink;
	if (d) {
		if (m.room < d) goto out;
		memmove(b + ua + 84, b + ua + ul, 28 + cs - (ua + ul));
	}
	goto put;
shrink: /* (the kernel reads kinds until the command ends: exactly one kind in it) */
	memmove(b + ua + 84, b + ua + ul, 28 + cs - (ua + ul));
	memset(b + 28 + cs - (ul - 84), 0, ul - 84);
put:
	cs = cs + 84 - ul;
	le32p(b + 20, cs);
	memset(b + ua, 0, 84);
	le32p(b + ua, 5), le32p(b + ua + 4, 84), le32p(b + ua + 8, 1), le32p(b + ua + 12, 17), le32p(b + ua + 16 + 60, pc);
	*why = "its signature can't be made again";
	if (!mo_read(b, n, &m) || (m.sig && !mo_resum(b, n, 28 + (size_t)cs + ul))) goto out;
	*why = "can't write it";
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", path) >= (int)sizeof tmp) goto out;
	close(fd);
	unlink(tmp);
	if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto out;
	if (write_all(fd, b, n) || fchown(fd, st.st_uid, st.st_gid) || fchmod(fd, st.st_mode & 07777) || fsync(fd) || close(fd) || (fd = -1, rename(tmp, path))) {
		(void)unlink(tmp);
		goto out;
	}
	r = 1;
out:
	if (fd >= 0) close(fd);
	free(b);
	return r;
}
/* (0.1.138) iOS 1's loader only starts programs for the exact chip it finds, and it doesn't know the iPhone 4's (armv7: 9).
 * So the kind of chip written in iOS 1's programs (armv6: 6) becomes this phone's, in its folder only. An armv7 chip runs
 * armv6 code. 1 written, 0 nothing to do, -1 couldn't. */
#ifdef TEST
static int sysctlbyname(const char *k, void *v, size_t *n, void *x, size_t y) { (void)k, (void)v, (void)n, (void)x, (void)y; return -1; }
#endif
static struct { unsigned done, bad, kept, kbad, trim; int kerr; char first[120]; } cpu1;
/* (0.1.139) our signature made a library's last part longer, so it could cover the next library (iOS 1's stand side by
 * side). The kernel reads the signature from the file, so that part ends before it again: its right size, 0 = right already */
static uint32_t mo_trim(const unsigned char *b, const mo_t *m) {
	uint32_t at = 28, i, o = 0, z = 0;
	if ((m->type != 6 && m->type != 8) || !m->sig || !m->link_at) return 0;
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4))
		if (le32(b + at) == 0x1d) o = (uint32_t)le32(b + at + 8), z = (uint32_t)le32(b + at + 12);
	if (o <= m->link_off || !z || m->link_fsz <= o - m->link_off) return 0;
	return o - m->link_off;
}
static void file_times(const char *p, const struct stat *st) { /* (0.1.155) the old file's dates (iOS 2's loader can look at them) */
	struct timeval t[2];
	memset(t, 0, sizeof t);
	t[0].tv_sec = st->st_atime, t[1].tv_sec = st->st_mtime;
	(void)utimes(p, t);
}
static int mo_cpu(const char *path, uint32_t sub, const char **why) {
	static unsigned char h[32768];
	struct stat st;
	uint32_t cut = 0;
	ssize_t hn;
	unsigned char *b = NULL;
	mo_t m;
	char tmp[1200];
	size_t n;
	int fd = open(path, O_RDONLY), r = -1;
	*why = "can't read it";
	if (fd < 0) return -1;
	if (fstat(fd, &st) || !S_ISREG(st.st_mode)) goto out;
	r = 0;
	if (st.st_size < 4096 || st.st_size > (off_t)(64 << 20) || (hn = pread(fd, h, sizeof h, 0)) < 4096 || le32(h) != 0xfeedfaceu || le32(h + 4) != 12) goto out;
	if (le32(h + 12) != 2 && le32(h + 12) != 6 && le32(h + 12) != 8) goto out;
	if (os1 && mo_read(h, (size_t)hn, &m)) cut = mo_trim(h, &m); /* (iOS 2's have Apple's own signatures: no longer ends) */
	if (le32(h + 8) == sub && !cut) goto out;
	r = -1, n = (size_t)st.st_size;
	*why = "no memory";
	if (!(b = malloc(n))) goto out;
	*why = "can't read it";
	if (pread(fd, b, n, 0) != (ssize_t)n) goto out;
	*why = "its header is odd";
	if (!mo_read(b, n, &m)) goto out;
	le32p(b + 8, sub);
	if (os1 && (cut = mo_trim(b, &m))) le32p(b + m.link_at + 36, cut), le32p(b + m.link_at + 28, (cut + 4095) & ~4095u);
	*why = "its signature can't be made again";
	if (m.sig && !mo_resum(b, n, 28 + (size_t)le32(b + 20))) goto out;
	*why = "can't write it";
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", path) >= (int)sizeof tmp) goto out;
	close(fd);
	unlink(tmp);
	if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto out;
	if (write_all(fd, b, n) || fchown(fd, st.st_uid, st.st_gid) || fchmod(fd, st.st_mode & 07777) || close(fd) || (fd = -1, file_times(tmp, &st), rename(tmp, path))) {
		(void)unlink(tmp);
		goto out;
	}
	r = 1;
	if (cut) cpu1.trim++;
out:
	if (fd >= 0) close(fd);
	free(b);
	return r;
}
/* (0.1.139) iOS 1's libraries that stand on each other (each at its own address): their number, the first ones */
#define SEG_MAX 1200
static struct { uint32_t a, e; char n[28]; } segs[SEG_MAX];
static unsigned nsegs;
static void seg_add(const unsigned char *b, const char *path) {
	uint32_t at = 28, i;
	const char *n = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4))
		if (le32(b + at) == 1 && le32(b + at + 28) && le32(b + at + 24) >= 0x10000000u && nsegs < SEG_MAX) {
			segs[nsegs].a = (uint32_t)le32(b + at + 24), segs[nsegs].e = segs[nsegs].a + (uint32_t)le32(b + at + 28);
			snprintf(segs[nsegs++].n, sizeof segs[0].n, "%s", n);
		}
}
static void seg_say(void) {
	unsigned i, j, c = 0;
	uint32_t lo = 0xffffffffu, hi = 0;
	for (i = 0; i < nsegs; i++) {
		if (segs[i].a < lo) lo = segs[i].a;
		if (segs[i].e > hi) hi = segs[i].e;
	}
	T1("libraries' own places: %u, from %x to %x", nsegs, nsegs ? lo : 0, hi);
	for (i = 0; i < nsegs; i++)
		for (j = 0; j < i; j++)
			if (segs[i].a < segs[j].e && segs[j].a < segs[i].e && strcmp(segs[i].n, segs[j].n) && ++c <= 8)
				T1("%s %s/%s %x", c == 1 ? "; on each other:" : ",", segs[j].n, segs[i].n, segs[i].a > segs[j].a ? segs[i].a : segs[j].a);
	T1("; %u on each other\n", c);
}
/* (0.1.139) iOS 1's loader has a special way for iOS 1's libraries (code and data 128 MB apart): the kernel's old shared
 * place, and without it (iOS 4) each library spread over 128 MB somewhere else: only 5 fit. Its normal way puts a library
 * at its own address. So the special way's start jumps to the normal way's: the same words come in, the same go out.
 * Only iOS 1's folder's copy. 1 written, 0 there already, -1 couldn't */
static int sym_pre(const unsigned char *b, size_t n, const char *pre, uint32_t *v, int *thumb, char *nm, size_t nmz) {
	uint32_t nc = (uint32_t)le32(b + 16), at = 28, i, so = 0, sn = 0, to = 0, ts = 0;
	size_t pl = strlen(pre);
	int c = 0;
	for (i = 0; i < nc; i++) { /* (mo_read checked their sizes) */
		if (le32(b + at) == 2) so = (uint32_t)le32(b + at + 8), sn = (uint32_t)le32(b + at + 12), to = (uint32_t)le32(b + at + 16), ts = (uint32_t)le32(b + at + 20);
		at += (uint32_t)le32(b + at + 4);
	}
	if (!sn || so > n || (unsigned long long)sn * 12 > n - so || to > n || ts > n - to) return 0;
	for (i = 0; i < sn; i++) {
		const unsigned char *s = b + so + 12 * (size_t)i;
		uint32_t x = (uint32_t)le32(s);
		if ((s[4] & 0xe0) || (s[4] & 0x0e) != 0x0e || x >= ts || pl >= ts - x || memcmp(b + to + x, pre, pl) || !memchr(b + to + x, 0, ts - x)) continue;
		if (c && (uint32_t)le32(s + 8) == *v) continue;
		c++, *v = (uint32_t)le32(s + 8), *thumb = (s[6] & 8) != 0;
		snprintf(nm, nmz, "%s", (const char *)b + to + x);
	}
	return c;
}
static int dy_map(const char *path, const char **why) {
	unsigned char *b = NULL, w[12];
	struct stat st;
	size_t n, len;
	mo_t m;
	char tmp[1200], n1[160], n2[160];
	uint32_t from = 0, to = 0, at = 28, i, off = 0;
	int fd = open(path, O_RDONLY), r = -1, t1 = 0, t2 = 0, c1, c2;
	*why = "can't read it";
	if (fd < 0) return -1;
	if (fstat(fd, &st) || st.st_size < 4096 || st.st_size > (off_t)(8 << 20) || !(b = malloc((size_t)st.st_size))) goto out;
	n = (size_t)st.st_size;
	if (pread(fd, b, n, 0) != (ssize_t)n) goto out;
	*why = "its header is odd";
	if (!mo_read(b, n, &m) || m.type != 7) goto out;
	n1[0] = n2[0] = 0;
	c1 = sym_pre(b, n, "__ZN16ImageLoaderMachO11mapSegmentsEi", &from, &t1, n1, sizeof n1);
	c2 = sym_pre(b, n, "__ZN11ImageLoader11mapSegmentsEi", &to, &t2, n2, sizeof n2);
	T1(" its two ways: %d %s %x%s, %d %s %x%s\n", c1, n1, from, t1 ? " (thumb)" : "", c2, n2, to, t2 ? " (thumb)" : "");
	*why = "its two ways aren't found";
	if (c1 != 1 || c2 != 1 || from == to || strncmp(n1 + 37, n2 + 32, 5)) goto out; /* ("iyyyR": the same words in) */
	*why = "its code isn't where we thought";
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4)) {
		uint32_t va = (uint32_t)le32(b + at + 24), fo = (uint32_t)le32(b + at + 32), fz = (uint32_t)le32(b + at + 36);
		if (le32(b + at) != 1 || !(le32(b + at + 44) & 4)) continue;
		if (from >= va && from - va < fz && fz - (from - va) >= 12) off = fo + (from - va);
		if (to >= va && to - va < fz) c2 = 2;
	}
	if (!off || off > n - 12 || c2 != 2 || (from & 3) || (to & (t2 ? 1 : 3))) goto out;
	len = 0;
	if (t1) w[0] = 0x78, w[1] = 0x47, w[2] = 0xc0, w[3] = 0x46, len = 4; /* thumb: bx pc; nop */
	if (!t1 && !t2) le32p(w, 0xea000000u | (((to - from - 8) >> 2) & 0xffffffu)), len = 4; /* b */
	else le32p(w + len, 0xe51ff004u), le32p(w + len + 4, to | (uint32_t)t2), len += 8; /* ldr pc, the address after it */
	if (!memcmp(b + off, w, len)) {
		r = 0;
		goto out;
	}
	T1(" its code there: %lx %lx %lx\n", le32(b + off), le32(b + off + 4), le32(b + off + 8));
	memcpy(b + off, w, len);
	*why = "its signature can't be made again";
	if (m.sig && !mo_resum(b, n, off + len)) goto out;
	*why = "can't write it";
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", path) >= (int)sizeof tmp) goto out;
	close(fd);
	unlink(tmp);
	if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto out;
	if (write_all(fd, b, n) || fchown(fd, st.st_uid, st.st_gid) || fchmod(fd, st.st_mode & 07777) || fsync(fd) || close(fd) || (fd = -1, rename(tmp, path))) {
		(void)unlink(tmp);
		goto out;
	}
	r = 1;
out:
	if (fd >= 0) close(fd);
	free(b);
	return r;
}
/* (0.1.140) iOS 1's libSystem asks for memory (mmap), and iOS 4's kernel said "wrong" (22) once its launchctl had started.
 * For plain memory (MAP_ANON) the kernel refuses any extra bits in the file number and a position that's too big; neither
 * matters there. So iOS 1's mmap goes to a new one, in the empty part of the library's header: it gives the kernel a plain -1
 * and 0, and if the kernel still says no, it asks the Mach way (vm_allocate). Files are mapped as before.
 * Only iOS 1's folder's copy. */
static const uint32_t mm_code[] = { /* (ARM; mm.s: the last 3 are filled in, from the place that reads them) */
	0xe92d41f0, 0xe59d4018, 0xe59d501c, 0xe59d6020, 0xe1a08003, 0xe3130a01, 0x13e04000, 0x13a05000, 0x13a06000, 0xe92d0003, 0xe3a0c0c5,
	0xef000080, 0x3a000019, 0xe3180a01, 0x0a000011, 0xe3180010, 0x1a00000f, 0xe1a04000, 0xe3a00000, 0xe58d0000, 0xe59f004c, 0xe08f0000,
	0xe5900000, 0xe1a0100d, 0xe59d2004, 0xe3a03001, 0xe59fc038, 0xe08fc00c, 0xe12fff3c, 0xe3500000, 0x059d0000, 0x0a000006, 0xe1a00004,
	0xe1a04000, 0xe59fc01c, 0xe08fc00c, 0xe12fff3c, 0xe5804000, 0xe3e00000, 0xe28dd008, 0xe8bd81f0, 0, 0, 0};
#define MM_N (sizeof mm_code / sizeof mm_code[0])
/* a name of the library, exactly: its address, whether it's Thumb. 1 found */
static int sym_one(const unsigned char *b, size_t n, const char *nm, uint32_t *v, int *thumb) {
	uint32_t nc = (uint32_t)le32(b + 16), at = 28, i, so = 0, sn = 0, to = 0, ts = 0;
	size_t l = strlen(nm) + 1;
	for (i = 0; i < nc; i++) { /* (mo_read checked their sizes) */
		if (le32(b + at) == 2 && le32(b + at + 4) >= 24)
			so = (uint32_t)le32(b + at + 8), sn = (uint32_t)le32(b + at + 12), to = (uint32_t)le32(b + at + 16), ts = (uint32_t)le32(b + at + 20);
		at += (uint32_t)le32(b + at + 4);
	}
	if (!sn || so > n || (unsigned long long)sn * 12 > n - so || to > n || ts > n - to) return 0;
	for (i = 0; i < sn; i++) {
		const unsigned char *s = b + so + 12 * (size_t)i;
		uint32_t x = (uint32_t)le32(s);
		if ((s[4] & 0xe0) || (s[4] & 0x0e) != 0x0e || x >= ts || l > ts - x || memcmp(b + to + x, nm, l)) continue;
		*v = (uint32_t)le32(s + 8) & ~1u, *thumb = (s[6] & 8) != 0 || (le32(s + 8) & 1);
		return 1;
	}
	return 0;
}
/* where len bytes of code at an address are in the file (0: not in it) */
static uint32_t code_at(const unsigned char *b, size_t n, uint32_t va, uint32_t len) {
	uint32_t at = 28, i;
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4)) {
		uint32_t a = (uint32_t)le32(b + at + 24), fo = (uint32_t)le32(b + at + 32), fz = (uint32_t)le32(b + at + 36);
		if (le32(b + at) != 1 || !(le32(b + at + 44) & 4) || va < a || va - a >= fz || fz - (va - a) < len) continue;
		if (fo > n || fz > n - fo) return 0;
		return fo + (va - a);
	}
	return 0;
}
/* 1 written, 0 there already, -1 couldn't (why) */
static int lib_fix(const char *path, const char **why) {
	static const char *const ways[] = {"_mmap", "___mmap", NULL}, *const show[] = {"_mmap", "___mmap", "_munmap", "_lseek", "_pread", "_vm_allocate", NULL};
	unsigned char *b = NULL, w[12], code[sizeof mm_code];
	struct stat st;
	size_t n, top = 0;
	mo_t m;
	char tmp[1200];
	uint32_t at = 28, i, k, base = 0, pad, va, err, vma, task, off, len;
	int fd = open(path, O_RDONLY), r = -1, th, te, tv, t0, two, done = 0, fresh = 0;
	*why = "can't read it";
	if (fd < 0) return -1;
	if (fstat(fd, &st) || st.st_size < 4096 || st.st_size > (off_t)(16 << 20) || !(b = malloc((size_t)st.st_size))) goto out;
	n = (size_t)st.st_size;
	if (pread(fd, b, n, 0) != (ssize_t)n) goto out;
	*why = "its header is odd";
	if (!mo_read(b, n, &m) || m.type != 6) goto out;
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4))
		if (le32(b + at) == 1 && !le32(b + at + 32) && le32(b + at + 36) >= 4096 && (le32(b + at + 44) & 4)) base = (uint32_t)le32(b + at + 24);
	T1(" its own calls:");
	for (i = 0; show[i]; i++) { /* how they were, for the report */
		if (!sym_one(b, n, show[i], &va, &th) || !(off = code_at(b, n, va, 32))) {
			T1(" [%s: not there]", show[i]);
			continue;
		}
		T1(" [%s %x%s:", show[i], va, th ? " thumb" : "");
		for (k = 0; k < 32; k += 4) T1(" %lx", le32(b + off + k));
		T1("]");
	}
	T1("\n");
	*why = "its error place isn't found";
	if (!base || !sym_one(b, n, "___error", &err, &te)) goto out;
	two = sym_one(b, n, "_vm_allocate", &vma, &tv) && sym_one(b, n, "_mach_task_self_", &task, &t0);
	*why = "no room in its header";
	if (m.room < sizeof code + 32) goto out;
	pad = (28 + (uint32_t)le32(b + 20) + m.room - (uint32_t)sizeof code) & ~15u;
	va = base + pad;
	for (k = 0; k < MM_N; k++) le32p(code + 4 * k, mm_code[k]);
	if (two) le32p(code + 0xa4, task - (va + 0x54 + 8)), le32p(code + 0xa8, (vma | (uint32_t)tv) - (va + 0x6c + 8));
	else le32p(code + 0x38, 0xea000011u); /* no second way: straight to the error */
	le32p(code + 0xac, (err | (uint32_t)te) - (va + 0x8c + 8));
	if (memcmp(b + pad, code, sizeof code)) {
		for (k = 0; k < sizeof code; k++)
			if (b[pad + k]) goto out;
		memcpy(b + pad, code, sizeof code);
		fresh = 1, top = pad + sizeof code;
	}
	*why = "its mmap isn't where we thought";
	for (i = 0; ways[i]; i++) {
		uint32_t f;
		if (!sym_one(b, n, ways[i], &f, &th)) continue;
		len = 0;
		if (th) w[0] = 0x78, w[1] = 0x47, w[2] = 0xc0, w[3] = 0x46, len = 4; /* thumb: bx pc; nop */
		if ((f & 3) || !(off = code_at(b, n, f, len + 4))) goto out;
		le32p(w + len, 0xea000000u | (((va - (f + len) - 8) >> 2) & 0xffffffu)), len += 4; /* b */
		done++;
		if (!memcmp(b + off, w, len)) continue;
		memcpy(b + off, w, len);
		fresh = 1;
		if (off + len > top) top = off + len;
	}
	if (!done) goto out;
	T1(" its new mmap: at %x, %d way%s in, second way %s\n", va, done, done == 1 ? "" : "s", two ? "yes" : "no");
	if (!fresh) {
		r = 0;
		goto out;
	}
	*why = "its signature can't be made again";
	if (m.sig && !mo_resum(b, n, top)) goto out;
	*why = "can't write it";
	if (snprintf(tmp, sizeof tmp, "%s.thr0wback-new", path) >= (int)sizeof tmp) goto out;
	close(fd);
	unlink(tmp);
	if ((fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) goto out;
	if (write_all(fd, b, n) || fchown(fd, st.st_uid, st.st_gid) || fchmod(fd, st.st_mode & 07777) || fsync(fd) || close(fd) || (fd = -1, rename(tmp, path))) {
		(void)unlink(tmp);
		goto out;
	}
	r = 1;
out:
	if (fd >= 0) close(fd);
	free(b);
	return r;
}
/* (0.1.138) iOS 1's loader doesn't give a library's signature to iOS 4's kernel (it's older than signatures), so we do, and
 * keep the library open: the kernel remembers it that long */
static void sig_keep(const char *path) {
	unsigned char *b = malloc(32768);
	struct { uint32_t start[2], blob, size; } fs = {{0, 0}, 0, 0}; /* (the kernel's 32-bit fsignatures) */
	mo_t m;
	uint32_t at = 28, i;
	ssize_t n;
	int fd = b ? open(path, O_RDONLY) : -1;
	if (fd < 0) goto out;
	if ((n = read(fd, b, 32768)) < 4096 || !mo_read(b, (size_t)n, &m) || (m.type != 6 && m.type != 8)) goto out;
	seg_add(b, path);
	if (!m.sig) goto out;
	for (i = 0; i < (uint32_t)le32(b + 16); i++, at += (uint32_t)le32(b + at + 4))
		if (le32(b + at) == 0x1d) fs.blob = (uint32_t)le32(b + at + 8), fs.size = (uint32_t)le32(b + at + 12);
	if (!fs.blob) goto out;
	(void)fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifndef TEST
	if (fcntl(fd, 61, &fs) == -1) { /* F_ADDFILESIGS */
		if (!cpu1.kbad++) cpu1.kerr = errno;
		goto out;
	}
#endif
	cpu1.kept++, fd = -1; /* (open until this test ends) */
out:
	if (fd >= 0) close(fd);
	free(b);
}
/* what: a kind of chip to write, or 0: give the signatures */
static void cpu_all(const char *dir, int depth, uint32_t what) {
	DIR *d = depth < 40 ? opendir(dir) : NULL;
	struct dirent *e;
	char p[1024];
	struct stat st;
	const char *why = "";
	if (!d) return;
	while ((e = readdir(d))) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || strstr(e->d_name, ".thr0wback-new") || (!depth && !strcmp(e->d_name, "dev"))) continue;
		if (snprintf(p, sizeof p, "%s/%s", dir, e->d_name) >= (int)sizeof p || lstat(p, &st)) continue;
		if (S_ISDIR(st.st_mode)) cpu_all(p, depth + 1, what);
		else if (S_ISREG(st.st_mode) && !what) sig_keep(p);
		else if (S_ISREG(st.st_mode)) {
			int r = mo_cpu(p, what, &why);
			if (r > 0) cpu1.done++;
			else if (r < 0 && !cpu1.bad++) snprintf(cpu1.first, sizeof cpu1.first, "%s: %s", e->d_name, why);
		}
	}
	closedir(d);
}
static int probe_ran(int st, const char *out) { return st >= 0 && WIFEXITED(st) && WEXITSTATUS(st) < 120 && !strstr(out, "dyld:"); }
/* one test, said and written down: 1 it ran */
static int t1_one(const char *name, const char *path, const char *arg, const char *e1, const char *e2) {
	static char out[16384];
	char *argv[] = {(char *)path, (char *)arg, NULL}, *env[] = {(char *)e1, (char *)e2, NULL};
	char res[80], sh[200], lg[900];
	int st = probe_exec(path, argv, env, out, sizeof out), ok = probe_ran(st, out);
	if (st < 0 && st != -1) out[0] = 0;
	probe_res(st, out, res, sizeof res);
	probe_tail(out, sh, sizeof sh, 2, 44);
	probe_tail(out, lg, sizeof lg, 12, 800);
	printf(" %s: %s\n", name, res);
	T1(" %s: %s%s%s\n  (translator: %s)\n%s", name, res, lg[0] ? ": " : "", lg, vmx_note(), xcd);
	return ok;
}
static void t1_facts(const char *rel) {
	char p[1100];
	unsigned char *b = malloc(32768);
	mo_t m;
	int fd = -1;
	ssize_t n;
	if (b && !in3(p, sizeof p, rel) && (fd = open(p, O_RDONLY)) >= 0 && (n = read(fd, b, 32768)) > 0 && mo_read(b, (size_t)n, &m))
		T1(" %s: cpu %u/%u, kind %u, room %u, signature %s, Objective-C %s\n", rel, m.cpu, m.sub, m.type, m.room, m.sig ? "yes" : "no",
		   m.objc1 ? "1 (the old kind)" : m.objc2 ? "2" : "-");
	else T1(" %s: %s\n", rel, fd >= 0 ? "not a plain program (or its header is long)" : "not there");
	if (fd >= 0) close(fd);
	free(b);
}
/* (0.1.138) this phone's chip in all of iOS 1's programs and libraries, then their signatures to the kernel (put: the
 * test program too) */
static void ios1_chip(int put) {
	int sub = 0;
	char t[1100];
	const char *dwhy = "";
	size_t sl = sizeof sub;
	struct rlimit rl;
	if (sysctlbyname("hw.cpusubtype", &sub, &sl, NULL, 0) || sub < 6 || sub > 12) sub = 9;
	memset(&cpu1, 0, sizeof cpu1), nsegs = 0;
	printf(" writing this phone's chip in them...\n");
	cpu_all(inst_folder, 0, (uint32_t)sub);
	if (in3(t, sizeof t, TEST_IN) || (put && copy_file(test_src, t, 0755, 0, 0))) T1("the test program: can't copy it: %s\n", strerror(errno));
	else if (mo_cpu(t, (uint32_t)sub, &dwhy) < 0) T1("the test program's chip: %s\n", dwhy);
	T1("this phone's chip (%d) written now: %u (%u with a shorter end), couldn't: %u%s%s\n", sub, cpu1.done, cpu1.trim, cpu1.bad, cpu1.bad ? ", the first: " : "", cpu1.first);
	if (!getrlimit(RLIMIT_NOFILE, &rl) && rl.rlim_cur < 1024) rl.rlim_cur = rl.rlim_max < 1024 ? rl.rlim_max : 1024, (void)setrlimit(RLIMIT_NOFILE, &rl);
	cpu_all(inst_folder, 0, 0);
	T1("signatures given to the kernel: %u, couldn't: %u%s%s\n", cpu1.kept, cpu1.kbad, cpu1.kbad ? ", the first: " : "", cpu1.kbad ? strerror(cpu1.kerr) : "");
	seg_say();
}
/* (0.1.155) iOS 2.1's loader doesn't know the iPhone 4's chip either ("main executable not a known format", its own
 * launchctl too; 2.2.1's does): the same as iOS 1. So when a test says that, iOS 2's programs and libraries get this
 * phone's chip written in them, in its folder only, each one's own list of sums made right again. It's remembered in the
 * folder: the helpers and new apps come in with the old one, so it's done at each start (what's right is only looked at) */
#define CHIP2 "/Thr0wback/chip"
static int chip_no(const char *out) {
	return strstr(out, "not a known format") || strstr(out, "wrong architecture") || strstr(out, "cpu-subtype") || strstr(out, "no suitable image");
}
static int ios2_chip(int first) {
	int sub = 0, fd;
	size_t sl = sizeof sub;
	char k[1100];
	struct stat st;
	if (in3(k, sizeof k, CHIP2) || (!first && stat(k, &st))) return 0;
	if (sysctlbyname("hw.cpusubtype", &sub, &sl, NULL, 0) || sub < 6 || sub > 12) sub = 9;
	memset(&cpu1, 0, sizeof cpu1);
	if (first) printf("%s doesn't know this phone's chip:\nwriting it in its programs (a minute\nor two)...\n", os_full);
	cpu_all(inst_folder, 0, (uint32_t)sub);
	snprintf(chip2, sizeof chip2, "chip %d written now: %u, couldn't: %u%s%s", sub, cpu1.done, cpu1.bad, cpu1.bad ? ", the first: " : "", cpu1.first);
	if (first || cpu1.bad) printf("  %s\n", chip2);
	if (first && (fd = open(k, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, chip2, strlen(chip2)), fsync(fd), close(fd);
	return 1;
}
/* ---------- (0.1.141) starting iOS 1 ---------- */
/* the folders of iOS 1's storage: on a real one they are on another disk */
static void ios1_dirs(void) {
	static const char *const ds[] = {"/private", "/private/etc", "/private/var", "/private/var/log", "/private/var/run", "/private/var/db", "/private/var/root",
	                                 "/private/var/root/Library", "/private/var/mobile", "/private/var/mobile/Library", "/private/var/tmp", "/private/var/vm",
	                                 "/private/var/logs", "/private/tmp", NULL};
	char p[1100];
	int i;
	mode_t o = umask(0);
	for (i = 0; ds[i]; i++)
		if (!in3(p, sizeof p, ds[i])) (void)mkdir(p, strstr(ds[i], "tmp") ? 0777 : 0755);
	(void)umask(o);
}
/* iOS 1 looks for its disks by their numbers, and here those are iOS 4's: its list of disks is made empty (the old one is kept),
 * and its programs that check, mount or erase disks are put aside, each replaced by ours, which does nothing */
static int ios1_disks(char *err, size_t esz) {
	static const char *const tools[] = {"/sbin/fsck", "/sbin/fsck_hfs", "/sbin/fsck_msdos", "/sbin/newfs_hfs", "/sbin/newfs_msdos", "/sbin/mount", "/sbin/mount_hfs",
	                                    "/usr/sbin/fsck", "/usr/sbin/fsck_hfs", "/usr/sbin/newfs_hfs", "/usr/bin/fsck", "/bin/mount", "/usr/libexec/fsck_hfs",
	                                    "/System/Library/Filesystems/hfs.fs/fsck_hfs", "/System/Library/Filesystems/hfs.fs/newfs_hfs",
	                                    "/System/Library/Filesystems/hfs.fs/hfs.util", "/sbin/reboot", "/sbin/halt", "/sbin/shutdown", "/usr/sbin/reboot", "/usr/sbin/halt",
	                                    "/usr/sbin/shutdown", NULL};
	static const char none[] = "# iOS 1 runs in a folder of iOS 4's storage: it has no disks of its own\n";
	char a[1100], b[1100], t[1200];
	struct stat st;
	int i, fd, n = 0;
	if (in3(a, sizeof a, "/Thr0wback") || (mkdir(a, 0755) && errno != EEXIST) || in3(a, sizeof a, "/Thr0wback/disks") || (mkdir(a, 0755) && errno != EEXIST))
		return snprintf(err, esz, "can't make /Thr0wback/disks: %s", strerror(errno)), -1;
	if (in3(a, sizeof a, "/private/etc/fstab") || in3(b, sizeof b, "/Thr0wback/disks/fstab")) return snprintf(err, esz, "path too long"), -1;
	if (!lstat(a, &st) && lstat(b, &st) && rename(a, b)) return snprintf(err, esz, "its list of disks: %s", strerror(errno)), -1;
	(void)unlink(a);
	if ((fd = open(a, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0 || write_all(fd, none, sizeof none - 1)) {
		snprintf(err, esz, "its list of disks: %s", strerror(errno));
		if (fd >= 0) close(fd);
		return -1;
	}
	close(fd);
	for (i = 0; tools[i]; i++) {
		char nm[200];
		size_t k;
		if (in3(a, sizeof a, tools[i]) || lstat(a, &st)) continue;
		snprintf(nm, sizeof nm, "/Thr0wback/disks/%s", tools[i] + 1);
		for (k = 17; nm[k]; k++)
			if (nm[k] == '/') nm[k] = '_';
		if (in3(b, sizeof b, nm)) return snprintf(err, esz, "path too long"), -1;
		if (lstat(b, &st) && rename(a, b)) return snprintf(err, esz, "%s: %s", tools[i], strerror(errno)), -1;
		if (snprintf(t, sizeof t, "%s.new", a) >= (int)sizeof t || copy_file(test_src, t, 0755, 0, 0) || rename(t, a))
			return snprintf(err, esz, "%s: %s", tools[i], strerror(errno)), -1;
		n++;
	}
	printf("   its disk programs: %d put aside\n", n);
	return 0;
}
/* its loader, its way to ask for memory, its chip and its signatures: as the test left them, made sure of again */
static int ios1_fix(char *err, size_t esz) {
	char k[1100], lb[1100];
	const char *why = "";
	struct stat st;
	t1n = 0, t1f[0] = 0, sgn.done = sgn.bad = 0, sgn.first[0] = 0;
	if (in3(k, sizeof k, DYLD1_KEEP) || stat(k, &st)) return snprintf(err, esz, "first tap Test (Extras, New\noperating system, iOS 1)"), -1;
	if (dy_fix(k, &why) < 0 || dy_map(k, &why) < 0) return snprintf(err, esz, "its loader: %s", why), -1;
	if (in3(lb, sizeof lb, "/usr/lib/libSystem.B.dylib") || lib_fix(lb, &why) < 0) return snprintf(err, esz, "its libSystem: %s", why), -1;
	sign_all(inst_folder, 0);
	ios1_chip(0);
	if (!in3(lb, sizeof lb, OUT3)) (void)unlink(lb); /* (these tests' own) */
	return 0;
}
/* (0.1.142) 0.1.141's start restarted the phone at once and nothing said where: each step is on the disk before it's done
 * (start 1), and after (0). NULL: a new start; the step the last one stopped in is remembered, and its test left out */
static char ios1_was[80];
static int ios1_same; /* (0.1.143) that start was this version: a newer one tries again */
static void ios1_disk(const char *b) {
	int fd = open(ios1go, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd < 0) return;
	(void)write_all(fd, b, strlen(b));
	(void)fsync(fd);
#ifdef F_FULLFSYNC
	(void)fcntl(fd, F_FULLFSYNC, 0); /* (all the way to the flash) */
#endif
	close(fd);
}
static void ios1_step(const char *what, int start) {
	char b[300], when[40];
	stamp(when, sizeof when, time(NULL));
	if (!what) {
		static char old[24001];
		char *l, *e, *last = NULL;
		int fd;
		ios1_was[0] = 0;
		if (read_file(ios1go, old, sizeof old) > 0) {
			for (l = old; l && *l; l = e ? e + 1 : NULL) {
				e = strchr(l, '\n');
				if (!strncmp(l, "> ", 2)) last = l + 2;
				else if (!strncmp(l, "< ", 2)) last = NULL;
			}
			ios1_same = !strncmp(old, "iOS 1's start, " VERSION ",", sizeof "iOS 1's start, " VERSION);
			if (last) snprintf(ios1_was, sizeof ios1_was, "%.*s", (int)strcspn(last, "\n"), last);
		}
		if ((fd = open(ios1go, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) close(fd);
		snprintf(b, sizeof b, "iOS 1's start, %s, %s%s%s\n", VERSION, when, ios1_was[0] ? "; the last start stopped in: " : "", ios1_was);
		ios1_disk(b);
		if (ios1_was[0]) { /* (0.1.143) what that start wrote, kept (its end) */
			size_t n = strlen(old);
			l = n > 6000 ? old + n - 6000 : old;
			ios1_disk("what that start wrote:\n");
			for (; l && *l; l = e ? e + 1 : NULL) {
				e = strchr(l, '\n');
				if (!strncmp(l, "  | ", 4)) continue;
				snprintf(b, sizeof b, "  | %.280s", l);
				b[strcspn(b, "\n")] = 0;
				strcat(b, "\n");
				ios1_disk(b);
			}
			if (ios1_notes(old, 4000) > 0) ios1_disk("what the helper saw then:\n"), ios1_disk(old);
		}
		return;
	}
	snprintf(b, sizeof b, "%s %s\n", start ? ">" : "<", what);
	ios1_disk(b);
}
static int ios1_stuck(const char *what) { return ios1_same && !strcmp(ios1_was, what); }
static void ios1_t1(void) { /* what T1 has now, to the disk */
	ios1_disk(t1f);
	t1n = 0, t1f[0] = 0;
}
/* (0.1.143) the helper's own test, and where it crashes */
static int ios1_shim(void) {
#ifdef TEST
	return shim_test();
#else
	char *a[] = {TEST_IN, NULL}, *e[] = {"DYLD_INSERT_LIBRARIES=" SHIM_IN, "DYLD_FORCE_FLAT_NAMESPACE=1", "THR0WBACK_BOSS=1", NULL};
	int st = probe_exec(TEST_IN, a, e, shim_out, sizeof shim_out), n;
	n = st == -1 ? (snprintf(shim_out, sizeof shim_out, "no answer in 10 s"), 0) : st < 0 ? (snprintf(shim_out, sizeof shim_out, "can't run it (%d)", st), 0) : shim_verdict(st);
	if (xcd[0]) T1("the helper's own test, where it stopped:\n%s", xcd);
	return n;
#endif
}
/* its launchd and its launchctl with the helper in them, before iOS 4 stops: 1 launchd runs. Into the file for the report */
static int ios1_ready(int helper) {
	static char out[8192];
	char *a1[] = {"/sbin/launchd", "-h", NULL}, *a2[] = {"/bin/launchctl", "help", NULL};
	char *e1[] = {"DYLD_INSERT_LIBRARIES=" SHIM_IN, "DYLD_FORCE_FLAT_NAMESPACE=1", NULL};
	char *e2[] = {"DYLD_INSERT_LIBRARIES=" SHIM_IN, "DYLD_FORCE_FLAT_NAMESPACE=1", "THR0WBACK_KID=1", NULL};
	char res[80], lg[900], p[1100];
	int st, ok, fd, k;
	T1("the helper's own test: %s (%s)\n", helper ? "ok" : "no", shim_out);
	ios1_t1();
	if (ios1_stuck("launchd with the helper")) {
		T1("launchd with the helper: not done, the phone restarted in it last time: NOT STARTED\n");
		ios1_t1();
		return 0;
	}
	ios1_step("launchd with the helper", 1);
	st = probe_exec(a1[0], a1, e1, out, sizeof out), ok = probe_ran(st, out);
	ios1_step("launchd with the helper", 0);
	probe_tail(out, lg, sizeof lg, 12, 800);
	T1("launchd with the helper: %s: %s\n  (translator: %s)\n%s", probe_res(st, out, res, sizeof res), lg, vmx_note(), xcd);
	printf("launchd with the helper: %s\n", res);
	ios1_t1();
	if ((k = !ios1_stuck("launchctl with the helper"))) {
		ios1_step("launchctl with the helper", 1);
		st = probe_exec(a2[0], a2, e2, out, sizeof out), k = probe_ran(st, out);
		ios1_step("launchctl with the helper", 0);
		probe_tail(out, lg, sizeof lg, 6, 500);
		T1("launchctl with the helper: %s: %s\n%s", probe_res(st, out, res, sizeof res), lg, xcd);
		printf("launchctl with the helper: %s\n", res);
	}
	if (!in3(p, sizeof p, "/Thr0wback/kid.txt")) {
		(void)unlink(p);
		if (k && (fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) close(fd);
	}
	if (!in3(p, sizeof p, OUT3) && read_tail(p, out, 3000) > 0) T1("what they wrote:\n%s\n", out); /* (0.1.142) */
	if (ok && !k) ok = 0, T1("launchctl has to run with the helper too (0.1.143): without it, it could restart the phone\n");
	T1("%s\n", ok ? "now it starts:" : "NOT STARTED");
	ios1_t1();
	return ok;
}
/* the tests: how far iOS 1 gets (0 nothing ran, 1 the test program, 2 its own program too) */
static int ios1_test(void) {
	static const char *const fs[] = {"/sbin/launchd", "/bin/launchctl", "/usr/lib/dyld", "/usr/lib/libSystem.B.dylib", "/usr/lib/libobjc.A.dylib",
	                                 "/System/Library/CoreServices/SpringBoard.app/SpringBoard", "/System/Library/Frameworks/UIKit.framework/UIKit",
	                                 "/System/Library/Frameworks/LayerKit.framework/LayerKit", "/System/Library/Frameworks/QuartzCore.framework/QuartzCore",
	                                 "/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer", NULL};
	char d[1100], k[1100], t[1100], when[40];
	struct stat st;
	int i, got = 0, fd;
	char derr[200] = "";
	const char *dwhy = "";
	(void)dev_gone(); /* (0.1.137) one a stopped test left */
	t1n = 0, sgn.done = sgn.bad = 0, sgn.first[0] = 0;
	stamp(when, sizeof when, time(NULL));
	T1("%s tests, %s, %s: %lu files\n", os_full, VERSION, when, count_files(inst_folder, 0));
	for (i = 0; fs[i]; i++) t1_facts(fs[i]);
	vmx_ok = !vmx_start(); /* (0.1.136: 0.1.135 forgot it: nothing could get memory) */
	T1("memory translator: %s\n", vmx_ok ? "on" : "can't start");
	printf(" memory translator: %s\n", vmx_ok ? "on" : "can't start");
	if (in3(d, sizeof d, "/usr/lib/dyld") || in3(k, sizeof k, DYLD1_KEEP) || in3(t, sizeof t, TEST_IN)) return 0;
	{ /* (0.1.137) every start of a program opens /dev/null in the folder: 0.1.136 had no devices there, so none started */
		char dv[1100];
		i = -1;
		if (in3(dv, sizeof dv, "/dev") || (mkdir(dv, 0755) && errno != EEXIST) || lstat(dv, &st) || !S_ISDIR(st.st_mode))
			snprintf(derr, sizeof derr, "isn't a folder");
		else
			i = dev_up(derr, sizeof derr);
		T1("its /dev: %s\n", i ? derr : "ok");
		printf(" its /dev: %s\n", i ? derr : "ok");
	}
	if (stat(k, &st)) { /* the first time: as it came */
		T1("as it came:\n");
		(void)t1_one("launchctl, not signed", "/bin/launchctl", "help", NULL, NULL);
	}
	printf(" signing its programs...\n");
	sign_all(inst_folder, 0);
	T1("signed now: %u, couldn't: %u%s%s\n", sgn.done, sgn.bad, sgn.bad ? ", the first: " : "", sgn.first);
	if (stat(k, &st) && copy_file(d, k, 0755, 0, 0)) {
		T1("can't keep its loader: %s\n", strerror(errno));
		printf("can't keep iOS 1's loader\n");
	} else {
		i = dy_fix(k, &dwhy); /* (0.1.137) */
		T1("its loader's start: %s\n", i > 0 ? "written the new way" : i ? dwhy : "right already");
		printf(" its loader's start: %s\n", i > 0 ? "written the new way" : i ? dwhy : "right already");
		i = dy_map(k, &dwhy); /* (0.1.139) */
		T1("its loader's way for libraries: %s\n", i > 0 ? "the normal one now" : i ? dwhy : "the normal one already");
		printf(" its way for libraries: %s\n", i > 0 ? "the normal one now" : i ? dwhy : "the normal one already");
		{ /* (0.1.140) */
			char lb[1100];
			i = in3(lb, sizeof lb, "/usr/lib/libSystem.B.dylib") ? (dwhy = "no place for it", -1) : lib_fix(lb, &dwhy);
			T1("its way to ask for memory: %s\n", i > 0 ? "the new one now" : i ? dwhy : "the new one already");
			printf(" its way to ask for memory: %s\n", i > 0 ? "the new one now" : i ? dwhy : "the new one already");
		}
		ios1_chip(1);
		for (i = 0; i < 2 && got < 2; i++) {
			int a, b;
			static char k2[1100]; /* (0.1.156) 2.2.1's knows this phone's chip, 2.1's doesn't: 2.2.1's, if it waits in its own folder */
			if (i && snprintf(k2, sizeof k2, "%.*s-2.2.1/usr/lib/dyld", (int)(strlen(ios1dyld2) - strlen("/usr/lib/dyld")), ios1dyld2) < (int)sizeof k2 && !stat(k2, &st)) ios1dyld2 = k2;
			if (i && stat(ios1dyld2, &st)) {
				T1("iOS 2's loader: not on this phone\n");
				break;
			}
			if (copy_file(i ? ios1dyld2 : k, d, 0755, 0, 0)) {
				T1("can't put the loader: %s\n", strerror(errno));
				break;
			}
			vmx_clron = !i;
			printf("with iOS %d's loader:\n", i + 1);
			T1("with iOS %d's loader:\n", i + 1);
			a = t1_one("the test program", TEST_IN, "r9", NULL, NULL);
			b = t1_one("launchctl", "/bin/launchctl", "help", NULL, NULL);
			if (!b) (void)t1_one("launchctl, the loader's notes", "/bin/launchctl", "help", "DYLD_PRINT_LIBRARIES=1", NULL);
			if (!i && !b) (void)t1_one("launchctl, where its libraries go", "/bin/launchctl", "help", "DYLD_PRINT_SEGMENTS=1", NULL);
			if (!i && b) { /* does all of iOS 1's screen part load and start? (only its libraries: no screen is touched by us) */
				static const char *const up[][2] = {{"launchctl with libobjc", "DYLD_INSERT_LIBRARIES=/usr/lib/libobjc.A.dylib"},
				    {"launchctl with Foundation", "DYLD_INSERT_LIBRARIES=/System/Library/Frameworks/Foundation.framework/Foundation"},
				    {"launchctl with GraphicsServices", "DYLD_INSERT_LIBRARIES=/System/Library/PrivateFrameworks/GraphicsServices.framework/GraphicsServices"},
				    {"launchctl with LayerKit", "DYLD_INSERT_LIBRARIES=/System/Library/Frameworks/LayerKit.framework/LayerKit"}};
				unsigned q; /* (0.1.140) UIKit doesn't load: which part of it is the first that doesn't? */
				if (!t1_one("launchctl with UIKit", "/bin/launchctl", "help", "DYLD_INSERT_LIBRARIES=/System/Library/Frameworks/UIKit.framework/UIKit", NULL))
					for (q = 0; q < sizeof up / sizeof up[0]; q++)
						if (!t1_one(up[q][0], "/bin/launchctl", "help", up[q][1], NULL)) break;
				(void)t1_one("launchd, loaded only", "/sbin/launchd", "-h", NULL, NULL);
			}
			if (b) got = 2;
			else if (a && !got) got = 1;
		}
		if (got < 2 && copy_file(k, d, 0755, 0, 0)) T1("can't put its own loader back: %s\n", strerror(errno)); /* (the loader that works stays) */
	}
	vmx_clron = 0;
	dev_down();
	if (!dev_gone()) T1("its /dev can't be taken off\n");
	T1("RESULT: %s\n", got == 2 ? "iOS 1's own program runs" : got ? "only the test program runs" : "nothing of iOS 1 runs yet");
	if ((fd = open(ios1test, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, t1f, t1n), fsync(fd), close(fd);
	return got;
}
static int ios1_say(void) {
	int g = ios1_test();
	printf("INSTALLED: %s is in its folder.\nTest: %s\nSend the report (Copy all in 1).\n",
	       os_full, g == 2 ? "iOS 1's own program RUNS here!" : g ? "only our test program runs." : "its programs don't run yet.");
	return 0;
}

static int install_cmd(void) {
	char ipsw[1100], raw[1100], dec[1100], img[1100];
	unsigned long long need = 0, fr;
	int r, swap; /* swap: another version of the family is in the folder: it goes when the new one is ready to go in */
	char old[24];
	printf("ios3_boot %s install%s\n", VERSION, os_cmd);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN); /* the app closed: it goes on to the end (its tools too) */
	if (!inst_lock_get(1)) {
		printf("NOT STARTED: it's already installing\n(the app was closed). Wait a few\nminutes, then open the app again.\n");
		return 1;
	}
	s2_ok = os_ok();
	{ /* (0.1.154) which version: the one asked for, else a stopped install's, else the one that's in */
		const ver_t *w = ver_work(), *v = ver_want ? ver_want : w ? w : ver_now;
		if (!os2 && !os3f && s2_ok && (v != ver_now || keep_has(v))) os3_folder(1), s2_ok = 0, printf("(iOS 3.1.3 on #5 stays, a spare)\n");
		if (w && w != v) {
			printf("(the stopped install of iOS %s is\ndeleted: %s now)\n", w->v, v->v);
			rm_rf(inst_work);
			if (!s2_ok) rm_rf(inst_folder);
			w = NULL;
		}
		if (!w && (!s2_ok || v != ver_now) && keep_has(v)) { /* (0.1.156) it's here, in its own folder: only a change */
			const ver_t *was = s2_ok ? ver_now : NULL;
			if (!s2_ok) rm_rf(inst_folder); /* (an unpack that never finished: no record) */
			if (was && keep_put(was)) return printf("FAILED: iOS %s can't be put away.\niOS %s is still the one in use.\n", was->v, was->v), 1;
			if (keep_get(v)) {
				if (was) (void)keep_get(was);
				return printf("FAILED: iOS %s can't be used.\n", v->v), 1;
			}
			if (os1) (void)unlink(ios1go), (void)unlink(ios1test);
			printf("CHANGED: iOS %s is the one in use,\nwith its settings and apps.\n", v->v);
			if (was) printf("(iOS %s stays, in its own folder)\n", was->v);
			return 0;
		}
		if (os3f && s2_ok && space3 && v == ver_first(3) && v != ver_now) { /* (0.1.156) back to the one on #5 */
			const ver_t *was = ver_now;
			if (keep_put(was)) return printf("FAILED: iOS %s can't be put away.\nIt's still the one in use.\n", was->v), 1;
			os3_folder(0);
			if (os_ok()) return printf("CHANGED: iOS %s is the one in use,\nin its own space (#5).\n(iOS %s stays, in its own folder)\n", v->v, was->v), 0;
			os3_folder(1);
			if (keep_get(was)) return printf("FAILED: iOS %s can't be put back.\n", was->v), 1;
			s2_ok = 1;
		}
		if ((swap = s2_ok && v != ver_now)) s2_ok = 0;
		snprintf(old, sizeof old, "%s", ver_now->v);
		ver_use(ver_want = v);
	}
	if (s2_ok && !inst_has(".started")) {
		if (os1) { /* (0.1.135) in already: tested again */
			printf("4. testing iOS 1 on this phone...\n");
			return ios1_say();
		}
		printf(os2 ? "%s is already installed.\n" : "%s is already installed.\nSlide to start it.\n", os_name);
		return 0;
	}
	if (!disk5_there()) {
		printf("NOT STARTED: this phone has no room for\n%s yet (%s): make it first.\n", os_name, os_part);
		return 1;
	}
	if (inst_path(ipsw, sizeof ipsw, "ipsw.ipsw") || inst_path(raw, sizeof raw, raw_dmg) || inst_path(dec, sizeof dec, "decrypted.dmg") ||
	    inst_path(img, sizeof img, "rootfs.img"))
		return 1;
	if (!swap && ver_want == ver_first(ver_want->fam) && !inst_has(".unpacked") && !inst_has(".started") && folder_whole()) inst_mark(".unpacked"); /* (an earlier unpack, finished) */
	if (s2_ok) need = 10; /* (on #5 already: a stopped install, only getting it ready is left) */
	else if (!inst_has(".unpacked")) need = inst_has(".decrypted") ? 1100 : inst_has(".extracted") ? 1300 : 1500;
	else need = 50;
	if (os1 && need > 700) need = !strncmp(ver_want->v, "1.0", 3) ? 700 : 900; /* (its disk is a third of iOS 3's) */
	printf("It will:\n");
	if (!s2_ok && !inst_has(".extracted")) printf(" 1. download %s from Apple\n    (%llu MB)\n", os_full, inst_size >> 20);
	if (!s2_ok && !inst_has(".unpacked")) printf(" 2. decrypt and unpack it\n");
	if (swap) printf("    (iOS %s stays, in its own folder)\n", old);
	if (!s2_ok) printf(os2 || os3f ? " 3. check every file (it stays in a\n    folder)\n" : " 3. put it on %s and check every file\n", os_part);
	if (!os2) printf(" 4. get it ready (as Get iOS 3 ready)\n");
	printf("It needs about %llu MB free (%llu MB now).\niOS 4 isn't changed.\n", need, fr = var_free_mb());
	if (fr < need) {
		printf("NOT STARTED: not enough free space.\nFree up %llu MB (photos, apps%s%s), then\ntry again.\n", need - fr, swap ? ", or\ndelete iOS " : "", swap ? old : "");
		return 1;
	}
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	auto_yes = 1;
	unmount_ours();
	if (mkdir(inst_work, 0755) && errno != EEXIST) {
		printf("can't make %s: %s\n", inst_work, strerror(errno));
		return 1;
	}
	if (ver_mark(ver_want)) {
		printf("FAILED: can't write in %s: %s\n", inst_work, strerror(errno));
		return 1;
	}
	inst_mark(".started");
	if (s2_ok)
		printf(os2 || os3f ? "1-3. %s is already in its folder\n" : "1-3. %s is already on %s\n", os_name, os_part);
	else if (!inst_has(".unpacked")) {
		if (!inst_has(".extracted")) {
			printf("1. downloading from Apple (http)...\n");
			if (http_get(ipsw, inst_size)) {
				printf("FAILED: the download didn't finish.\nTry again: it goes on where it was.\n");
				return 1;
			}
			printf("   taking out the system disk...\n");
			if (zip_get(ipsw, raw_dmg, raw)) {
				(void)unlink(ipsw); /* (damaged: downloaded again next time) */
				printf("FAILED. Try again: it downloads it again.\n");
				return 1;
			}
			inst_mark(".extracted");
			(void)unlink(ipsw);
		}
		if (!inst_has(".decrypted")) {
			const char *argv[] = {t_decrypt, raw, dec, fs_key, NULL};
			printf("2. decrypting...\n");
			if ((r = run_tool(argv, NULL))) {
				(void)unlink(dec);
				printf("FAILED: decrypting (exit %d).\n", r);
				return 1;
			}
			inst_mark(".decrypted");
			(void)unlink(raw);
		}
		{
			const char *argv1[] = {t_unpack, NULL}, *argv2[] = {t_unpack, dec, img, inst_folder, NULL}; /* (iOS 2: its own places) */
			const char *const *argv = os2 ? argv2 : argv1;
			if (swap && keep_put(ver_now)) { /* (0.1.156: 0.1.154 deleted it) */
				printf("FAILED: iOS %s can't be put away.\nIt's still the one in use.\n", old);
				return 1;
			}
			if (!s2_ok) (void)unlink(step2_file); /* (from here the old version isn't the one in use any more) */
			if (os1) (void)unlink(ios1go), (void)unlink(ios1test); /* (where another version stopped) */
			if (!inst_has(".img")) rm_rf(inst_folder); /* (a folder from a stopped unpack: made again) */
			printf("   unpacking...\n");
			if ((r = run_tool(argv, NULL)) || !folder_whole()) {
				printf("FAILED: unpacking (exit %d).\n", r);
				return 1;
			}
			inst_mark(".unpacked");
			(void)unlink(dec), (void)unlink(img);
		}
	} else
		printf("1-2. %s is already unpacked\n", os_name);
	if (!s2_ok && (os2 || os3f)) { /* (0.1.92) it stays where it was unpacked: checked, then its record */
		printf("3. checking every file...\n");
		if (!folder_whole() || (os3f && os3_nodisks()) || os2_record()) {
			printf("FAILED: checking %s's folder. Try\nagain: it goes on where it was.\n", os_name);
			return 1;
		}
	} else if (!s2_ok) {
		const char *argv[] = {t_disk, "install", NULL};
		printf("3. putting it on %s...\n", os_part);
		if ((r = run_tool(argv, "yes\n"))) {
			printf("FAILED: putting it on %s (exit %d).\n", os_part, r);
			return 1;
		}
	}
	if (os2) { /* (0.1.91: starting iOS 2 comes in a later version) */
		printf("   cleaning up...\n");
		rm_rf(inst_work); /* (the folder stays: it's iOS 2) */
		if (os1) {
			printf("4. testing iOS 1 on this phone...\n");
			return ios1_say();
		}
		printf("INSTALLED: %s is in its folder,\nchecked. Pick iOS 2, then slide.\n", os_full);
		return 0;
	}
	printf("4. getting it ready...\n");
	if ((r = prep())) {
		printf("FAILED: getting it ready. Try Get iOS 3\nready in Extras.\n");
		return 1;
	}
	printf("   cleaning up...\n");
	if (!os3f) rm_rf(inst_folder);
	rm_rf(inst_work);
	printf("INSTALLED: %s is ready. Slide to\nstart it.\n", os_full);
	return 0;
}

/* ---------- 0.1.169: the iPod: its own software in a folder, on iOS 4's kernel ----------
 * installp: gets it from Apple (3 MB), makes its disk, then tests it while iOS 4 runs: can its kind of code run straight on this
 * chip ("realpod direct"), and how far does it get in 20 s ("realpod try")? gop: iOS 4's programs stop, realpod runs it, "gpuprobe
 * show" puts it on the screen and sends the finger. Home held for 3 s, or its end: the phone restarts into iOS 4. */
#ifdef TEST
static char pod_d[900];
static const char *pod_root(void) { snprintf(pod_d, sizeof pod_d, "%s", inst_var ? inst_var : "/tmp"); return pod_d; }
#define POD_BIN (getenv("TEST_REALPOD") ? getenv("TEST_REALPOD") : "/nowhere")
#define LIN_BIN (getenv("TEST_LINUXBOX") ? getenv("TEST_LINUXBOX") : "/nowhere")
#define LIN_SYS (getenv("TEST_LINUXSYS") ? getenv("TEST_LINUXSYS") : "/nowhere")
#else
static const char *pod_root(void) { return "/private/var"; }
#define POD_BIN "/usr/libexec/thr0wback/realpod"
#define LIN_BIN "/usr/libexec/thr0wback/linuxbox"
#define LIN_SYS "/usr/libexec/thr0wback/linux"
#endif
/* (0.1.178) installx, erasex, statusx, gox: Linux, the same way: "linuxbox" is a pretend computer that a real Linux starts on (its
 * kernel is only a file for that program; the phone's own kernel isn't touched). It comes with the app; its disk is in a folder. */
static int lin, lin_desk; /* lin_desk (0.1.179): goxd: Linux with its desktop (it lies on its side) */
#define LIN_V "6.8"
#define POD_NAME "iPod software 3.1.1"
#define POD_PATH "/iPod/SBML/osx/bundles/061-2691.20060912.ipDcw/iPod_4.3.1.1.ipsw"
#define POD_SIZE 2952848ull
static const char *pod_p(int k, const char *name) { /* k: which of the few texts */
	static char b[8][1100];
	snprintf(b[k], sizeof b[k], "%s/%s%s%s", pod_root(), lin ? "linux" : "ipod", name[0] ? "/" : "", name);
	return b[k];
}
static int pod_there(void) { return lin ? !access(pod_p(0, "home.img"), R_OK) : !access(pod_p(0, "software.bin"), R_OK) && !access(pod_p(0, "disk.img"), R_OK); }
static int pod_status(void) {
	int in = pod_there();
	printf("installed: %s\nversion: %s\ngetting: none\nroom: yes\nwork: no\nfree: %llu MB\nrunning: %s\ndelay: %d\ncalm: %d\nfast: %d\nvib: %d\ndevice: %s %s\n", in ? "yes" : "no", in ? (lin ? LIN_V : "3.1.1") : "none",
	       var_free_mb(), inst_lock_get(0) ? "no" : "yes", delay_get(), calm_get(), fast_get(), vib_get(), dev_name(), dev_build());
	return 0;
}
static int pod_test(void) { /* what its two tests say goes to test.txt (the report) and, in short, on the screen */
	static char o[40000], t[24001]; /* (0.1.170: two tries, on the real chip and on the pretend one) */
	const char *a1[] = {POD_BIN, "direct", NULL}, *a2[] = {POD_BIN, "try", pod_p(1, ""), "12", NULL};
	char *l, *e;
	int fd, st, n;
	printf("4. testing its kind of code on the chip...\n");
	o[0] = 0, st = run_capture(a1, 70, t, sizeof t), n = snprintf(o, sizeof o, "ios3_boot %s\n%s(exit %d)\n", VERSION, t, st);
	for (l = t; *l; l = *e ? e + 1 : e) { e = l + strcspn(l, "\n"); if (!strncmp(l, "direct ", 7)) printf(" %.*s\n", (int)(e - l), l); }
	printf("5. starting it and turning its wheel,\n   about a minute...\n");
	t[0] = 0, st = run_capture(a2, 200, t, sizeof t), n += snprintf(o + n, sizeof o - (size_t)n, "%s(exit %d)\n", t, st);
	for (l = t; *l; l = *e ? e + 1 : e) { e = l + strcspn(l, "\n"); if ((strstr(l, " million steps (") && strstr(l, " million steps (") < e) || !strncmp(l, "may memory", 10) || !strncmp(l, "CRASH", 5) || !strncmp(l, "way ", 4) || !strncmp(l, "the best", 8) || !strncmp(l, "now the", 7)) printf(" %.*s\n", (int)(e - l) > 90 ? 90 : (int)(e - l), l); }
	if ((fd = open(pod_p(2, "test.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) (void)write_all(fd, o, strlen(o)), (void)fsync(fd), close(fd);
	return 0;
}
static int pod_install(void) {
	const char *mk[] = {POD_BIN, "make", pod_p(1, ""), NULL};
	unsigned long long size = POD_SIZE, need = 160;
	printf("ios3_boot %s installp\n", VERSION);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN);
	if (!inst_lock_get(1)) return printf("NOT STARTED: it's already installing.\nWait a few minutes, then try again.\n"), 1;
	if (access(POD_BIN, X_OK)) return printf("NOT STARTED: realpod isn't there.\nReinstall Thr0wback in Cydia.\n"), 1;
	if (!pod_there()) {
		if (var_free_mb() < need) return printf("NOT STARTED: it needs %llu MB free.\n", need), 1;
		printf("It gets the iPod's software from Apple\n(3 MB) and puts it in a folder.\n");
		if (!ask_yes()) return printf("Nothing done.\n"), 1;
#ifdef TEST
		if (getenv("TEST_POD_SIZE")) size = strtoull(getenv("TEST_POD_SIZE"), NULL, 10);
#endif
		if (mkdir(pod_p(1, ""), 0755) && errno != EEXIST) return printf("FAILED: can't make its folder: %s\n", strerror(errno)), 1;
		ipsw_path = POD_PATH;
		printf("1. downloading from Apple (http)...\n");
		if (http_get(pod_p(3, "ipod.ipsw"), size)) return printf("FAILED: the download didn't finish.\nTry again: it goes on where it was.\n"), 1;
		printf("   taking out the system...\n");
		if (zip_get(pod_p(3, "ipod.ipsw"), "Firmware*", pod_p(4, "software.bin"))) {
			(void)unlink(pod_p(3, "ipod.ipsw"));
			return printf("FAILED. Try again: it downloads it again.\n"), 1;
		}
		(void)unlink(pod_p(3, "ipod.ipsw"));
		printf("3. putting it on its disk...\n");
		if (run_tool(mk, NULL)) {
			(void)unlink(pod_p(4, "software.bin"));
			return printf("FAILED: its disk wasn't made (see above).\n"), 1;
		}
	}
	(void)pod_test();
	printf("INSTALLED: %s is in its folder.\nTest: done, not started on the screen yet.\nSend the report (Copy all in 1).\n", POD_NAME);
	return 0;
}
static int lin_install(void) {
	static char t[12001]; const char *mk[] = {LIN_BIN, "make", pod_p(1, ""), LIN_SYS, NULL}, *tr[] = {LIN_BIN, "try", pod_p(1, ""), LIN_SYS, "60", NULL};
	unsigned long long need = 60; char *l, *e; int st, fd, ok;
	printf("ios3_boot %s installx\n", VERSION);
	signal(SIGHUP, SIG_IGN), signal(SIGPIPE, SIG_IGN);
	if (!inst_lock_get(1)) return printf("NOT STARTED: it's already installing.\nWait a few minutes, then try again.\n"), 1;
	if (access(LIN_BIN, X_OK) || access(LIN_SYS, X_OK)) return printf("NOT STARTED: linuxbox isn't there.\nReinstall Thr0wback in Cydia.\n"), 1;
	if (!pod_there()) {
		if (var_free_mb() < need) return printf("NOT STARTED: it needs %llu MB free.\n", need), 1;
		printf("It makes a folder with Linux's disk\n(32 MB). Nothing is downloaded.\n");
		if (!ask_yes()) return printf("Nothing done.\n"), 1;
		if (mkdir(pod_p(1, ""), 0755) && errno != EEXIST) return printf("FAILED: can't make its folder: %s\n", strerror(errno)), 1;
		printf("1. making its disk...\n");
		if (run_tool(mk, NULL) || !pod_there()) return printf("FAILED: its disk wasn't made (see above).\n"), 1;
	}
	printf("2. starting it for a test (a minute\n   at most)...\n");
	t[0] = 0, st = run_capture(tr, 90, t, sizeof t), ok = !st && strstr(t, "LINUX WORKS") != NULL;
	for (l = t; *l; l = *e ? e + 1 : e) { e = l + strcspn(l, "\n"); if (e > l && strncmp(l, "LINUX WORKS", 11)) printf(" %.*s\n", (int)(e - l) > 300 ? 300 : (int)(e - l), l); }
	if ((fd = open(pod_p(2, "test.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { char h[80]; snprintf(h, sizeof h, "ios3_boot %s (exit %d)\n", VERSION, st); (void)write_all(fd, h, strlen(h)), (void)write_all(fd, t, strlen(t)), (void)fsync(fd), close(fd); }
	if (!ok) return printf("FAILED: Linux didn't start in the test.\nSend the report (Copy all in 1).\n"), 1;
	printf("INSTALLED: Linux is in its folder.\nTest: done, it starts. Not started on the\nscreen yet.\n");
	return 0;
}
static int pod_erase(void) {
	const char *rm[] = {t_rm, "-rf", pod_p(1, ""), NULL};
	const char *who = lin ? "Linux" : "The iPod", *its = lin ? "Linux's" : "the iPod's";
	printf("ios3_boot %s erase%s\n", VERSION, lin ? "x" : "p");
	if (!inst_lock_get(1)) return printf("NOT STARTED: something is being installed\nright now. Wait for it to end.\n"), 1;
	if (access(pod_p(0, ""), F_OK)) return printf("%s isn't on this phone: nothing to\ndelete.\n", who), 0;
	if (lin && !pod_there() && access(pod_p(0, "test.txt"), F_OK) && access(pod_p(0, "home.img.new"), F_OK)) return printf("FAILED: %s isn't our Linux:\nnot touched.\n", pod_p(0, "")), 1;
	printf("It erases %s folder and everything\nin it. Nothing else is changed.\n", its);
	if (!ask_yes()) return printf("Nothing done.\n"), 1;
	(void)run_tool(rm, NULL);
	if (!access(pod_p(0, ""), F_OK)) return printf("FAILED: %s folder is still there.\n", its), 1;
	printf("DELETED: %s is off this phone.\n", lin ? "Linux" : "the iPod");
	return 0;
}
static int pod_go(void) {
	char pic[1100], fifo[1100], desk[1100], when[32];
	const char *err = NULL, *who = lin ? "Linux" : "the iPod", *bin = lin ? LIN_BIN : POD_BIN;
	int i, n, st = 0;
	pid_t p = -1;
	printf("ios3_boot %s go%s\n", VERSION, lin_desk ? "xd" : lin ? "x" : "p");
	snprintf(desk, sizeof desk, "%s/desktop.img", LIN_SYS);
	snprintf(pic, sizeof pic, "%s", pod_p(1, "picture.raw")), snprintf(fifo, sizeof fifo, "%s", pod_p(1, "touch.fifo"));
	if (!pod_there()) err = lin ? "Linux isn't installed" : "the iPod isn't installed";
	else if (!inst_lock_get(1)) err = "something is being installed";
	else if (access(bin, X_OK) || access(gpuprobe_bin, X_OK)) err = lin ? "linuxbox or gpuprobe isn't there" : "realpod or gpuprobe isn't there";
	else if (lin_desk && access(desk, R_OK)) err = "Linux's desktop isn't there";
	else if ((n = get_jobs()) <= 0) err = "can't list iOS 4's programs (launchd)";
	if (err) return printf("NOT STARTED: %s\nNothing was changed.\n", err), 1;
	printf("This starts %s now:\n - iOS 4's %d programs stop\n - then %s comes on the screen\n - nothing on iOS 4 is changed\n"
	       "Back to iOS 4: hold Home for 3 s, or\nPower + Home for 10 s.\n", who, n, who);
	if (!ask_yes()) return printf("Nothing done.\n"), 1;
	(void)unlink(pic), (void)unlink(fifo), (void)unlink(pod_p(2, "run.txt"));
	if (mkfifo(fifo, 0600)) return printf("NOT STARTED: can't make its pipe: %s\nNothing was changed.\n", strerror(errno)), 1;
	if ((logfd = open(pod_p(3, "boot.txt"), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644)) < 0) return printf("NOT STARTED: can't write its log: %s\nNothing was changed.\n", strerror(errno)), 1;
	t0 = time(NULL), stamp(when, sizeof when, t0);
	L("started %s (%s): %s, in its folder\n", when, VERSION, lin_desk ? "Linux " LIN_V " with its desktop" : lin ? "Linux " LIN_V : POD_NAME);
	i = delay_get();
	if (i) printf("Starting in %d s. See you in %s!\n", i, who);
	else printf("Starting now. See you in %s!\n", who);
	fflush(stdout);
#ifndef TEST
	if (i) sleep((unsigned)i);
	else usleep(300000);
	{
		pid_t c = fork();
		int nul;
		if (c < 0) return printf("NOT STARTED: fork: %s\nNothing was changed.\n", strerror(errno)), 1;
		if (c > 0) _exit(0);
		(void)setsid();
		signal(SIGHUP, SIG_IGN), signal(SIGINT, SIG_IGN), signal(SIGQUIT, SIG_IGN), signal(SIGPIPE, SIG_IGN);
		signal(SIGTSTP, SIG_IGN), signal(SIGTTIN, SIG_IGN), signal(SIGTTOU, SIG_IGN), signal(SIGCHLD, SIG_DFL);
		if ((nul = open("/dev/null", O_RDWR)) >= 0) dup2(nul, 0), dup2(nul, 1), dup2(nul, 2);
		if (nul > 2) close(nul);
		(void)chdir("/");
	}
#endif
	pod_sound = 1; /* (0.1.175) */
	if ((i = stop_ios4()) == -1) {
		L("not started\n");
#ifdef TEST
		return printf("NOT STARTED (log)\n"), 1;
#else
		_exit(1);
#endif
	}
	if (!i) {
		int m = 0, f = 0;
#ifdef TEST
		{ tjob_t *a = tj_find("com.apple.mediaserverd"), *b = tj_find("com.apple.notifyd"); m = a && a->alive, f = b && b->alive; }
#else
		{ static proc_t_ pr[1024]; int n = snap(pr, 1024), q; for (q = 0; q < n; q++) m |= !strcmp(pr[q].name, "mediaserverd"), f |= !strcmp(pr[q].name, "notifyd"); }
#endif
		L("%s buzz and click: iOS 4's sound program %s, notifyd %s (0.1.175)\n", lin ? "Linux's" : "the iPod's", m ? "on" : "NOT on", f ? "on" : "NOT on");
		remount_ro();
#ifndef TEST
		if (!(p = fork())) {
			char vb[2] = {(char)('0' + vib_get()), 0}; /* (0.1.176) */
			const char *a[] = {POD_BIN, "run", pod_p(1, ""), pic, fifo, pod_p(2, "run.txt"), vb, NULL};
			const char *x[] = {LIN_BIN, "run", pod_p(1, ""), LIN_SYS, pic, fifo, pod_p(2, "run.txt"), lin_desk ? "desk" : NULL, NULL};
			execv(lin ? x[0] : a[0], (char *const *)(lin ? x : a));
			_exit(127);
		}
		if (!(show_pid = fork())) {
			const char *a[] = {gpuprobe_bin, "show", pic, "0", fifo, calm_get() ? "calm" : NULL, NULL};
			int fd = open(pod_p(4, "show.txt"), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if (fd >= 0) dup2(fd, 1), dup2(fd, 2);
			if (fd > 2) close(fd);
			execv(a[0], (char *const *)a);
			_exit(127);
		}
		L("%s: pid %d, its screen: pid %d\n", who, (int)p, (int)show_pid);
		while (p > 0 && waitpid(p, &st, 0) < 0 && errno == EINTR) ;
#else
		L("(test: %s run%s, gpuprobe show; the buzz: %d)\n", lin ? "linuxbox" : "realpod", lin_desk ? " desk" : "", vib_get());
#endif
		if (p > 0 && WIFSIGNALED(st)) L("%5ld end: %s: signal %d\n", (long)(time(NULL) - t0), who, WTERMSIG(st));
		else L("%5ld end: %s: %d\n", (long)(time(NULL) - t0), who, p > 0 ? WEXITSTATUS(st) : 0);
		if (show_pid > 1) (void)kill(show_pid, SIGTERM), usleep(300000);
	}
	(void)unlink(pic);
	restart(); /* back to a whole iOS 4 */
	return 0;
}
static int pod_cmd(const char *c, char **argv) {
	lin_desk = !strcmp(c, "goxd"), lin = lin_desk || c[strlen(c) - 1] == 'x'; /* (0.1.178, 0.1.179) */
	if (!strncmp(c, "status", 6)) return pod_status();
	self_update(argv);
	return !strncmp(c, "install", 7) ? (lin ? lin_install() : pod_install()) : !strncmp(c, "erase", 5) ? pod_erase() : pod_go();
}

int main(int argc, char **argv) {
	const char *cmd = "";
	setvbuf(stdout, NULL, _IONBF, 0);
#ifdef TEST
	{
		static char m[1024], r[1024], s2[1024], bl[1024], bo[1024], km[1024], ss[1024], ts[1024], pd[1024], sbs[1024];
		static char ab[1024], ap[1024], al[1024], ds[1024], ud[1024], ul[1024], bk[1024], nu[1024], cd[1024];
		if (argc < 2 || argc > 3) {
			printf("Usage: ios3_boot <work dir> [prep | go | web | pN]\n");
			return 1;
		}
		snprintf(m, sizeof m, "%s/mnt", argv[1]), mnt = m;
		snprintf(r, sizeof r, "%s/report.txt", argv[1]), report = r;
		snprintf(s2, sizeof s2, "%s/step2.txt", argv[1]), step2_file = s2;
		snprintf(bl, sizeof bl, "%s/boot.txt", argv[1]), bootlog = bl;
		snprintf(bo, sizeof bo, "%s/boot.old.txt", argv[1]), bootlog_old = bo;
		snprintf(km, sizeof km, "%s/kmsg.txt", argv[1]), kmsglog = km;
		snprintf(ss, sizeof ss, "%s/pid1.dylib", argv[1]), shim_src = ss;
		snprintf(ts, sizeof ts, "%s/pidtest", argv[1]), test_src = ts;
		snprintf(sbs, sizeof sbs, "%s/sb.dylib", argv[1]), sb_src = sbs;
		snprintf(pd, sizeof pd, "%s/panics", argv[1]), panic_dirs[0] = pd, panic_dirs[1] = NULL;
		snprintf(ab, sizeof ab, "%s/apt-get", argv[1]), apt_bin = ab;
		snprintf(ap, sizeof ap, "%s/etc/sources.list.d", argv[1]), apt_parts = ap;
		snprintf(al, sizeof al, "%s/etc/sources.list", argv[1]), apt_list = al;
		snprintf(ds, sizeof ds, "%s/status", argv[1]), dpkg_status = ds;
		snprintf(ud, sizeof ud, "%s/upd", argv[1]), upd_dir = ud;
		snprintf(ul, sizeof ul, "%s/update.txt", argv[1]), upd_log = ul;
		snprintf(bk, sizeof bk, "%s/backup", argv[1]), backup_dir = bk;
		snprintf(nu, sizeof nu, "%s/noupdate", argv[1]), no_update = nu;
		snprintf(cd, sizeof cd, "%s/cydia-debs", argv[1]), cydia_debs = cd;
		{
			static char df[1024];
			snprintf(df, sizeof df, "%s/delay.txt", argv[1]), delay_file = df;
			{
				static char cf[1024];
				snprintf(cf, sizeof cf, "%s/calm.txt", argv[1]), calm_file = cf;
				static char ff[1024];
				snprintf(ff, sizeof ff, "%s/fast.txt", argv[1]), fast_file = ff;
				static char vf[1024];
				snprintf(vf, sizeof vf, "%s/vib.txt", argv[1]), vib_file = vf;
				static char pf[1024];
				snprintf(pf, sizeof pf, "%s/pace.txt", argv[1]), pacelog = pf;
			}
			static char il2[1024];
			snprintf(il2, sizeof il2, "%s/ipas.txt", argv[1]), ipa_list = il2;
		}
		{
			static char lo[1024];
			snprintf(lo, sizeof lo, "%s/last-os.txt", argv[1]), last_os = lo;
			static char it[1024];
			snprintf(it, sizeof it, "%s/ios2-test.txt", argv[1]), ios2test = it;
			static char nn[1024];
			snprintf(nn, sizeof nn, "%s/notstarted.txt", argv[1]), nostart = nn;
			static char g2[1024];
			snprintf(g2, sizeof g2, "%s/ios2-go.txt", argv[1]), ios2go = g2;
			static char i1[1024], d2[1024];
			snprintf(i1, sizeof i1, "%s/ios1-test.txt", argv[1]), ios1test = i1;
			snprintf(d2, sizeof d2, "%s/ios2/usr/lib/dyld", argv[1]), ios1dyld2 = d2;
		}
		{
			static char gp[1024], i4[1024];
			static char gl[1024];
			snprintf(gp, sizeof gp, "%s/gpuprobe", argv[1]), gpuprobe_bin = gp;
			snprintf(gl, sizeof gl, "%s/gpu.txt", argv[1]), gpulog = gl;
			snprintf(i4, sizeof i4, "%s/ios4", argv[1]), ios4_root = i4;
		}
		self_bin = argv[0];
		{ /* (0.1.78) install's places, its tools (made-up ones) and a server here */
			static char iw[1024], iff[1024], td[1024], tu[1024], tk[1024], il[1024];
			snprintf(il, sizeof il, "%s/install.lock", argv[1]), inst_lock = il;
			snprintf(iw, sizeof iw, "%s/ios3prep", argv[1]), inst_work = iw;
			snprintf(iff, sizeof iff, "%s/ios3", argv[1]), inst_folder = iff;
			snprintf(td, sizeof td, "%s/t_decrypt", argv[1]), t_decrypt = td;
			snprintf(tu, sizeof tu, "%s/t_unpack", argv[1]), t_unpack = tu;
			snprintf(tk, sizeof tk, "%s/t_disk", argv[1]), t_disk = tk;
			inst_var = argv[1];
			{
				static char s4[1024], ss[1024];
				snprintf(s4, sizeof s4, "%s/Media/Shared", argv[1]), shared4 = s4;
				snprintf(ss, sizeof ss, "%s/Shared.app", argv[1]), shared_src = ss;
			}
			if (getenv("TEST_HOST")) inst_host = getenv("TEST_HOST");
			if (getenv("TEST_PORT")) inst_port = getenv("TEST_PORT");
			if (getenv("TEST_IPSW_SIZE")) inst_size = strtoull(getenv("TEST_IPSW_SIZE"), NULL, 10);
		}
		if (argc == 3) cmd = argv[2];
	}
#else
	if (argc > 2) cmd = "?";
	else if (argc == 2) cmd = argv[1];
#endif
	if (cmd[0] == 'p' && atoi(cmd + 1) > 0) return show_page(atoi(cmd + 1));
	if (cmd[0] && strcmp(cmd, "prep") && strcmp(cmd, "go") && strcmp(cmd, "web") && strcmp(cmd, "map") && strcmp(cmd, "update") &&
	    strcmp(cmd, "space") && strcmp(cmd, "status") && strcmp(cmd, "install") && strcmp(cmd, "erase") && strcmp(cmd, "make") && strcmp(cmd, "move") &&
	    strcmp(cmd, "ipas") && !ipa_ok_cmd(cmd) && strcmp(cmd, "delay0") && strcmp(cmd, "delay3") && strcmp(cmd, "delay5") && strcmp(cmd, "delay10") && strcmp(cmd, "calm0") && strcmp(cmd, "calm1") && strcmp(cmd, "fast0") && strcmp(cmd, "fast1") && strcmp(cmd, "vib0") && strcmp(cmd, "vib1") && strcmp(cmd, "vib2") && strcmp(cmd, "vib3") &&
	    strcmp(cmd, "status2") && strcmp(cmd, "install2") && strcmp(cmd, "erase2") && strcmp(cmd, "make2") && strcmp(cmd, "go2") &&
	    strcmp(cmd, "prep2") && strcmp(cmd, "go1") && strcmp(cmd, "status1") && strcmp(cmd, "install1") && strcmp(cmd, "erase1") &&
	    strcmp(cmd, "installp") && strcmp(cmd, "erasep") && strcmp(cmd, "statusp") && strcmp(cmd, "gop") &&
	    strcmp(cmd, "installx") && strcmp(cmd, "erasex") && strcmp(cmd, "statusx") && strcmp(cmd, "gox") && strcmp(cmd, "goxd") &&
	    (strncmp(cmd, "install-", 8) || !(ver_want = ver_find(cmd + 8, strlen(cmd + 8))))) {
		printf("Usage: ios3_boot (a report; ios3_boot p2, p3 ... for the next pages)\n"
		       "       ios3_boot web (all of it at once, on another phone)\n"
		       "       ios3_boot map (how iOS 3's screen code starts, on another phone)\n"
		       "       ios3_boot prep (gets iOS 3 ready, asks first)\n"
		       "       ios3_boot go (starts iOS 3, asks first)\n"
		       "       ios3_boot update (gets the newest version; the others do it too)\n"
		       "       ios3_boot space (how big the disk and iOS 3's part are)\n"
		       "       ios3_boot install (downloads iOS 3 and puts it in a folder, asks first)\n"
		       "       ios3_boot erase (deletes iOS 3, asks first)\n"
		       "       ios3_boot delay0, delay3, delay5, delay10 (seconds before an iOS starts)\n"
		       "       ios3_boot calm0, calm1 (the old iOS starts with a weaker light: off, on)\n"
		       "       ios3_boot fast0, fast1 (a test: finds which program makes iOS 3's screen flash)\n"
		       "       ios3_boot vib0 to vib3 (the iPod's buzz: off, the buttons, the wheel, both)\n"
		       "       ios3_boot ipas (lists the .ipa files), ipa-<number>-<3, 2, b: both, r: out> (imports one)\n"
		       "       ios3_boot move (iOS 3 from #5 to a folder, asks first)\n"
		       "       ios3_boot make (makes iOS 3's space, #5: ios3_disk make, asks first)\n"
		       "       ios3_boot status (one line each: installed, room, work, free)\n"
		       "       ios3_boot install2, erase2, status2, prep2, go2 (the same for iOS 2.2.1, in a folder)\n"
		       "       ios3_boot install1, erase1, status1, go1 (the same for iOS 1.0, in a folder)\n"
		       "       ios3_boot installp, erasep, statusp, gop (the same for an iPod's software, in a folder)\n"
		       "       ios3_boot installx, erasex, statusx, gox (the same for Linux, in a folder)\n"
		       "       ios3_boot goxd (Linux with its desktop)\n"
		       "       ios3_boot install-<version> (any iPhone version from 1.0 to 3.1.3, each in its own folder)\n");
		return 1;
	}
#ifndef TEST
	if (geteuid() != 0) {
		printf("Run it as root: type su, then ios3_boot\n");
		return 1;
	}
#endif
	if (!strcmp(cmd, "installp") || !strcmp(cmd, "erasep") || !strcmp(cmd, "statusp") || !strcmp(cmd, "gop") ||
	    !strcmp(cmd, "installx") || !strcmp(cmd, "erasex") || !strcmp(cmd, "statusx") || !strcmp(cmd, "gox") || !strcmp(cmd, "goxd")) return pod_cmd(cmd, argv); /* (0.1.169) the iPod; (0.1.178) Linux */
	/* (before the 1 at the end is taken as iOS 1's) */
	if (!strncmp(cmd, "calm", 4)) return calm_cmd(cmd + 4); /* (0.1.161) */
	if (!strncmp(cmd, "fast", 4)) return fast_cmd(cmd + 4); /* (0.1.162) */
	if (!strncmp(cmd, "vib", 3)) return vib_cmd(cmd + 3); /* (0.1.176) */
	if (!strcmp(cmd, "ipas")) return ipas_cmd(); /* (0.1.151) */
	if (ipa_ok_cmd(cmd)) return ipa_cmd(cmd);
	if (ver_want) { /* (0.1.154) install-<version> */
		if (ver_want->fam == 1) os1_setup();
		else if (ver_want->fam == 2) os2_setup();
		cmd = "install";
	} else if (cmd[0] && cmd[strlen(cmd) - 1] == '2') { /* (0.1.91) iOS 2's: install2, erase2, make2, status2 (0.1.93: go2, prep2) */
		static char c1[16];
		snprintf(c1, sizeof c1, "%.*s", (int)strlen(cmd) - 1, cmd);
		os2_setup();
		cmd = c1;
	} else if (cmd[0] && cmd[strlen(cmd) - 1] == '1') { /* (0.1.135) iOS 1's: install1, erase1, status1 (0.1.141: go1) */
		static char c1[16];
		snprintf(c1, sizeof c1, "%.*s", (int)strlen(cmd) - 1, cmd);
		os1_setup();
		cmd = c1;
	} else if (!cmd[0] || !strcmp(cmd, "web")) { /* (0.1.93) the report: about the iOS go started last */
		char b[8] = "";
		int fd = open(last_os, O_RDONLY);
		if (fd >= 0) {
			if (read(fd, b, sizeof b - 1) < 0) b[0] = 0;
			close(fd);
		}
		if (b[0] == '2') os2_setup();
		else if (b[0] == '1') os1_setup();
	}
	if (!os2) os3_setup(); /* (0.1.148) */
	if (!strncmp(cmd, "delay", 5)) return delay_cmd(cmd + 5); /* (0.1.150) */
	if (!strcmp(cmd, "space")) return space(); /* (quick and read-only: no update first) */
	if (!strcmp(cmd, "status")) return status_cmd(); /* (0.1.78, the same) */
	self_update(argv);
	if (!strcmp(cmd, "update")) return 0;
	if (!strcmp(cmd, "prep")) return prep();
	if (!strcmp(cmd, "install")) return install_cmd();
	if (!strcmp(cmd, "erase")) return erase_cmd();
	if (!strcmp(cmd, "make")) return make_cmd();
	if (!strcmp(cmd, "move")) return move_cmd();
	if (!strcmp(cmd, "go")) return go();
	if (!strcmp(cmd, "web")) return web(0);
	if (!strcmp(cmd, "map")) return web(1);
	return look();
}
