# Thr0wback (standalone app)

A minimal Theos "application" project: on launch it opens a full-screen
UIWebView loading Resources/setup.html (the slide-to-downgrade page).
This is a REAL .app bundle -- it runs as its own process, no Safari
involved, and gets its own icon + launches independently.

## Build (on a machine with Theos installed; NOT buildable in this sandbox)

1. Install Theos: https://theos.dev/docs/installation
2. Put this folder somewhere as a Theos project (it already has the
   Makefile Theos expects at the project root).
3. From inside this folder:
     export THEOS_DEVICE_IP=<your jailbroken device's IP>   # optional, for direct install
     make package FINALPACKAGE=1
4. This produces a .deb in ./packages/ -- e.g.
     packages/com.throwback.app_1.0_iphoneos-arm.deb
   Theos signs it with ldid automatically (ad-hoc signature, which is
   all a jailbroken device's patched kernel requires).
5. Either:
     make install            # installs over SSH to THEOS_DEVICE_IP
   or manually copy the produced .deb into your Cydia repo's debs/
   folder, same as before.

## Notes
- Targets armv7 (iPhone 4 / Cortex-A8) -- Theos's bundled modern
  toolchain already supports this, no legacy SDK download needed.
- MinimumOSVersion is set to 4.0 in Info.plist to match your iOS 4.1
  device.
- UIWebView is deprecated in modern SDKs but still present in the SDK
  versions Theos typically bundles; if your Theos install errors on
  missing UIWebView headers, you may need an older Xcode SDK snapshot.

## Credits
- Made with Claude (an AI by Anthropic), which wrote much of the code and the
  tests together with the author.
