# TubeBack

A small tweak for iOS 4's own YouTube app. Google turned the app's old server off, so this asks a
[TubeRepair server](https://github.com/kevinf100/tuberepair.uptimetrackers.com) instead. The server is kevinf100's work, the
idea comes from TubeRepair and TubeFixer. The code here is our own.

- Seen working on an iPhone 4 with iOS 4.1. Not tried on other phones yet.
- Remove TubeFixer and TubeRepair first. With TubeFixer still installed, YouTube said "Cannot connect to YouTube".
- A Google password is never sent to the server, and the app's phone check is answered on the phone.
- Another server: Settings, TubeBack (needs PreferenceLoader).
- Its notes: `/var/mobile/Library/Logs/TubeBack.txt` (no search words in it).
- Build: `sh build.sh <folder>`. Test: `gcc -fsanitize=address,undefined test.c -o t && ./t`.
