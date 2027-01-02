# DirectPipe 4.5.7

**Candidate · 2027-01-02 · publication on hold**

The host and Receiver use 4.5.7. The Stream Deck plug-in uses 4.5.7.0,
Node.js 24 and Stream Deck 7.1 or later. The public baseline for these tests
was [4.5.6](RELEASE_4_5_6.md). See the [change notes](ReleaseNote.md)
and [regression checklist](../TESTING.md#457-regression-checks--회귀-검증).

## Bundled effects and updates

- New and reset Auto chains use Filter, the embedded [LiveTrack RNNoise v1.0.0](https://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/v1.0.0) engine and Auto Gain. Manual addition uses the separate original VST3. Saved chains keep their settings. DPWIM is manual only. The [Windows DPWIM v0.3.5](DPWIM_WINDOWS_SETUP.md) VST3 replaces the optional installer in the menu. External presets keep their existing references.
- In the Windows release test harness, Auto worked with an unwritable plug-in cache. Two separate processes restored native and manual Mix settings at 32% and 78% with independent bypass states. Both editors opened at 604 × 450. The synthetic comparison checked matching latency and bounded sample differences at 48 kHz. No live microphone was used.
- Earlier v0.0.1 validation on Ubuntu 24.04 showed that the upstream Linux release binary required glibc 2.43. The unmodified source rebuild loaded with the default glibc 2.39 and an isolated 2.43 runtime. Sixteen focused tests passed in each. The two modules exchanged the same saved state, including a custom Mix value. At 44.1 and 48 kHz the maximum absolute difference for 204,800 synthetic sample values was below 0.000016 at unit full scale. This comparison does not measure listening quality.
- On an isolated X11 display, changing the window flags after attaching the plug-in could leave an empty frame. DirectPipe now sets the flags first. The upstream and rebuilt editors rendered identically in a matched test. The DirectPipe chain reopened the editor at 48 and 44.1 kHz with Mix at 61.7% after a process restart.
- The updated Ubuntu 24.04 WSL suite passed 811 checks with 39 skips and no failures. An isolated launch from the local Linux archive passed 146 API checks. The recorded audio progression check was skipped because physical devices were disabled.
- Windows file replacement, rollback, desktop placement rules and notification identity passed 14 targeted checks. These used temporary paths and synthetic desktop coordinates. Explorer controls the actual layout and notification visibility. The new replacement logic applies to updates **launched by** 4.5.7. [Windows details](WINDOWS_UPDATE_RECOVERY.md).

## Earlier Windows baseline before bundling

Two earlier Release test runs each passed all 981 tests with zero failures or skips.
The second run rebuilt the host tests to include the latest shortcut editor.
Both runs used the same packaged host. The suite included nine global shortcut
tests, 19 control mapping tests and two WASAPI sample format checks.

| Area | Check | Observed outcome |
| --- | --- | --- |
| Shortcut editor | Add Ctrl+Shift+F9 and F8 using the real Windows editor, restart the process and try to replace F8 while the controls file is locked | Each key dispatched its saved action after relaunch. The failed write showed an error and F8 stayed active. Cancelling a plain K assignment also kept F8. |
| Global keys | Open the recovered controls in an isolated test build of the desktop app. Restart it with Filter in A and Auto Gain in B. Give another test window focus. | Ctrl+Shift+F9 switched to B and F8 returned to A. A duplicate assignment was rejected without switching slots. The two original keys still worked. Six inputs produced six changes across both runs. |
| Recovery | Start the packaged host with a malformed Windows mic level preference. Exercise **Recover without mic level hold** and **Open last working setup** in separate portable profiles. | Each route copied the original files, kept slot A and both backups, then reopened without a second warning. Settings and controls matched byte for byte across both normal exits. |
| Audio routing | Check the resulting setup after each relaunch | G435 mono input 1, VB-CABLE, Filter and input gain 0.78 returned. Input and output stayed muted in the saved setup. Monitoring and Receiver transmission were off. |
| Local update | Run a disposable copy of the 4.5.6 host with the 4.5.6 Windows installer logic and the local 4.5.7 ZIP | The installer waited for the old process, replaced the executable, started a new process, verified its acknowledgement and cleaned up. Panic, individual mutes, routing, the slot family and shortcuts survived normal exit. |

The normal installation retained control of keyboard shortcuts, MIDI and
the local control ports. The packaged app ran in **Audio Only** mode.
The separate desktop shortcut check reused the Release objects for the
editor, registration, actions and presets. Its external control lock used
test names and physical MIDI opens were disabled. The test profile had
both network servers off. The updater check started from a local ZIP.
It did not exercise a public download or change an installed copy.

The earlier G435 comparison covered seven configurations and 1,680 level
observations. The largest absolute difference between the reported JUCE
and reference WASAPI RMS levels was 0.03 dB against a 0.25 dB tolerance.
This measures input conversion on the tested device. Listening quality
and other microphones require separate checks.

## Other local checks before bundling

- Linux on WSL passed 817 tests with 39 skipped. The headless API run
  passed 146 checks and skipped recorded audio progression because no
  audio device was active.
- All 45 Stream Deck tests and 12 API parser tests passed. The local
  Stream Deck package contained ten actions and passed CLI validation.
  After the [initial CI audit](https://github.com/LiveTrack-X/DirectPipe/actions/runs/53108133000) flagged `ws` 8.23.2,
  the plug-in was rebuilt with `ws` 8.23.4. Full and runtime dependency
  audits, all 45 tests and CLI validation passed locally on Node.js 24.
- The Windows ZIP and Linux archive each contained the host and Receiver
  VST2 and VST3 files. The three local archives and their contents were
  checked against the build records. The test-only executables are excluded.

## Before publication

- Rebuild and verify the exact source intended for release on Windows,
  macOS and Linux. The local Windows and WSL results above cover the
  development checkout. Verify hosted results against the target commit.
- Confirm final archive contents, checksums, platform signing status and
  the final update path. Use the [build guide](BUILDING.md) for scan and
  publication procedures. Previous scans remain specific to their hashes.
- Keep live audio, physical Stream Deck controls and DAW testing separate
  from these isolated checks. Check the public release page for availability.
