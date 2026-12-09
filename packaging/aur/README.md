# AUR packages

| Package | Builds | Source |
|---|---|---|
| [`wavepanel-qt`](wavepanel-qt/PKGBUILD) | the latest release | GitHub tag tarball `v$pkgver` |
| [`wavepanel-qt-git`](wavepanel-qt-git/PKGBUILD) | the latest `main` | `git+https://github.com/Kosava/WavePanel.git` |

[`../arch/PKGBUILD`](../arch/PKGBUILD) builds the checkout it is in. WaveWM (`wavewm`, `wavewm-git`) depends on
`wavepanel-qt`, so publish the panel before WaveWM.

## Releasing a new version

1. Set the version in `CMakeLists.txt` (`project(wavepanel-qt VERSION …)`) and `pkgver` in
   `packaging/arch/PKGBUILD` and `packaging/aur/wavepanel-qt/PKGBUILD` (`pkgrel=1`), commit, tag and push:
   `git tag -a v0.15.0 -m "WavePanel 0.15.0" && git push origin main --tags`
2. In `packaging/aur/wavepanel-qt/`: `updpkgsums && makepkg --printsrcinfo > .SRCINFO && makepkg -f`
3. Publish (once: `ssh-keygen`, add the public key in your AUR account):
   ```sh
   git clone ssh://aur@aur.archlinux.org/wavepanel-qt.git aur-wavepanel-qt
   cp packaging/aur/wavepanel-qt/{PKGBUILD,.SRCINFO} aur-wavepanel-qt/
   cd aur-wavepanel-qt && git add -A && git commit -m "Update to 0.15.0" && git push
   ```
   The same for `wavepanel-qt-git` (push it again only when its PKGBUILD changes).
4. Optional check before pushing: `namcap PKGBUILD` and `namcap wavepanel-qt-*.pkg.tar.zst`.
