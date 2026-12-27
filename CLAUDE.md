# Thr0wback: the list for every new version

Do all of these, every time:

1. Bump the version: `VERSION` in each tool that changed (`tools/`), and the app's version in its package
   (`DEBIAN/control` and the app's `Info.plist`).
2. Build, and run every test.
3. Compare the new package with the last one: the same files, names, rights and signatures, except what was meant to change.
   `thr0wback-run` stays 4755.
4. Update the Cydia repo in one commit: take out only the last version's .deb, add the new one, update `index.html` and
   `thr0wback.html` (its version, What's new, What works).
5. **Update `README.md` here**: the version at the top, the Versions table, What works, Folders.
6. Wait for the repo's index and check that it has the new version with the right SHA-256.
7. Commit and push the code here.
8. Send Omar the .deb, and say in short sentences what changed and what isn't tested yet.

Rules for the texts:

- Only say that something works after it was seen on a phone. "Installed" or "passed a test here" isn't "works".
- Plain words and short sentences.
- No personal details, no Apple firmware, and nothing from anyone's report.
