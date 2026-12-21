# Force Mods (Fmods)

Place Force Mods in this directory using the same layout as regular SM64CoopDX mods:
- a single `.lua` file; or
- a folder containing `main.lua` and any supporting files.

The game scans both the user-writable `fmods` directory and this bundled resource directory. Fmods are kept separate from `mods` and use an `fmods/` path prefix internally to avoid naming collisions.

Anim-Tester is a third-party mod by wibblus. It is not included in this repository. Install the author's official release into this folder; the Fmods manager will detect it when the list is reloaded.
