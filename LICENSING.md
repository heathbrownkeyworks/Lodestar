# Lodestar Licensing

Copyright (c) 2026 ColdSun.

Lodestar is distributed as `GPL-3.0-or-later` with the additional permissions in [EXCEPTIONS.md](EXCEPTIONS.md). This license covers Lodestar's implementation, stand-in DLLs, Papyrus scripts, web views, and the compiled `Lodestar.dll`. The complete GNU GPL version 3 text is in [LICENSE](LICENSE).

## Permissive public interface

The distributable runtime messaging header `api/LodestarAPI.h` is separately available under the MIT License in [licenses/LodestarAPI-MIT.txt](licenses/LodestarAPI-MIT.txt). It defines the SKSE messaging contract for theme and scale broadcasts and does not link against Lodestar. This permission applies only to that public header and does not relicense Lodestar's implementation or third-party dependencies.

## Third-party components

Lodestar builds against MIT-licensed CommonLibVR (v4.39.3), Svelte, and other third-party libraries and fonts listed in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Runtime rendering is hosted by Magelight UI (a separate download). Third-party components retain their respective licenses.

The preferred form for modifying Lodestar is this repository. Binary release packages must include [LICENSE](LICENSE), [EXCEPTIONS.md](EXCEPTIONS.md), this file, [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), and the applicable API and third-party license texts. Corresponding Source for the exact release, including its build files, must accompany the binaries or be made available using a method permitted by GNU GPL version 3 section 6.
