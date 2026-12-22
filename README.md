# VeePai QC5 T23 firmware tools

Local firmware development for the **QC5_YA_CODE_V82** camera with Ingenic T23DL, GC1084, AIC8800DC USB Wi-Fi, and 8 MiB NOR flash. The current deployed native release is **QC5 Linux 7.3.1 R52** (2026-12-21). **R53** (2026-12-22) is published as a pre-release.

The native sources and validation record are in [`native/`](native/README.md).
The top-level application builder and `src/`, `web/`, `firmware/` still
describe the earlier **R4g5b-i18n1 / Linux 3.10** line. Its installer is not
an installer for native Linux 7.3.1 releases. Native source export is not yet a standalone,
reproducible firmware distribution; required generated inputs and third-party
source/licensing gaps are documented explicitly.

The camera serves an Italian/English WebUI, a local H.264 player with audio and talk, RTSP, PTZ, IR and white-light controls, and SD recordings. The Wi-Fi setup page is available on the camera's fallback hotspot. The WebUI can generate Home Assistant controls using the address from which the page is opened. RTSP is configured separately in Generic Camera.

[Italiano](docs/README.it.md) · [Build and install](docs/build.md) · [Credits and licensing](NOTICE.md)

## R53 · Pre-release · Day, Night and Auto without a microSD

[Download the R53 complete kit](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r53-sd) · [Release notes](docs/R53-release.md) · [Validation record](native/R53-validation.json)

The optical filter no longer needs a card. The payload is reconstructed from the official delta and matches its published target hash. It is a pre-release: no host test covers the new branch, no camera has been updated to R53, and the locally rebuilt cold preparer does not reproduce the shipped R52 binary byte for byte.

## R52 · PTZ calibration deferred until video is stable

[Download the R52 SD kit](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r52-sd) · [Instructions in Italian and English](docs/R52-release.md) · [Test record](native/R52-validation.json)

Startup calibration now waits for three advancing encoder samples over at least 1,5 s; a latched transport fault issues exactly one stop and keeps its error code with position unknown until a new explicit calibration; the IR filter does not move while video is starting or a stop is pending. Recording settings, Samba/FTP browsing and archive actions from R50 remain, and this is again a complete extract-to-SD kit, so a factory twin reaches it with extraction plus Reset.

The loader is the R52 loader that pins this payload and matches the previous loaders' first 64 bytes; the cold preparer was rebuilt after re-proving the toolchain reproduces the shipped R51 binaries byte-for-byte. Every R52 check recorded here is offline — no camera accessed, no flash written, no hardware observation claimed.

## R51 · Complete kit for cameras still on factory firmware

[Download the R51 SD kit](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r51-sd) · [Instructions in Italian and English](docs/R51-release.md) · [Test record](native/R51-validation.json)

Same firmware as R50 — recording settings, Samba and FTP browsing, archive playback and bulk delete — delivered as a complete extract-to-SD kit, so a twin that is still on the original firmware reaches this version by extracting the archive and powering on with Reset, with no PC step. R50 could only update a camera already on native R49.

The payload is byte-identical to R50. The loader is the R50 loader that pins this payload, and the cold preparer was rebuilt for it after the toolchain was proven to reproduce the shipped R49 binaries byte-for-byte. The cold factory installation of this payload has not been physically repeated in this release.

## R50 · Recording settings and archive

[Download the native R49 → R50 SD update](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r50-sd) · [Instructions in Italian and English](docs/R50-release.md) · [Test record](native/R50-validation.json)

Choose motion, continuous or disabled, browse Samba and FTP folders, play recordings and delete selected clips or the whole archive with confirmation. Settings are preserved. Keep the microSD inserted for recording, including when exporting completed clips to a server.

The new package requires the paired native R49 card. Factory firmware and other versions are outside this update's scope. Use the R50 instructions above.

## R49 stable — Day/Night Auto re-entry

Switching from manual Night back to Auto now starts an ambient-light check
without the former one-minute wait. The IR LEDs are turned off before the
measurement, and fresh samples must confirm usable light before colour/day
is restored. In true darkness Auto keeps Night. Thresholds match the current
20 ms exposure cap; normal automatic changes retain hysteresis, including
with small AE fluctuations. Kernel and the media/image-quality binaries are
unchanged. [Details and validation](docs/R49-release.md) · [SD ZIP](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r49-sd)

## R48 stable — camera hostname

Open **Sistema → Nome della telecamera → Salva nome** (English: **System → Camera name → Save name**).
The name is saved in the camera's two flash Wi-Fi banks, verified after writing,
and advertised to DHCP. It survives reboot without an SD card. Use one DNS label
(up to 63 letters, digits or hyphens); uppercase becomes lowercase. Leave it
empty to restore the unique automatic `qc5-xxxxxx` name derived from the MAC.
A stale SD configuration cannot override the name saved through the WebUI.
Wi-Fi credentials and SSH identity are preserved. Router DNS support determines
whether the DHCP name can be used as an address on your network.

Kernel, media, image quality and PTZ calibration are unchanged from R47.
[Qualification and recovery](docs/R48-release.md) · [Install/update SD ZIP](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r48-sd)

## R47 stable

