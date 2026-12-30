# Arch packages and releases

From `tools/`, use Blood 0.0.25 as a normal user on Arch with base-devel, desktop-file-utils and Clang. Commands resolve paths from the repository root.

```text
blood run -- build
blood run -- package
blood run -- release
blood run -- aur
```

The package test validates the desktop entry, stages and removes the payload, builds both package types and compares their extracted files. The release command writes checksums, archives and local recipes under `dist/`. The optional AUR command creates reviewable recipes under `dist/aur/`. Neither uploads or installs anything.

Arch requires Bash-format PKGBUILD files. The [Blood generator](../tools/arch.blood) writes them alongside their archives. Run `makepkg --cleanbuild --nosign` in each of `dist/vitals-blood/` and `dist/vitals-blood-bin/` to create unsigned Arch packages. The local source build uses Blood on PATH. The AUR source recipe pins the upstream compiler archive by SHA-256. Both packages install `vitals-blood` and the lightweight `vitals-blood-bar` helper. The binary recipe needs no compiler.

Use `blood run -- lifecycle` for installation, launch, upgrade and removal against disposable pacman databases with fakeroot, jq and Sway. After building both local packages, `blood run -- clean-root` resolves runtime dependencies from the pacman sync database, verifies repository hashes and exercises the desktop entry through GIO in a fresh bubblewrap root. This requires unprivileged user namespaces and curl for cache misses. ARCH_CACHE overrides the local archive cache. PACKAGE_DIR overrides the package directory.

For staging alone, use `blood run -- install DIRECTORY` or `blood run -- remove DIRECTORY` with an existing staging directory. Removal checks file contents and preserves modified files.

## Prepare a distribution

From a clean checkout run `cd tools && blood run -- bundle`. This rebuilds the application, checks the version and stream protocol, generates both AUR recipes and compares both extracted Arch packages to the staged application. In `dist/`, run `sha256sum -c SHA256SUMS` to verify the two tarballs and two Arch packages. Use `vitals-blood-bin` for prebuilt installs. The two packages conflict by design.

The GitHub Arch release workflow builds on `release/**` branches and manual runs. A pushed version tag matching the binary also creates a draft release. Review the test output and downloads before publishing. The workflow artifact includes both AUR directories with their hidden `.SRCINFO` files. Only submit those recipes after the matching GitHub archives are public. Never regenerate the archives between calculating the AUR hashes and publishing. Updating AUR requires a registered maintainer SSH key.
