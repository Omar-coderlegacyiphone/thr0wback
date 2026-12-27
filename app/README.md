# The Thr0wback app

A small app with one page, `Thr0wback.app/Resources/setup.html`, in a full-screen web view. The page has the slide, the
installer, Extras and Tools.

- `Thr0wback.app/AppDelegate.m`: shows the page and starts the helper. It only lets the page's own commands through.
- `helper/thr0wback-run.c`: runs `ios3_boot` as root, and only with the commands the app has buttons for.
- `layout/`: the package's own files.

## Build

You need [Theos](https://theos.dev). Run `make` here. It builds for armv7 and iOS 4.0. The finished package also has
the tools from `tools/`, so the easiest way to get the app is from the Cydia repo.

## Credits
- Made with Claude (an AI by Anthropic), which wrote much of the code and the
  tests together with the author.
