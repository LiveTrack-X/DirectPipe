# DirectPipe 4.5.6

**Local development build / 로컬 개발 버전** · 2026-12-28

The host and Receiver use 4.5.6. The Stream Deck manifest uses 4.5.6.0.
The last published baseline for this work is [v4.5.5](https://github.com/LiveTrack-X/DirectPipe/releases/tag/v4.5.5).
No tag, public package or release has been created for 4.5.6.

## Scope

- D01–D04 cover panic, silent graph changes, detached presets and saves during a transition.
- D05–D07 cover startup fallback, active and inactive slot validation, and full or partial restore.
- D08–D10 cover recording readiness, Stream Deck connection changes and local input mute.
- D11–D14 cover DSP learning, Windows input notifications, external meter values and Windows update cleanup.

## Verification

### Windows results · 2026-12-28

| Check | Observed locally |
|---|---|
| Windows Release build | Host, Receiver VST2 and VST3 file and product versions all read 4.5.6 |
| CTest | 959 passed, 0 failed, 0 skipped, 0 disabled. Includes GForm 1.2, eight noise renders and DPWIM fixtures. GForm 3.1 also passed separately. |
| Panic and settings | 32 before/after scenarios plus 32 combinations of live and saved mute states, manual OUT and recording. Verified WAV frame counts, slot preservation, backup fallback and repeated portable startup. |
| NoiseRemover DSP | The saved learned values matched after processing resumed and after loading into a fresh instance, including a save while bypassed. |
| Stream Deck | Node.js 24.22.1, 45 tests passed. Elgato CLI validation and local packaging passed. All 10 action IDs matched 4.5.5. The extracted bundle passed 14 checks in five runs. |
| Windows update | Two isolated launches from the published 4.5.5 host used a locally staged 4.5.6 ZIP. Both confirmed the new process and retained the expected settings and slots. The new updater removed its ZIP without deleting unrelated files. |

The scenario groups overlap and should not be added to the CTest total.
The updater tests exercise the installation scripts, replacement and automatic
restart. They do not exercise a public 4.5.6 download, an elevated installation
or an installed DAW session. The existing desktop instance was left running.

See [regression procedures](../TESTING.md) and the [user-facing changes](ReleaseNote.md).
Windows software tests use temporary settings, generated audio, controlled device
notifications and an isolated installer. A simulated device transition does not
establish physical Focusrite behavior. Stream Deck protocol tests run with a
test socket. Hardware listening, other operating systems, signing and release
checks require separate evidence.

The installed version controls the updater. Cleanup in the 4.5.6 updater applies
when that updater runs. Older versions can still leave their own staging files.
