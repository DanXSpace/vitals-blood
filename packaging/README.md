# Local Arch builds

Run these commands from the checkout on Arch Linux as an ordinary user. Use the pinned Blood compiler on PATH. Building the packages also uses base-devel, desktop-file-utils and clang.

    make build
    packaging/test.sh project
    packaging/release.sh
    (cd dist && sha256sum --check SHA256SUMS)
    (cd dist/vitals-blood && makepkg --cleanbuild --nosign)
    (cd dist/vitals-blood-bin && makepkg --cleanbuild --nosign)

The first package builds the source locally. The second packages the existing x86-64 binary. Both install the same executable, icon, desktop entry and licence. Use one at a time. The release script fills the checksum placeholder in each recipe from the corresponding archive and generates .SRCINFO. Only the generated recipes beside their archives are runnable. Local packages and archives are unsigned. Nothing is uploaded.

For a disposable packaging-only check, run `packaging/test.sh`. This substitutes a small program for the monitor. Both test modes validate the desktop entry, exercise staged installation and removal, build each package and compare its extracted contents with the staging tree. Neither installs anything into the running system. A real clean-machine install and removal remains a release check.

For a package-manager lifecycle check run `packaging/lifecycle.sh` with fakeroot, pacman, Python 3 and Sway installed. It copies only the dependency records into temporary package databases, uses the machine's normal local-file policy and exercises two revisions of each package. It launches the installed binary in a private Sway session. This checks the payload and upgrade transaction against the host libraries. Use the clean-root test below for fresh runtime dependency resolution.

Blood 0.0.25 must already be on PATH for the source recipe. The local recipes consume adjacent release archives. Run `packaging/aur.sh dist` after generating archives. The generated AUR recipes point to the approved DanXSpace/vitals-blood v1.0.0 release. The source recipe pins the upstream Blood 0.0.25 x86-64 compiler archive by SHA-256 and extracts it into the isolated build directory. Its build host needs x86-64-v3. The binary recipe needs no compiler. Both can be checked locally with adjacent archives in a temporary directory and makepkg. Publication and live URL verification remain separate steps.

After building both packages in dist, run `packaging/clean-root.sh` to resolve the runtime packages in an empty Arch database. It needs bubblewrap with unprivileged user namespaces, Sway, Python, curl and a working pacman sync database. It checks package hashes against local repository metadata, uses a disposable root with networking disabled for installation, launches each desktop entry via GIO on a private display before and after a local test upgrade, and checks removal. The upgrade rebuild needs the same host build tools as the source package. Set ARCH_CACHE to a directory containing cached repository archives to avoid downloads. Unrelated FTP and games group IDs may be unmappable inside a single-user namespace.
