# OnionHEN-NG v1.0.0-gamma

**Release class:** Stable GitHub release (not marked as a prerelease)

**Previous release:** 1.0.0-h4

**Version string:** v1.0.0-gamma, generated from the exact tag

This release carries a broad Rest Mode and resume recovery update that passed alpha and beta testing. It includes the upstream OnionHEN lifecycle changes from commit 446944d8bd355e5796114758947de1183ce00950, firmware-aware suspend-state selection, and a matching kstuff-ng kernel security-flag fix.

## Quickstart / TL;DR

- Load only **OnionHEN-NG.elf** using your preferred jailbreak payload method.
- **elfldr-ps5.elf** and **kstuff.elf** are included as optional fallback ELFs. They are not required to run OnionHEN-NG.

## Changes since 1.0.0-h4

### Rest Mode state detection and recovery

- Added runtime firmware detection in the daemon power-state service. It normalizes the value returned by the kernel and selects the verified SceSystemStateMgrInfo state syntax for firmware 1.00 through 13.60.
- The supported profile uses the low 16-bit state mask, OR event-flag polling, and the suspend-on-going, main-on-standby, and working state codes. Unknown firmware is logged and state tracking is disabled rather than interpreting an unverified ABI.
- Improved suspend/resume tracking so a short sleep-to-working transition is not missed, while an unrelated awake ShellUI restart is not treated as a console resume.
- Updated the recovery timing window and resume bookkeeping used by the daemon to restore ShellUI and Toolbox services after wake.
- The user confirmed successful Rest Mode entry and wake on firmware 13.60 with only OnionHEN-NG loaded and NanoDNS and ShadowMount Plus autoloaded. A second scenario resumed Vampire Survivors with the FPS overlay still active and the game continuing in the background.

### kstuff-ng security-flag access

- Updated the pinned kadorna1/kstuff-ng fork at commit c48ed45. It remains based on upstream kstuff-ng v1.04.
- Security-flag reads validate the address and use kernel_copyout. Writes use kernel_copyin below firmware 7.00 and kernel_iommu_copyin from firmware 7.00 onward, matching the available SDK path.
- Updated scripts/patch_kstuff_ng.py to normalize existing security-flag helpers as well as insert missing helpers. This prevents an older helper from bypassing the firmware-specific path.
- Updated scripts/build.sh to run the compatibility patch immediately before building kstuff-ng, including direct CI build paths that do not run dependency synchronization first.

### ShellUI, Toolbox injection, and Remote Play lifecycle

- Ported the upstream recovery and ShellUI lifecycle changes from OnionHEN commit 446944d8bd355e5796114758947de1183ce00950.
- Added a ShellUI instance lock backed by a lock file and owner PID, avoiding overlapping instances during restart or recovery.
- Reworked the Toolbox injection state tracker to record deferred work, distinguish a genuine Rest Mode resume from an awake ShellUI restart, handle rapid state transitions, and limit stale recovery work.
- Improved daemon injection and jailbreak cleanup paths, including readiness polling and cancellation handling for recovery jobs.
- Scoped Remote Play pairing workers to a pairing generation. Cancellation and teardown invalidate stale workers, track active confirmations, and wait for worker shutdown without blocking the UI indefinitely.
- Updated ShellUI PRX startup/teardown and plugin progress handling to cooperate with the recovery lifecycle.

### Version display, build, and documentation

- Release branding remains **OnionHEN-NG**, and the output payload is **OnionHEN-NG.elf**.
- The version generator prefers the semantic version tag on HEAD. A release build from v1.0.0-gamma therefore reports that exact version, without branch, dirty, or nightly text.
- The nightly workflow now builds pushes to the Rest Mode testing branch and uploads the release ELFs and SHA-256 manifest as a CI artifact. Testing-branch pushes do not publish GitHub releases.
- Updated English and translated welcome strings, source/build documentation, architecture and ShellUI injection notes, and contributor guidance.

## Source-level change inventory since 1.0.0-h4

- **Daemon:** source/daemon/include/daemon_ops.hpp, source/daemon/include/daemon_power_state.hpp, source/daemon/include/toolbox_injection.hpp, source/daemon/include/welcome_toast.hpp, source/daemon/source/daemon_inject.cpp, source/daemon/source/daemon_jailbreak.cpp, source/daemon/source/daemon_power_state.cpp, and source/daemon/source/daemon_resume.cpp.
- **ShellUI and shared lifecycle:** source/include/onion/shellui_instance_lock.hpp, source/include/onion/system_tmp.h, source/shellui/src/plugin_progress.cpp, source/shellui/src/prx.cpp, and source/shellui/src/remote_play.cpp.
- **Bootstrapper and build metadata:** source/bootstrapper/source/bootstrap_notify.c, source/unpacker/CMakeLists.txt, source/unpacker/source/bootstrap_acquire.c, source/CMakeLists.txt, source/include/onion/version.h, and source/cmake/GenerateVersionHeader.cmake.
- **kstuff-ng:** third_party/kstuff-ng now points to the kadorna1 fork commit c48ed45; the source-level suspend security-flag change is in src/fpkg/fpkg_manager.c.
- **Build and dependency scripts:** scripts/build.sh, scripts/patch_kstuff_ng.py, and scripts/sync_dependencies.sh.
- **Tests:** source/util/tests/test_debug_settings_route_policy.cpp and source/util/tests/test_toolbox_injection.cpp.
- **Translations and documentation:** source/i18n/*.json, README.md, README_ZH.md, CONTRIBUTING.md, source/README.md, docs/arch.md, docs/shellui-injection.md, and .github/workflows/nightly.yml.

## Build and release files

Build from the exact v1.0.0-gamma tag with PS5 Payload SDK v0.45. The release package contains:

- **OnionHEN-NG.elf** — main payload with embedded kstuff-ng v1.04
- **elfldr-ps5.elf** — optional fallback loader
- **kstuff.elf** — optional standalone kstuff-ng v1.04 fallback
- **SHA256SUMS.txt** — checksums for all ELF files

## Credits

- [kadorna1](https://github.com/kadorna1) — OnionHEN-NG integration, firmware detection, and Rest Mode recovery work.
- [aydencharles](https://github.com/aydencharles) and OnionHEN contributors — upstream project and commit 446944d8.
- [EchoStretch](https://github.com/EchoStretch) and kstuff-ng contributors — kstuff-ng and the upstream v1.04 base.
