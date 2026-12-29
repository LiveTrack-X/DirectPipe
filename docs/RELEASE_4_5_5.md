# DirectPipe 4.5.5

Status: Published 2026-12-28 UTC / 2026-12-28 정식 공개

[GitHub v4.5.5](https://github.com/LiveTrack-X/DirectPipe/releases/tag/v4.5.5) · [Build 52077529180](https://github.com/LiveTrack-X/DirectPipe/actions/runs/52077529180)

The public source is 9f3b0a45142ea6c84fdc5e83f5b4b1f011538930. The release uses the host
and Receiver at 4.5.5 and Stream Deck at 4.5.5.0. The separate recovery
program from a superseded draft is absent from the public packages.
Use the checksums attached to this release for those downloads.

## Changes included in the final build

- Windows keeps a healthy capture stream open across repeated property
  notifications. Audit Mode records a property key and the reason for recovery.
- Missing startup settings no longer cause an empty chain to adopt a saved
  slot A. Restores remain silent during device and plug-in changes.
- The isolated recovery window supports PCs without an audio device and
  disables Receiver maintenance. A failed normal startup restore can be
  replaced with a complete preset once audio is ready.
- Noise Only requires a left mouse hold. Enter and right-click preserve
  normal audio.

## Windows rollback during development

The Windows package has the same file list as 4.5.4. It contains the host,
Receiver VST2, Receiver VST3 and VST3 module metadata. The separate recovery
executable, its embedded copy, installer and download are withdrawn. The
extra progress process has also been removed. The existing Windows updater
still verifies the package and waits for a successful application startup.

The previous helper and Windows ZIP received antivirus detections. Their
cause remains unresolved. Review publisher verification and the outstanding
behavior findings before reconsidering online repair.

On 2026-12-26, VirusTotal reported 0/67 for the local rollback ZIP and
0/70 each for the host, VST2 and VST3 binaries scanned separately. Six
engines did not support the ZIP and one failed. These results apply only
to that local build. Check the exact SHA-256 of each final package and
Windows binary against its own scan report before publication.

## 4.5.5 DSP checks from before the Windows rollback

The local Release build passed 47 native streaming DSP checks and 410 selected
host regression tests, including 28 focused DSP and integration tests. The run
included the RNNoise rate probe and an isolated GForm VST2 fixture. At 48 kHz,
both Auto and Learn still report 256 samples (5.333 ms) of DSP latency.

The tests finished a 0.25 s capture on request and kept learning past 60 s until
Finish. They also checked that canceled, silent or incomplete captures leave the
previous result intact. A JUCE test on an isolated Windows desktop used generated
audio to check the 1 s and 4 s elapsed labels, completion, window resizing and
return to normal output after Noise Only. The same 508,296-sample input with
synthetic speech and fan noise produced identical output to the prior DSP core
in each mode with the new controls at their defaults. Protection can also
preserve background tones or clicks. These tests did not cover live microphone
input, broadcast, listening quality or hardware latency.

## Historical local Windows checks after rollback

- All 916 Windows Release CTest cases passed with no skips. The first run
  lacked the eight input WAV files for one rate test. After staging those
  inputs, the focused test and a fresh full run passed.
- Local package tests covered 15 scenarios across normal and optimized
  Python execution. Both paths rejected duplicate and missing files, extra
  executables and mismatched metadata. The staging rehearsal used the actual
  Windows ZIP and filename fixtures for the other three packages.
- The Node.js 24 Stream Deck suite passed all 39 tests and the plugin
  validator passed. The API parser passed nine tests. These checks did not
  exercise physical Stream Deck hardware or a live user API endpoint.
- Built the Windows Release targets and compared the ZIP with the published
  4.5.4 file list. The three AMD64 binaries carry version 4.5.5. The host
  contains no copy of the withdrawn helper. The binaries are unsigned.
- [Muted startup](../tests/test_windows_safe_mode.ps1) opened the local host
  with a separate profile, empty chain, muted output, IPC off and external
  controls disabled. Closing the window exited normally. The original
  portable settings, slot and update flag stayed unchanged.
- Started the published 4.5.4 Windows host in a disposable portable folder.
  The installer harness used the 4.5.4 installation script with a live process
  to wait for, then the revised script in a separate fast-exit run. Both
  installed the local ZIP, started the new host and received its readiness
  acknowledgement. The active Filter in slot A and the bytes of slot B
  survived startup, autosave and shutdown.
- With a separate no-active-slot profile, 4.5.4 overwrote slot A on startup.
  The revised host retained the detached chain and preserved slot A through
  autosave and quit. This reproduces a specific failure independently of
  the updater. It does not identify the cause of individual field reports.

The tests used a staged ZIP and the application's installer script generators.
They did not exercise public downloads, the in-app update button, interactive
elevation or a protected installation. The user installation was left running.