For an original compatible camera, extract the ZIP contents directly into the
root of a FAT32/MBR SD card, insert it with the camera off, power on with Reset
and release after about three seconds. No PC script is needed. Keep power
applied for at least fifteen minutes. [Quick guide](native/installer/common/AVVIO-RAPIDO.txt).

R47 calibrates both PTZ axes automatically at startup: full travel in both
ways and return to center. It keeps the exact-count checks for ordinary
moves and preserves the R46 video/audio, image-quality and network services.
Six startup phases, four exact jogs, Wi-Fi without QR, SSH and media after
intercom were verified on both installed cameras. The owner confirmed stable operation on 2026-11-15. The runtime payload
is unchanged from the qualified R47 RC1; the factory SD preparation chain
is now regenerated for that payload.

[Changes, qualification and recovery](docs/R47-release.md) · [Common install/update SD ZIP](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r47-sd)

## R46 RC1 update

R46 corrects PTZ initialization timing to match the original driver, verifies
counter reset before motion and adds movement diagnostics. It preserves the
R45 image-quality profile and all other runtime services. Wi-Fi and SSH
identities remain in flash; normal use does not require the SD.

[Changes, qualification and recovery](docs/R46-release.md) · [Common install/update SD ZIP](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r46-sd-rc1)

## R45 RC2 update

The low-light video profile reduces persistent trails while preserving image
size and encoder settings. This release fixes first SSH-key generation on
zero-filled factory padding and validates the production boot archive. Wi-Fi
and existing SSH identities remain in flash. The experimental hostname feature
is not part of this release.

[Changes and qualification](docs/R45-release.md) · [SD installer and recovery ZIP](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r45-sd-rc2)

## R44 foundation

- The audited open-source Wi-Fi Linux loader and SSH startup/key helper are installed. The kernel, media, WebUI and six radio firmware files are unchanged.
- All 16 loaded Linux modules have identified source: nine camera/radio-specific modules and seven standard kernel modules. See the [driver inventory](native/drivers/R44-driver-catalog.json).

- Wi-Fi credentials persist in flash; startup does not require a QR or SD card.
- The original SSH host identity persists in two separate flash records. Normal
  boots avoid rewriting valid copies, and native upgrades preserve both the
  SSH and Wi-Fi areas. Root SSH remains available.
- A real normal reboot verified Wi-Fi, SSH identity, HTTP WebUI, and decoded
  1280×720 video/audio. A separate RAM boot with no SD drivers and no embedded
  private key verified loading the key from flash.
- The intercom retains the qualified half-duplex microphone gate. SD remains
  necessary for local recordings and other features that use files on it.
- The streamed SD installer/recovery sources are published. Device-specific
  firmware capsules, keys, credentials, dumps and recovery images are private
  and are not GitHub release assets.

See [native validation](native/R44-validation.json) and
[remaining open-source work](docs/open-source-status.md). The WebUI is open
source; the **complete device firmware is not yet entirely open source**.
In particular, the radio still loads binary firmware, and this update retains
the camera's original bootloader.

All nine specific Linux modules (seven native modules plus two AIC radio
modules) have now been rebuilt byte-identical to deployed R43, with
[driver build instructions](native/drivers/README.md) and
[pinned radio source reconstruction](native/radio/README.md).
The [R43-to-R44 migration](docs/migration-from-r43.md) preserves Wi-Fi, SSH
identity and settings. The per-unit install/recovery kit remains private;
source publication does not distribute another camera's backup or identity.

## Factory twin-camera SD installer

The common R49 stable SD kit automates two verified full backups and
per-unit update/recovery capsules on compatible factory QC5 cameras. It
retains each unit's own loader and manifest, and includes offline PC tools
for card preparation, reuse and recovery without an AI or server.
The shared R44 runtime is qualified; the new kit's first cold installation
on an untouched twin remains physically unqualified.
Download the [common SD ZIP and instructions](https://github.com/citroale90/qc5-t23-firmware/releases/tag/r47-sd).
See [source and verification](native/installer/common/README.md).
The common image is separate from the existing per-unit migration package.

## Repository layout

- `src/` contains the gateway, media and control code, Wi-Fi helpers, recording tools, and application verifier.
- `web/`, `locale.js`, and `locales/` contain the complete WebUI and the language catalog.
- `firmware/` and `tools/` contain boot, SD preparation, update, and recovery sources.
- `tests/` contains host tests with a simulated camera.
- `native/` contains the R43 persistence, startup, installer, media source
  snapshot, actual native WebUI assets, and initial kernel reference patches.

The legacy source assembler uses local, owner-supplied firmware dumps. Its
application package updates SYSTEM and WWW and checks the starting firmware
fingerprints before writing. Native R43 instead uses its own KERNEL/ROOT/SYSTEM
layout and verified loader. Do not interchange these packages.

## Quick checks

With Python 3.9+ and a C compiler, run these commands from the repository root:

```sh
python3 build.py
python3 -m unittest discover -s tests
```

The first command renders the WebUI into `build/web`. Host tests exercise the gateway and streaming protocols over loopback. Assembling an SD package also requires the dependencies and firmware inputs in [the build guide](docs/build.md).

R4g5b-i18n1 was installed and checked on a real QC5 V82 by upgrading from R4g5b. The factory and R4e2 installation variants were verified in simulation.

The tests also exercise the native SSH/Wi-Fi flash-record logic against
synthetic interrupted writes. They do not connect to a camera or write flash.
