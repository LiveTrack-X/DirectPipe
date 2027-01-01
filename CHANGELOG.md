# Changelog / 변경 이력

Major notable changes to DirectPipe (maintained in this repository era, including v3.4.0+) are documented in this file.
DirectPipe의 주요 변경 사항을 기록합니다. 이 저장소에서 관리하는 v3.4.0 이후의 이력을 포함합니다.

---

## [4.5.7] - Unreleased / 미공개

- Use the original LiveTrack RNNoise VST3 v0.0.1 for new and reset Auto chains where supported. Keep saved chains and make DPWIM manual only. Build the unmodified Linux source on Ubuntu 24.04. Include DPWIM v0.3.5 on Windows x64 and remove the separate installer. Keep external presets and verify embedded files before loading.
- 지원 환경에서 Auto를 처음 만들거나 초기화하면 LiveTrack RNNoise가 적용됩니다. DPWIM은 직접 추가할 때만 들어갑니다. 저장된 Auto 체인은 그대로 불러옵니다. Linux에서는 Ubuntu 24.04용으로 원본 소스를 빌드합니다. Windows x64에는 DPWIM v0.3.5를 내장하고 별도 설치 기능을 제거했습니다. 외부 프리셋을 유지하며 내장 파일은 로드 전에 검증합니다.
- Replace Windows host files with a backup, preserve the notification area identity per executable location and restore a desktop executable's position when the original space is still available.
- Windows에서 백업을 남기면서 실행 파일을 교체하고 경로별 알림 영역 아이콘 ID를 유지합니다. 바탕 화면에서 기존 자리가 비어 있으면 해당 실행 파일의 위치를 복원합니다.

- Update the Stream Deck WebSocket client to `ws` 8.23.4 for [GHSA-8862-65x6-997w](https://github.com/advisories/GHSA-8862-65x6-997w) and [GHSA-25qv-j4h4-x525](https://github.com/advisories/GHSA-25qv-j4h4-x525).
- Stream Deck 플러그인에서 보안 문제 두 건을 수정한 `ws` 8.23.4를 사용합니다.

- Windows shortcut capture uses key-down events in the focused editor. Single keys require confirmation. Add and Set keep the old mapping on conflicts or save failure. Saved shortcuts that are temporarily busy remain visible for retry. Restoring controls refreshes the list immediately.
- 보조키 없이도 단축키를 등록할 수 있습니다. Windows에서 짧게 누른 조합 키를 놓치던 문제를 수정했습니다. 저장 실패와 중복 등록 시 기존 설정을 보호하며, 복원 직후 목록을 새로 표시합니다.

- Windows shared audio recognizes plain 32-bit IEEE float returned for a single selected USB input. Existing channel masks and integer PCM handling are unchanged.
- Windows에서 USB 마이크 1번 채널만 선택할 때 발생할 수 있던 과대 입력과 왜곡을 수정했습니다.
- Failed startup keeps settings, last good and slots protected through previews and exit. The English recovery dialog offers verified copies, details and an explicit, detached restore with input and outputs muted.
- 시작 복구 중에는 슬롯을 선택해도 자동 저장이 재개되지 않습니다. 사본 저장, 상세 원인 확인, 마지막 정상 설정 열기 및 마이크 레벨 고정 옵션을 제외한 복구를 제공합니다.

## [4.5.6] - 2026-12-29

- Panic persists through preset changes and imported panic stops recording. The engine blocks all paths during asynchronous graph replacement. Input mute is saved locally.
- 패닉 중에는 프리셋을 바꿔도 차단 상태를 유지합니다. 설정에서 패닉을 불러오면 녹음을 멈춥니다. 비동기 전환 중에는 출력을 차단하고 입력 뮤트는 로컬에 저장합니다.
- Detached Load Preset, validated slot writes and startup chain fallback protect saved work. Full Restore previews affected slots. Partial slot imports merge only named entries.
- 일반 프리셋은 슬롯과 분리해서 열고, 슬롯을 쓰기 전에 검증하며, 시작 체인이 누락되면 유효한 백업을 찾습니다. 전체 복원은 적용 범위를 먼저 보여 주고 슬롯만 담긴 파일은 해당 슬롯에만 적용합니다.
- Recording requires a ready stream. Empty takes warn once. DSP Finish Learning commits immediately. Stream Deck waits for fresh state. Fader steps and silence propagate to listeners.
- 장치 준비 상태를 녹음 전에 검사하고 빈 녹음은 한 번 경고합니다. Learn 종료 즉시 결과를 저장하고 Stream Deck은 새 연결의 상태를 기다립니다. 외부 표시에 한 단계 볼륨 변화와 무음이 반영됩니다.
- Windows defers input format checks during reopen and retries transient read failures. The updater extracts only the host for host-only installs and removes its verified download after successful startup and backup cleanup.
- Windows 입력을 다시 여는 동안 형식 변화를 보류하고 일시적인 읽기 실패는 재확인합니다. 본체만 업데이트할 때는 실행 파일만 추출하고 시작 확인과 백업 정리가 끝나면 검증된 다운로드를 정리합니다.

## [4.5.5] - 2026-12-28

- NoiseRemover (DSP)는 간단한 Auto와 Learn 화면으로 열립니다. 학습 시작과 종료를 직접 정할 수 있고, Advanced에서 음성 보호와 주파수 범위 등을 조절합니다.
- NoiseRemover (DSP) opens in Simple with Auto and manual Start/Finish learning. Advanced adds sensitivity, tracking speed, voice and transient protection, band limits, live reduction and a hold-to-audition Noise Only control.

- Windows에서는 `.\DirectPipe.exe --recovery-safe-mode`로 기존 설정을 그대로 두고 별도의 빈 체인을 음소거로 열 수 있습니다.
- On Windows, start the host with `--recovery-safe-mode` for a muted session with an empty chain and separate settings.
- The last successful startup snapshot includes the chain inherited from a slot. Delayed recovery loads can finish safely during shutdown.
- 마지막 정상 시작 사본에 슬롯에서 불러온 플러그인도 저장합니다. 임시 복구 직후 종료할 때 백그라운드 작업이 정리된 캐시에 접근하는 문제를 수정했습니다.

- The Windows updater handles a fast host exit and waits up to three minutes for startup confirmation after automatic restart.
- Windows 업데이트 중 앱이 빠르게 종료돼도 설치를 이어갑니다. 자동 재시작 후 시작 완료를 최대 3분간 기다립니다.

- Newly built Stream Deck packages require Stream Deck 7.1+ and use its Node.js 24 runtime. On Mac, Stream Deck 7.1 requires macOS 13+.
- 새 Stream Deck 패키지는 Stream Deck 7.1+와 내장 Node.js 24 런타임을 사용합니다. Mac에서는 macOS 13+가 필요합니다.

## [4.5.4] - 2026-12-13

[Release notes / 릴리스 노트](docs/ReleaseNote.md) · [Verification / 검증 기록](docs/RELEASE_4_5_4.md) · [VirusTotal](docs/RELEASE_4_5_4.md#virustotal)

This release includes the changes listed under the unpublished 4.5.3 draft below.
아래 4.5.3 초안의 변경 사항도 이번 정식판에 포함됩니다.

- Preserve explicit mono and stereo routing across device changes, interruptions, preset restores and driver switches. Reopen stopped streams and verify the actual channels.
- 장치 교체·연결 중단·프리셋 복원·드라이버 변경 시 선택한 모노 채널과 스테레오 쌍을 보존합니다. 정지된 스트림을 다시 열고 실제 채널을 확인합니다.
- Check the output when leaving None. Use the negotiated main rate for a new monitor and stop retries after shutdown.
- None 해제 시 출력 채널을 확인하고 모니터를 처음 열 때 메인 장치의 실제 샘플레이트를 사용합니다. 모니터 종료 후 재시도를 중단합니다.

## [4.5.3] — Unpublished draft / 미공개 초안

- Reuse one crash marker per scanner and split full scans across two processes for 32 or more modules.
- 각 스캐너가 충돌 추적 파일을 재사용하며, 전체 검사 대상이 32개 이상이면 두 프로세스가 나누어 검사합니다.

- Preserve scan folder choices, show full scan progress and allow cancellation. Retain entries on disconnected drives and retry non-crashing failures on the next scan.
- Restore a relocated plugin by its format and class ID only when a unique match exists. Preserve the active chain if loading fails.
- Restore older presets that point to an existing plugin file missing from the scan list. Confirming removal now targets the selected instance even after reordering.
- Report WAV write and flush errors, keep the partial file, and stop recording. Preserve mute on partial Receiver restores, reject malformed settings, and show frames trimmed for clock drift.
- 스캔 폴더를 저장하고 전체 검사 진행률과 취소 기능을 제공합니다. 연결이 끊긴 폴더의 목록을 보존하고 충돌 없이 실패한 파일은 다음 검사에서 다시 시도합니다.
- 플러그인이 이동해도 포맷과 클래스 ID가 일치하는 설치본이 하나면 복원합니다. 불러오기에 실패하면 기존 체인을 유지합니다.
- 스캔 목록에 없어도 구형 프리셋에 저장된 원본 파일에서 플러그인을 복원합니다. 삭제 확인 중 순서가 바뀌어도 처음 선택한 플러그인만 제거합니다.
- WAV 기록이나 디스크 동기화에 실패하면 녹음을 멈추고 부분 파일을 보존합니다. Receiver는 일부 설정만 불러올 때 음소거를 유지하고 잘못된 설정을 거부하며 시간 차이 보정을 위해 건너뛴 프레임 수를 표시합니다.

- On Windows, isolate ZIP extraction from inherited PowerShell module paths. Use **Add Plugin → Install DPWIM / Check for Updates...** to manage the separate VST3.
- Windows에서 외부 PowerShell 모듈 경로가 ZIP 압축 해제를 방해하지 않도록 수정했습니다. 별도 VST3는 **Add Plugin → Install DPWIM / Check for Updates...**에서 설치·업데이트합니다.
- Update the Stream Deck WebSocket dependency to `ws` 8.23.2 for [GHSA-37g9-w4hg-h9qr](https://github.com/advisories/GHSA-37g9-w4hg-h9qr).
- Stream Deck의 WebSocket 의존성을 보안 수정이 포함된 `ws` 8.23.2로 갱신했습니다.

## [4.5.2] - 2026-11-16

### English

- Add manual Built-in **NoiseRemover (DSP)** with **Learn** (a frozen profile captured over two seconds) and **Realtime** (adaptive estimation). It is excluded from AUTO.
- Show current input, including voice, the estimated noise profile and actual frequency-by-frequency attenuation inside the DSP editor. Select L / Mono or R independently for display.
- Report actual DSP latency in samples and milliseconds, including chain compensation: **256 samples / 5.333 ms at 48 kHz**. The same delay remains during learning, without a profile and at zero reduction. The graph adds no audio delay. Mode, reduction and the completed manual profile are saved in presets.
- New Receiver instances default to **Medium (1024 frames)**. Existing projects retain their saved buffer choices.

[Verification and VirusTotal results](docs/RELEASE_4_5_2.md).

### 한국어

- 수동으로 추가하는 내장 **NoiseRemover (DSP)**를 제공합니다. **Learn(학습)**은 2초 동안 학습한 노이즈 프로필을 고정하며, **Realtime(실시간)**은 노이즈 추정치를 자동으로 갱신합니다. AUTO에는 포함하지 않습니다.
- DSP 편집창에 음성을 포함한 현재 입력, 추정 노이즈 프로필, 주파수별 실제 감쇠량을 표시합니다. 표시 채널은 L / Mono 또는 R을 각각 선택할 수 있습니다.
- 실제 DSP 지연을 샘플 수와 밀리초로 표시하고 체인의 지연 보정에도 반영합니다. **48 kHz에서 256샘플 / 5.333 ms**이며, 학습 중·프로필이 없는 상태·감쇠량 0에서도 같은 지연을 유지합니다. 그래프 표시는 오디오 지연을 추가하지 않습니다. 모드·감쇠량·완료된 수동 학습 프로필은 프리셋에 저장됩니다.
- 새 Receiver 인스턴스의 기본 버퍼를 **Medium(1024프레임)**으로 변경했습니다. 기존 프로젝트에 저장된 버퍼 선택은 유지됩니다.

[검증 결과 및 VirusTotal 검사 결과](docs/RELEASE_4_5_2.md).

## [4.5.1] - 2026-11-13

- Built-in RNNoise now converts finite 8-192 kHz input to/from its 48 kHz
  engine. Native 48 kHz retains its existing audio processing path.
- Include the vendored RNNoise model/overlap delay in reported latency:
  native 48 kHz reports 1440 samples (30 ms), without adding an audio delay.
  Other supported rates include conversion and host-rate processing latency.
- Show actual native/converted/inactive status in the chain and editor; remove
  obsolete 48 kHz-only warnings from Auto and external-control paths.
- Show input and output L/R levels with independent peak holds in existing
  meter areas; keep legacy scalar telemetry and existing Mono gain unchanged.
- 노이즈 제거의 내부 리샘플링·상태 표시와 독립 입출력 L/R 미터를 추가하고,
  실제 RNNoise 지연이 전체 Latency에 반영되도록 보고값을 수정합니다.
- Current verification and remaining release gates: [4.5.1 readiness](docs/RELEASE_4_5_1.md).

- Windows-only **Install DPWIM...** appears directly below Built-in. It checks
  the official stable release and installs/updates a verified external VST3
  copy. DPWIM remains separate from built-ins and Auto; active instances and
  saved plugin paths are preserved.
- Input L/R bars now show selected capture channels before Mono mixing or
  duplication, with gain/mute applied. A silent input no longer shows the
  other channel's copied activity. Mono audio gain and scalar API stay unchanged.

## [4.5.0] - 2026-11-12

Exact-version release checks and packaging are tracked in the
[4.5.0 verification record](docs/RELEASE_4_5_0.md).

### Added

- Opt-in single-channel input capture: choose Analog 1 or Analog 2 (or the
  driver's equivalent channel name), and feed it at unity to internal L/R before
  effects. Existing pair capture remains the default; legacy Mono/Stereo input
  mixing and saved presets keep their meaning. Stereo effects remain stereo.
- Optional **Keep Windows mic level at 100** control, off by default and bound
  to the exact selected WASAPI shared capture endpoint. It corrects changes to
  that microphone's Windows level for every app, including manual slider
  changes. ASIO/unsupported inputs are disabled with a reason; mute, boost and
  DirectPipe gain are untouched. Turning it off stops corrections without
  restoring an old level. Existing settings remain off; per-device choices
  round-trip in settings/full backups and survive chain-only slot changes.
- Add `audio_running` API telemetry so clients can check audio state explicitly
  instead of treating default sample-rate values as proof of a running stream.

### Fixed

- Clamp relative input-gain controls to the documented 0.0–2.0 range and ignore
  non-finite values, retaining the last valid gain.
- Autosave controls/app settings when no audio device is available and the
  chain is idle/unprepared. Merge those changes into the preserved complete
  saved plug-in chain, or write a recovery sidecar without replacing chain
  files. Keep the full save pending and resume it after the chain is prepared.
- Save startup confirmation on otherwise valid long Windows paths using a
  short sibling temporary filename and an atomic commit.
- Close device callbacks and audio resources even when initial audio
  initialization failed and a device was selected later during recovery.
- Route mono VST outputs to both channels of the following stereo stage and
  final output, including GVST GForm VST2. Preserve stereo effects, bypass,
  existing input Mono/Stereo settings and saved presets. Route main buses only
  and explicitly finish graph rebuilds when a processor has fewer channels.
- Clarify that Mono input mixing happens before effects.
- Explain settings/full-backup restore failures with the failed stage, reason
  and next checks in dialogs and logs, including incomplete rollback warnings.
  Preserve accepted legacy backup formats and record async plug-in load errors.
- Harden Windows host updates with a bounded parent-process wait, retained
  previous backups, verified rollback and persistent stage/error logs. Prepare
  diagnostics in writable TEMP storage before requesting installation access.
  Confirm the new app's initial restore and window/tray startup before removing
  verified previous host EXEs; retain recovery files on unconfirmed startup.
  See [update diagnosis and recovery](docs/WINDOWS_UPDATE_RECOVERY.md) for the
  older-updater comparison and the limits of the historical incident evidence.
- Update Stream Deck dependencies and build tooling, including sharp 0.35.5;
  preserve the Node 20 runtime, Stream Deck 6.9 minimum, action identities and
  artwork.

## [4.4.0] - 2026-09-20

### Stream Deck package correction - 2026-09-24

- Correct the Performance Monitor action-list icon to white artwork on a
  transparent background at 20/40px, retaining the colored plugin/key branding.
- Add manifest-driven PNG checks before validation and npm packaging to catch
  incorrect action-list colors, transparency or dimensions.
- The replacement Stream Deck package remains 4.4.0.0. Its runtime code, action
  UUIDs and saved settings are unchanged; desktop packages and the v4.4.0 tag
  retain their original build. The release page records the replacement source
  and the refreshed checksum manifest.

### Added

- Up to eight independent Receiver connections, plus one separate legacy
  connection for an older Receiver. Each new Receiver owns its own bounded queue;
  slow, muted or restarted instances do not consume another instance's data.
- Capacity reporting and retry without silently joining the legacy queue.
  Slots are released on plugin unload or verified owner-process death, never
  because a live receiver is idle. Overflow recovery discards stale backlog.
- Windows **Settings > Update Receiver...** for existing VST2/VST3 installations,
  exact path/version preview, custom-folder selection, manual close/Retry/Later,
  complete bundle replacement, package/identity checks, backups and rollback.

### Fixed

- Callback-aware Receiver buffering, larger-than-prepared callbacks, local mute
  queue freshness and bounded underrun/recovery transitions.
- Preset restore and graph/lifecycle mutation now exclude concurrent rendering
  and drain active callbacks. Existing preload behavior is preserved; a short
  silence interval remains possible.
- Windows companion updates use short unique sibling staging/rotated-backup
  paths. The verified package and every planned transaction path are checked
  before asking the host to exit, so unsupported long paths fail before shutdown.
  File-use, identity, hash and rollback protections remain in place.
- Windows updates normalize short (8.3) aliases and long path names consistently
  for temporary extraction and installation checks, avoiding false rejection of
  valid update paths.
- macOS universal build defaults now apply before CMake initializes its cache;
  release CI explicitly selects `arm64;x86_64` and macOS `10.15`, then verifies
  both architectures in the host and every packaged Receiver bundle.

### Upgrade and compatibility

- **The 4.3.0 updater replaces only the host.** Launch 4.4.0, then use
  **Settings > Update Receiver...** to update existing Receivers too. Both ends
  need 4.4.0 for independent reception; an older host retains its single reader.
- A–E/Auto slots, Receiver identities, parameters and saved OBS settings remain
  compatible. All Receivers receive the same processed sound and require matching
  sample rates. No new OBS extension, driver, destination-specific effects or
  resampling is introduced.
- The previously unpublished 4.3.1 work below is incorporated into 4.4.0.
  Current verification and its limits are in [the 4.4.0 report](docs/MULTI_RECEIVER_4_4_0.md).

## [4.3.1] - Unreleased development checkpoint (incorporated into 4.4.0)

**Historical, not separately published.** v4.3.0 was the published baseline at
this checkpoint. These changes were incorporated into 4.4.0; the test counts and
scope below preserve the earlier development record.

### Fixed

- Preset state restoration and graph/lifecycle changes now close an atomic
  render-admission gate and drain active callbacks before mutation. Scoped
  suspension preserves public boolean semantics and nested resume behavior;
  the real-time callback never waits on an ordinary mutex. A short silence
  interval remains possible; this is not a gap-free switching claim.
- Receiver high-water trimming retains enough frames for the actual callback,
  low-water handling does not shorten fully available blocks, and callbacks
  larger than the prepare hint are processed in preallocated chunks.
- Receiver local Mute drains queued speech while remaining immediately silent.
  Underrun, trim and reconnect transitions now join from the last emitted
  sample over 64 samples, including callbacks shorter than the transition.

### Added

- Windows **Settings > Update Receiver...** maintenance for installed VST2/VST3
  copies, including custom-folder discovery and exact destination/version
  preview. Receiver-only maintenance keeps DirectPipe running; current/newer
  installed versions are preserved and routine startup remains quiet.
- In-use Receiver detection offers **Retry / Later** after the user manually
  closes OBS or the identified app. No other app is terminated automatically.
  Verified package and staged identities, complete VST3 bundle replacement,
  backups and rollback protect installation; protected paths may require UAC.
- Actual Receiver processor regressions using isolated test memory and preset
  suspension/drain/exception/lifecycle regressions.

### Development tooling

- Refresh the development-only dependency lockfile to sharp 0.35.4 (including
  its matching native packages) and brace-expansion 5.0.12. Full and production
  npm audits report zero vulnerabilities; the generated Stream Deck runtime
  bundle is byte-identical before and after this tooling refresh.

### Compatibility and validation

- A-E/Auto, preset/settings schemas, plugin/parameter IDs, buffer choices,
  IPC v1 and same-rate operation are unchanged. No resampling, new reader
  ownership protocol or dual-graph crossfade is introduced.
- Windows Release build succeeded; CTest: 616 passed, 2 skipped, 0 failed
  (618 registered). Stream Deck: 22/22 tests; both npm audits: zero findings.
  Official plugin validation/packing, 14 version checks and archive integrity
  checks passed. Evidence and pending manual checks are tracked in
  [the candidate report](docs/RECEIVER_RELIABILITY_UPDATE.md). Real-device
  listening, live OBS reload and interactive UAC acceptance are still separate
  checks; previous v4.3.0 test/release counts do not certify this candidate.

## [4.3.0] - 2026-08-01

### Fixed

- **v4.2.0 default-device authority restored**: A valid device start with no
  preceding loss now adopts the platform's actual driver/input/output instead
  of reopening an older desired endpoint. Actual disconnect/error recovery
  continues to preserve and restore the selected targets.
- **Deferred adoption remains ordered**: A queued clean-start snapshot updates
  the default route only if the desired targets are unchanged, so a later
  settings restore, manual selection, or `Output: None` still wins.

### Compatibility

- Transactional device rollback, zero-active-channel recovery, monitor
  backoff, ASIO validation, updater hardening, IPC v1, Receiver identity,
  control schemas, presets, and settings remain unchanged.

### Tests

- The new default-route regression failed against v4.2.8 behavior and passes
  with the fix. Five focused default-route, real-loss, and stale-callback
  scenarios pass. The local Windows Release gate registered 582 tests: 580
  passed, 2 environment-dependent tests were skipped, and 0 failed. The Stream
  Deck suite passed 22/22 tests and produced a validated v4.3.0.0 package.
  Exact-tag CI run `30701998763` passed every required job and published five
  assets. Independent downloads matched all four payload checksums, and the
  Windows host, VST2, and VST3 binaries reported 4.3.0 and `NotSigned`.

---

## [4.2.8] - 2026-07-31

### Fixed

- **Last-selected device restoration**: Startup and Windows endpoint restarts
  preserve the saved driver, input, and output instead of accepting the first
  enumerated or system-default endpoint when JUCE opens a fallback without an
  error.
- **Direction-aware recovery**: Input-only and output-only loss now reconcile
  both saved endpoint identities while clearing only the recovery flags that
  were actually resolved. Selecting `Output: None` remains an intentional
  choice.
- **Stale callback protection**: Deferred device-start snapshots are
  generation-gated, so an earlier callback cannot overwrite restored settings
  or a newer manual device selection.
- **Fail-closed device starts**: A stream with an invalid sample rate, buffer
  size, driver identity, or saved endpoint identity remains muted and pending
  recovery rather than being adopted as the new preference.
- **Driver restoration**: A silent cross-driver fallback now switches back to
  the saved driver and endpoints. ASIO candidate recovery retains its validated
  candidate path and last-selected-device preference.

### Compatibility

- Device restoration is based only on the user's last saved driver and
  endpoint identities. No hardware name, including VB-Cable, is hard-coded.
- IPC protocol v1, the 192-byte shared-memory header, Receiver identity,
  Stream Deck actions, presets, and settings schema are unchanged.

### Tests

- Local Windows Release validation completed all 582 CTest registrations:
  580 passed, 2 environment-dependent tests skipped, and 0 failed
  (59 core + 521 host + 2 focused endpoint).
- Added 14 startup, fallback, one-direction recovery, stale-callback,
  `Output: None`, invalid-runtime, and driver-identity regression tests.
- Exact-tag CI run `30640495424` passed every Windows, macOS, Linux,
  Stream Deck, integrity, and publication job. The five public assets, all four
  payload hashes, and Windows 4.2.8 executable identity/unsigned state were
  independently verified after publication.
- Real-device audio and third-party VST crash containment were not verified for
  this release.

---

## [4.2.7] - 2026-07-31

### Fixed

- **Per-candidate ASIO validation**: Automatic ASIO fallback now accepts a
  device only after validating its identity, sample rate, buffer size, and
  usable active duplex channels. An unusable first candidate no longer prevents
  DirectPipe from trying the next available ASIO device.
- **Input-front dual mono**: Mono keeps the selected physical input/output pair
  active, averages the two inputs before the VST chain, duplicates the mono
  signal to internal L/R, and routes the processed two-channel result to the
  selected output pair. Genuine one-channel devices retain a bounded fallback.
- **Mono mask migration**: A legacy v4.2.6 one-bit channel mask is expanded to
  its two-channel pair during Mono restore. Temporarily unknown channel layouts
  preserve bounded saved pair indices until device apply, while a real
  one-channel input retains its native driver-default route during output
  changes and failed explicit-pair restore.
- **Recovery placeholder identity**: Disabled recovery rows are identified by
  their dedicated item ID instead of a name suffix, so real device names ending
  in `(Reconnect)` or `(Disconnected)` remain selectable.
- **Stream Deck parameter synchronization**: Plug-in parameter dials initialize
  and refresh from the host's actual value, reset to the plug-in-reported
  default, and no longer reuse stale values after plug-in or preset changes.
- **Independent dial throttling**: Plug-in and volume pending updates are keyed
  by action and target, preventing simultaneous controls from overwriting one
  another.
- **Accurate Stream Deck capabilities**: Encoder manifests no longer advertise
  unimplemented Push/Touch gestures. `npm run package` now delegates to the
  official Stream Deck CLI instead of creating a custom ZIP.
- **Queued HTTP semantics**: Asynchronously dispatched mutating routes return
  `202 Accepted` with backward-compatible `ok: true` plus explicit
  `accepted: true`; completed synchronous reads retain `200 OK`.
- **Updater executable identity**: Windows ZIP staging requires exactly one
  `DirectPipe.exe` whose FileVersion and ProductVersion match the requested
  release before replacement.
- **Retained update rollback**: Startup cleanup preserves the previous
  executable backup until the next update rotation while still removing
  transient update files.
- **Fail-fast missing-install recovery**: The Windows updater now checks that
  the installed executable still exists before archive extraction or
  PowerShell candidate validation, preserving an existing backup without a
  cold-process delay. Script tests allow a bounded 60 seconds for the first
  runner PowerShell/VersionInfo launch.

### Distribution

- **v4.2.6 withdrawal**: The v4.2.6 tag and assets remain for provenance, but
  the GitHub Release is marked withdrawn/prerelease and is not recommended.
  v4.2.7 replaces it after exact-tag CI and public artifact verification.
- **Unsigned Windows package**: No trusted code-signing certificate is
  configured. CI therefore requires every staged Windows binary to be
  `NotSigned`; browser or SmartScreen reputation warnings may still occur.

### Compatibility

- IPC protocol v1 and its 192-byte shared-memory header, Receiver identity,
  WebSocket action/state schemas, existing presets, and settings remain
  compatible.
- HTTP endpoint paths, request payloads, and the existing `ok: true` field are
  unchanged. Queued mutations add `accepted: true` and change the misleading
  `200 OK` status to `202 Accepted`.

### Tests

- Local Windows Release validation completed all 568 CTest registrations:
  566 passed, 2 environment-dependent tests skipped, and 0 failed
  (59 core + 507 host + 2 focused endpoint).
- Stream Deck tests passed 22/22; lint, dependency audit, production bundle,
  official validation, and official packaging also passed.
- Exact-tag CI run `30571612012` passed every Windows, macOS, Linux,
  Stream Deck, integrity, and publication job. Four downloaded payload hashes,
  the five-asset set, release body, and Windows 4.2.7 binary identities were
  independently verified after publication.
- Real-device audio, third-party VST crash-containment, and macOS/Linux hardware
  behavior remain outside this software-only evidence.

---

## [4.2.6] - 2026-07-31 (withdrawn)

### Fixed

- **Exact driver rollback**: A failed ASIO or Windows driver transition now
  restores the saved input, output, sample rate, buffer size, and channel masks
  instead of opening arbitrary Windows defaults. If the snapshot cannot be
  restored, DirectPipe closes the invalid stream and remains in recovery.
- **Transactional endpoint selection**: Failed input or output selection now
  recreates the previous duplex setup before returning the error. A failed
  `CABLE Input (VB-Audio Virtual Cable)` selection no longer leaves the main
  engine in an unintended input-only/default-device state.
- **First Windows-mode transition**: The first switch among Windows Audio
  shared, low-latency, and exclusive modes carries the current endpoint
  selection. The switch is cancelled if the target mode cannot expose those
  endpoints.
- **Endpoint-event coalescing**: Duplicate Windows state/property events are
  folded into one pending same-device reopen cycle.
- **Explicit same-device recovery**: When a saved endpoint needs recovery, the
  device combo selects a disabled `Device (Reconnect)` placeholder while
  leaving the real same-name device item clickable. Windows Audio marks only
  the lost direction; ASIO marks both sides of its duplex device.
- **Shutdown settings durability**: Non-plugin settings changed while a VST
  chain is loading or partial are merged with the last complete persisted
  chain. If no complete chain exists, a recovery sidecar restores those
  settings on next start without replacing slot/plugin files; Factory Reset
  removes the sidecar family.
- **ASIO runtime synchronization**: Successful ASIO selection adopts the
  device's actual buffer size and runtime sample rate while preserving an
  explicit requested sample-rate target when the driver reports a mismatch.
- **Bounded monitor recovery**: A missing monitor keeps three-second
  availability polling. If it is enumerated but repeatedly cannot be opened,
  retries back off 3→10→20→30 seconds. Automatic reconnect/open diagnostics
  are emitted on the first and every twentieth attempt.
- **Driver-aware latency estimate**: The bottom `Latency`, control API, and
  Stream Deck state now use the active driver's reported input/output latency,
  with an independent one-buffer fallback for an unreported direction, plus
  active-chain PDC. Callback execution time remains a CPU/XRun diagnostic and
  is no longer double-counted as signal-path delay.
- **Correct separate-monitor path**: `Mon` now follows the path that audio
  actually takes: main input-device latency + active PDC + adaptive monitor
  queue target + monitor output-device latency. It excludes the unrelated main
  output-device latency and shows unavailable rather than a false number when
  the monitor cannot open.
### Security / Distribution

- **Explicit Windows signature state**: Exact-tag CI signs and verifies the app
  and Receiver binaries when both trusted PFX secrets are configured. Without
  them it requires every staged binary to be `NotSigned` and publishes an
  explicitly unsigned package; partial configuration or any mismatched
  signature state fails the build. Canonical assets and `checksums.sha256`
  remain mandatory.
- **v4.2.5 withdrawal**: The v4.2.5 GitHub Release was removed after browser
  reputation warnings were reported. The immutable source tag is retained;
  v4.2.6 is its replacement. Public assets are produced only after the exact-tag
  build, test, package, and checksum gates pass.

### Compatibility

- IPC protocol v1 and its 192-byte shared-memory header are unchanged. Existing
  Receiver VST and Stream Deck v4.2.x packages remain wire-compatible; bundled
  copies are version-aligned only.

### Tests

- Local Windows Release validation completed all 546 CTest registrations:
  544 passed, 2 environment-dependent tests skipped, and 0 failed
  (59 core + 485 host + 2 focused endpoint). Stream Deck tests passed 5/5;
  dependency audit, bundle build, and package validation also passed.
  Real-device and third-party VST crash-containment checks remain pending.

---

## [4.2.5] - 2026-07-30 (withdrawn)

### Fixed

- **Bounded zero-active recovery**: Failed main-engine and monitor-output
  recovery now re-arm the full three-second cooldown instead of being retried
  by every 30 Hz status tick.
- **Selected monitor device startup**: The monitor manager now opens the
  configured shared-mode output directly. An unavailable or exclusively held
  system default can no longer prevent a different valid monitor device from
  opening.
- **Exclusive-output transition ordering**: DirectPipe now suspends a
  potentially conflicting monitor before opening an exclusive main output,
  restores it on rollback or when the resulting main endpoint differs, and
  leaves it disabled with a notification only when both paths resolve to the
  same endpoint.
- **Windows endpoint-event feedback**: Endpoint events caused by DirectPipe's
  own forced same-device reopen are suppressed for a bounded settle window.
  Windows Audio Exclusive Mode is also classified consistently as exclusive
  during monitor-conflict checks.

### Changed

- **Release synchronization**: Host, bundled Receiver, Stream Deck metadata,
  current documentation, release notes, and test inventory are aligned to
  v4.2.5. IPC protocol v1, the 192-byte shared-memory header, presets, Stream
  Deck actions, and control payload schemas remain compatible.

### Tests

- Added regressions for failed main and monitor zero-active recovery, opening a
  selected monitor without first opening the system default, exclusive-main
  monitor preflight, Windows exclusive-driver classification, and endpoint
  event suppression. Local Windows Release CTest completed all 500
  registrations: 498 passed, 2 environment-dependent tests skipped, and 0
  failed.
- Corrected the platform-audio regression itself so macOS and Linux validate
  their native shared device types instead of applying a Windows-only
  expectation. The failed `v4.2.4` CI tag was not published as a GitHub Release.
  The v4.2.5 GitHub Release was later withdrawn; its immutable source tag is
  retained for provenance.

---

## [4.2.3] - 2026-07-29

### Fixed

- **Late plug-in PDC refresh**: DirectPipe now observes latency-change reports
  from every loaded processor and refreshes the audio graph on the message
  thread. A plug-in that publishes its active latency after being un-bypassed
  now updates the bottom `Latency:` value, WebSocket `latency_ms`, HTTP
  `/api/perf` `latencyMs`, and chain PDC fields without another device or chain
  change.
- **Redundant latency rebuilds**: Generic plug-in host-display notifications
  that carry JUCE's default latency flag no longer rebuild the graph when the
  active serial chain's reported PDC is unchanged.
- **Queued recovery lifetime**: Destroying an `AudioEngine` now invalidates
  pending message-thread recovery work even when initialization never reached
  the running state, preventing a stale callback from accessing the released
  engine.

### Changed

- **Release synchronization**: Host, bundled Receiver, Stream Deck metadata,
  current documentation, release notes, and test inventory are aligned to
  v4.2.3. IPC protocol v1, the 192-byte shared-memory header, presets, Stream
  Deck actions, and control payload schemas remain compatible.

### Tests

- Added regression coverage for late latency publication after un-bypass,
  unchanged host-display notifications, and preloaded-chain listener
  registration. The zero-active-channel recovery test now drains queued work
  after engine destruction. Local Windows Release CTest completed all 492
  registrations: 490 passed, 2 environment-dependent tests skipped, and 0
  failed.

---

## [4.2.2] - 2026-07-29

### Changed

- **Total latency reporting**: The bottom status bar, WebSocket state
  `latency_ms`, and HTTP `/api/perf` `latencyMs` now include the active plugin
  graph's reported PDC in addition to the input/output buffer estimate and
  measured callback execution time. Bypassed plugins are excluded. This remains
  an estimate, not a hardware loopback measurement.
- **Latency diagnostics**: Existing control-state `chain_pdc_samples`,
  `chain_pdc_ms`, and per-plug-in `latency_samples` fields provide the reported
  PDC breakdown behind the new total. IPC, preset, Stream Deck action, and
  control-client contracts remain compatible.
- **Documentation and maintenance rules**: Current API/state counts, hotkey
  defaults, slot filenames, Stream Deck dependency/version data, known DSP
  limitations, and source-comment guidance now match the implementation.

### Fixed

- **Initial control-state channel mode**: The default `channel_mode` snapshot now
  starts at Stereo (`2`), matching the AudioEngine default instead of briefly
  reporting Mono before the first runtime refresh.
- **DSP cleanup**: Removed unused Auto Gain smoothing coefficients and clarified
  the non-48kHz noise-removal passthrough and immediate VST bypass-tail behavior
  without changing either runtime contract.

---

## [4.2.1] - 2026-07-15

### Fixed

- **Recording lifecycle and playback state**: Recording completion is retained for direct stop and audio-device restart/loss paths. Writer publication/teardown is serialized, only accepted writer blocks count toward duration, dropped blocks are diagnosed, rapid restarts use unique filenames, and Play remains scoped to the selected/default recording folder.
- **Noise-removal latency and large blocks**: The RNNoise output FIFO is callback-size aware, seeded with the declared 480-sample delay, safe through 4096-sample callbacks, and reports zero latency for unsupported-rate passthrough.
- **VST graph lifecycle race**: Device prepare/release and message-thread graph mutations now share a `graphControlLock_ -> chainLock_` control boundary while `processBlock()` remains lock-free. Pending async replacements can be invalidated without resurrecting cleared state.
- **Reset, autosave, and slot durability**: Factory Reset always exits loading state; Clear/Reset invalidates stale loads; failed writes retain dirty state; unsafe slot switch/copy/export/rename operations abort; active-slot import keeps rollback state until load success.
- **Transactional preset and backup restore**: Every target plug-in chain is prepared before live state changes. External settings/control/audio/slot state is committed with rollback protection, and the live graph is swapped once only after the full restore is ready.
- **Backup and settings errors**: Full Backup carries recording-folder configuration, live reset/import applies it, partial device restore and settings/control write failures are surfaced, and failed file deletion is no longer reported as complete success.
- **UI callback lifetime**: Asynchronous popup-menu callbacks use component-safe lifetime guards instead of dereferencing destroyed tabs/windows.
- **MIDI learn concurrency**: Learn completion is delivered on the JUCE message thread, superseded or shutdown sessions cannot run stale callbacks, rescans preserve lifetime state, and the timeout/input boundary has a single synchronized winner.
- **Receiver restart and RT safety**: Receiver detects a replaced POSIX shared-memory object or producer generation and reconnects, mapping/unmapping and host latency notification move out of the audio callback, and unmap waits for in-flight callbacks without changing the IPC layout.
- **Control/update state**: The control API publishes the active preset. Windows in-app updater downloads for v4.2.0 and later require an exact readable `checksums.sha256` entry and matching SHA-256; manual browser downloads are outside this check. Network/API failures and repeated update checks have explicit lifecycle/error handling.

### Changed

- **Release publication order**: CI validates and builds artifacts/checksums before promoting a draft GitHub Release, preventing an assetless public latest release on build failure.
- **Windows compatibility gate**: Release packaging fails when required VST2 or ASIO SDK inputs are absent instead of publishing an artifact without advertised support.
- **Version alignment**: App, bundled Receiver, Stream Deck package, changelog, release notes, and current documentation are aligned to 4.2.1.

### Tests
- Added deterministic recorder lifecycle/drop accounting, RNNoise 128-4096 partition invariance, concurrent VST lifecycle/structure, transactional preset/backup restore, autosave retry/reset, MIDI learn generation/timeout, Receiver generation, updater integrity, and release-workflow regression coverage.
- Local Windows Release build passed for the app, Receiver VST2/VST3, and all three test executables.
- CTest registered 484 tests: core 59/59 passed; host 421 passed and 2 environment-dependent tests skipped out of 423; focused endpoint 2/2 passed; 0 failed.
- The event-signaled IPC regression passed 100/100 stress iterations after making coalesced Windows wake-ups bounded and drain-based.
- Stream Deck tests passed 5/5; its production bundle build and package validation succeeded.
- Version-only metadata, UTF-8 text integrity, JSON/YAML parsing, `git diff --check`, and SDAD v3.2.2 strict Doctor gates passed.
- Real-device audio, third-party VST crash containment, and macOS/Linux hardware checks were not run and remain separate evidence gates.

---

## [4.2.0] - 2026-07-10

### Added
- **Selected-input endpoint watcher**: Windows Core Audio property/state notifications for the selected capture endpoint now drive same-device recovery for **Audio enhancements**, **Voice Clarity**, **Voice focus**, default-format, and exclusive-mode changes even when JUCE emits no stop callback. Recovery is endpoint-event based, not silence based.
- **Dedicated endpoint tests**: Added a focused endpoint-watcher executable and CI/pre-release coverage alongside the core and host suites.
- **Stream Deck reconnect tests**: Added Node coverage for discovered-port use, stale socket cleanup, and reconnect scheduling.

### Changed
- **Monitor clock bridge and lifecycle**: MonitorOutput keeps adaptive fractional playback, bounds target fill, drains in-flight main-RT writes before ring mutation, and rejects stale recovery/reinitialize callbacks with lifecycle generations.
- **Control-server ownership**: HTTP client sockets use shared lifetime ownership and stable plugin snapshots. WebSocket clients become broadcast-visible only after handshake/initial-state completion, queued state is re-snapshotted before send, and shared connection snapshots stay alive through writes.
- **Exact backup semantics**: Settings-only and full-backup import now operate as rollback-capable transactions. Restore entry points atomically claim the single load owner and reject another active load, a partial chain, or an unstable VST transition; full restore additionally requires explicit stable-runtime proof. Full export applies the same loading/partial/unstable guard and reports active-slot, control staging, or structurally corrupt slot failures instead of overwriting a valid slot or emitting an incomplete backup.
- **Strict control schema**: WebSocket numeric/string/boolean parameters, imported optional action fields, action enums, MIDI type/CC/note/channel ranges, server ports, and boolean fields are validated before conversion or dispatch.
- **Release workflow gates**: CI checks out a requested release tag, verifies it against the canonical version, and runs Stream Deck tests/validation. Version-only checks now cover Receiver and package-lock metadata plus current/versioned release bodies.
- **Stream Deck dependency security refresh**: Updated the production `ws` dependency to 8.21.0 and refreshed the transitive lockfile; full and production-only `npm audit` now report 0 vulnerabilities.

### Fixed
- **Manual output mute preservation**: Manual and automatic device-loss mute ownership are tracked separately. Endpoint/panic recovery no longer clears user mute intent, while clearing manual mute cannot bypass an active automatic loss mute.
- **Stale monitor callbacks**: Queued fallback/recovery and main-device restart callbacks can no longer close or revert a newly selected monitor device.
- **RT teardown races**: Monitor and SharedMemWriter close admission and drain in-flight writes before resetting ring memory or unmapping shared memory.
- **Preset structural recovery**: Parseable corrupt primaries such as `{}`, malformed plugin entries, or non-canonical Base64 state no longer overwrite destinations or block recovery from valid `.bak`/legacy backups; a valid backup can still load if primary self-repair copying fails. Legacy numeric slot families whose only surviving file is `.bak` or `.backup` migrate to the canonical letter slot, so occupied slots remain loadable and are included in full backups. Startup autosave recovery also honors an explicit `outputMuted` value from a backup-only or locked-primary family, including partial plugin loads.
- **Settings rollback gap**: A late control-config save failure no longer leaves already-applied audio settings behind.
- **Control mapping defaults**: Invalid persisted actions no longer silently become `PanicMute`, and invalid MIDI enums no longer create dead mappings.
- **Updater transaction and command safety**: The Windows updater stages replacements, preserves/rolls back a known-good executable, escapes literal percent paths, rejects non-strict release tags, and waits only for the exact launching DirectPipe PID. Finished/failed download workers are reaped so a later update attempt can retry, and a lifecycle mutex serializes reap/start/destruction around the reusable `std::thread`.
- **WebSocket dead-client accumulation**: Close/read-error/failed-handshake exits close their sockets and are swept even while no state broadcasts occur, so idle dead clients cannot consume the client limit.
- **Device state reporting**: Directional input/output losses now report `InputLost`/`OutputLost` instead of being masked as `BothLost` by the generic loss flag. Output None selection or manual output-loss clearing publishes direction-first and rechecks/re-arms recovery, so a concurrent input loss cannot be cleared from aggregate `deviceLost` state.
- **Stream Deck discovery/reconnect**: The host announces the actual WebSocket port immediately and every 2 seconds; the plugin binds UDP discovery before its first WebSocket attempt, uses the discovered port, and clears stale socket state across close/error paths.

### Upgrade
- For **Windows v4.1.2 → v4.2.0**, use the GitHub Windows ZIP once. The new transactional updater protects updates initiated by v4.2.0 and later, but cannot change updater code already installed in v4.1.2.
- Receiver VST replacement is not required for these host-side fixes; the control API and Receiver IPC protocol remain compatible.
- Update the Stream Deck plugin to 4.2.0 for discovery/reconnect fixes. GitHub provides the manual package; Marketplace publication remains a separate submission step.

### Tests
- Release build completed for the app, Receiver VST2/VST3, and all test targets.
- `directpipe-tests`: 52/52 passed.
- `directpipe-host-tests`: 391 total, 389 passed, 2 environment-dependent skips.
- `directpipe-endpoint-watcher-tests`: 2/2 passed.
- CTest: 445 registered, 0 failures, 2 environment-dependent skips.
- Stream Deck tests: 5/5 passed; build and package validation passed.
- Focused endpoint automation passed; real-device **Audio enhancements**, **Voice Clarity**, **Voice focus**, and default-format changes remain an unexecuted manual field check for this local run.

---

## [4.1.2] - 2026-07-07

### Fixed
- **Device-change input loss guard**: External device stops/errors now immediately mark input lost, auto-mute output, and clear meters; reconnection no longer accepts a fallback/current device while `inputDeviceLost_` is waiting for the saved input target. Same-device Windows endpoint restarts, such as microphone enhancement toggles, keep the loss state until DirectPipe re-opens the same device setup, preventing wrong-input capture, silent receive, or buzz-like audio after device changes.
- **Immediate retry on device-list changes**: Device-list notifications now bypass the 3-second reconnect polling cooldown, so a returning microphone/output endpoint is retried immediately instead of waiting for the next timer tick.
- **Manual device-toggle workaround removal**: Same-device restarts now force a same-setup re-open after a short settle delay, replacing the previous workaround of switching to another input device and switching back.
- **Per-direction manual device selection**: Manual input selection no longer clears pending output loss/auto-mute, and manual output selection no longer clears pending input loss. ASIO/full driver selection still clears both directions only after the combined device switch succeeds.
- **Stale reconnect callback guard**: Pending delayed same-device re-open callbacks are generation-guarded and canceled when the user changes driver/device type or ASIO device, so an old Windows endpoint-restart timer cannot reopen a superseded setup.
- **Intentional-change reconnect race**: Immediate reconnect from device-list notifications is ignored while an intentional device reconfiguration is in progress.
- **Strict ASIO startup restore**: Saved ASIO startup restore now treats ASIO as one duplex driver. Mismatched saved input/output names are normalized to one ASIO target, saved ASIO targets no longer fall through to other ASIO drivers such as FL Studio ASIO or Realtek ASIO when the saved device is missing, and ASIO SR/BS/channel-mask restore is delayed until that saved ASIO device is actually active.
- **Plugin-chain partial restore detection**: Preset and settings imports now report failure when a requested VST entry cannot be loaded, and malformed plugin-chain JSON is rejected before audio/slot state is applied, so incomplete plugin-chain restores arm the partial-load guard instead of being treated as clean loads.
- **Settings/full-backup restore prevalidation**: Settings-only and full-backup imports validate audio, control, and slot payload shape before applying dependent sections, reducing half-applied restore states after invalid backup content.
- **Full-backup slot rollback**: Full-backup slot-file restore now snapshots existing slot files and rolls them back if the exact slot clear/write phase fails, preventing partially updated quick-slot files after file-system errors.
- **Preload shutdown join cleanup**: Plugin preload cancellation now moves background work onto shared state with bounded message-thread shutdown cleanup, avoiding indefinite waits or owner lifetime hazards if a preload is stuck.
- **Windows auto-start command quoting**: The HKCU Run entry now stores the executable path as a quoted command, so installs under paths with spaces such as `Program Files` start correctly after reboot.

### Release
- **Version metadata sync**: App, bundled Receiver plugin metadata, Stream Deck manifest/package metadata, README, user guide, product spec, architecture notes, log rules, building docs, changelog, and release body are aligned to v4.1.2.
- **Host-side hotfix scope**: v4.1.2 is documented as a host-side audio-device recovery and save/restore hardening hotfix. Users do not need to reinstall Receiver VST only because of this release.

### Tests
- Added regression coverage for input-loss retry protection, external device stop/error muting, same-device endpoint restarts, cooldown bypass on device-list changes, per-direction manual device-loss clearing, strict ASIO duplex restore, malformed/incomplete plugin-chain import reporting, partial-load autosave guards, backup prevalidation, full-backup slot rollback, and quoted Windows auto-start commands.
- Rebuilt Release app, Receiver, and test targets, then ran core/host validation: `directpipe-tests` 52 passed; `directpipe-host-tests` 329 tests, 327 passed, 2 environment-dependent tests skipped; `ctest` 381 registered, 0 failed, 2 skipped.

---

## [4.1.1] - 2026-07-03

### Fixed
- **Preset slot cache crash (#4)**: Slot-cache hits now compare the cached plugin chain against the saved slot file by plugin type/name/path before swapping cached instances into the active chain. Duplicate VST entries with different saved state no longer reuse an incompatible cached chain.
- **Partial cache-swap failure recovery**: Failed cached-instance swaps leave the currently active VST chain intact and fall back to a cold slot load instead of leaving a partially moved plugin chain behind.
- **Preset state preservation on cache fallback**: Cache-hit state refresh now copies fresh slot-file state into preloaded requests instead of moving it out before the cached graph swap succeeds, so cold fallback keeps the saved plugin state intact.
- **Settings-only backup shape**: Settings-only `.dpbackup` exports now strip slot-chain data and `activeSlot`, so importing settings cannot silently overwrite presets or jump the active slot.
- **Backup import failure reporting**: Settings and full-backup imports now propagate failed audio-settings imports to the caller instead of silently reporting success after a partial restore.
- **Full backup restore exactness**: Full restore now saves the active slot before export, falls back to atomic-write backup files while importing, deletes slots that are missing from the backup, clears stale `.bak`/`.backup`/`.tmp` and legacy numeric slot families, and refreshes slot occupancy/names/preload cache after restore.
- **Audio restore hardening**: Startup/tray restore keeps staged desired device state across invalid driver callbacks, preserves requested ASIO sample rate during restore, only clears startup restore pending after the saved targets are actually active, and recovers from zero-active-channel or mismatched explicit-channel starts without requiring manual device toggles.

### Release
- **Version metadata sync**: App, bundled Receiver plugin, Stream Deck manifest/package metadata, README, user guide, product spec, architecture notes, log rules, building docs, changelog, and release body are aligned to v4.1.1.
- **Host-side hotfix scope**: v4.1.1 is documented as a host-side hotfix. Users do not need to reinstall Receiver VST only because of this release.

### Tests
- Added regression coverage for duplicate-plugin preset cache validation, fresh-state preservation on cache fallback, settings-only backup import shape, import failure propagation, full-backup exact slot restore, backup-family cleanup, backup-fallback import, zero-active-channel recovery, explicit-channel readiness, zero-active-monitor-output guards, and ASIO sample-rate restore preservation.
- Rebuilt Release targets and ran full core/host validation: `directpipe-tests` 52 passed; `directpipe-host-tests` 310 tests, 308 passed, 2 environment-dependent tests skipped; `ctest` 362 registered, 0 failed, 2 skipped.

---

## [4.1.0] - 2026-06-21

### Changed
- **Adaptive PLL monitor bridge**: Separate monitor output now uses fractional read playback with linear interpolation and an adaptive PLL controller to absorb small independent-device clock drift. Normal drift correction no longer discards frames.
- **Runtime-derived monitor target**: Monitor target fill is derived from producer block size, monitor consumer block size, sample rate, ring capacity, and recent underrun/stability behavior. Repeated underruns raise the target gradually; stable fill lowers it toward the runtime-derived minimum.
- **Emergency trim fallback only**: Old-frame trim is now reserved for near-overflow safety fallback and still uses a short fade-in after emergency trims.
- **Monitor audit snapshots**: Audit Mode `MONITOR` lines now include PLL/fill fields such as `fillFrames`, `targetFill`, `targetReason`, `playbackRatio`, `pllErrorFrames`, `pllErrorMs`, `pllCorrection`, `driftEstimate`, `priming`, `emergencyTrimDelta`, `underrunDelta`, `droppedFramesDelta`, block sizes, sample rate, and ring capacity.
- **Inherited release-prep notes**: This is the next public release after v4.0.9, so the startup/tray device-restore, XRun-window, and broader Audit Mode work prepared after v4.0.9 is included in v4.1.0.

### Fixed
- **Startup/tray WASAPI restore**: Settings restore now remembers the saved input/output device targets even when Windows has not finished enumerating devices at login. DirectPipe keeps waiting for the saved devices instead of accepting an unintended fallback device as success.
- **Small monitor buffer crackle/cutout**: The monitor callback avoids repeated partial audio plus zero-fill and uses adaptive fractional playback instead of normal drift frame drops, reducing the need to raise the monitor buffer above the device minimum.
- **Runtime monitor block-size changes**: When the main producer block size or monitor consumer block size changes, MonitorOutput re-enters priming so the newly derived target fill is honored before playback resumes.
- **Main OUT protection**: Monitor output remains post-VST/post-Safety, does not run the VST chain twice, and stays below main OUT scheduling priority.
- **Monitor callback scheduling on Windows**: The separate monitor WASAPI callback thread now registers with MMCSS `Pro Audio` at normal priority instead of critical priority, so monitor output does not preempt the main OUT callback and inflate OUT XRuns.
- **MMCSS lifecycle contract**: Main OUT and monitor AvRT cleanup now avoids cross-thread `AvRevertMmThreadCharacteristics` calls and publishes cached AvRT function pointers before allowing RT registration.
- **Inactive monitor routing cost**: The main audio callback now skips monitor scaling/copy work unless the separate monitor output is actually `Active`, reducing RT work during monitor device loss, sample-rate mismatch, or reconnect.
- **Inactive monitor meter reset**: Monitor RMS level is cleared immediately when monitor routing is disabled or inactive, so Audit Mode and UI meters do not report stale monitor audio.
- **XRun display over-reporting after UI stalls**: The 60-second XRun rolling window now advances every elapsed bucket when the message thread is delayed by device restart/restore work, so stale XRuns age out on time instead of lingering for minutes.
- **Audit XRun delta accuracy**: Audit Mode `xrunDelta` now comes from a monotonic XRun event counter instead of comparing 60-second rolling totals, preventing stale bucket aging from appearing as new XRuns.

### Diagnostics
- **Wider Audit Mode audio snapshots**: Audit Mode now emits rate-limited `AUDIO` and `MONITOR` status snapshots from the message thread, including desired/actual devices, SR/BS, CPU/processing time, XRUN and callback-overrun deltas, monitor dropped/underrun/trim deltas, and mute/lost/IPC/limiter flags.

### Release
- **Version metadata sync**: App, bundled Receiver plugin metadata, Stream Deck manifest/package metadata, README, user guide, product spec, architecture notes, log rules, building docs, and release body are aligned to v4.1.0. Existing Receiver VST installs do not need manual replacement for these host-side fixes.
- **Platform support wording sync**: Release docs now consistently distinguish Windows as the stable, locally verified v4.1.0 target from macOS beta and Linux experimental CI/source-supported builds. Stream Deck support is documented as a separate cross-platform package.

### Tests
- Added fractional ring-buffer interpolation coverage, adaptive PLL/target policy coverage, MonitorOutput callback state regression coverage, startup restore retry coverage, inactive monitor meter reset coverage, and bounded monitor drift regression coverage.
- Rebuilt the Release app/plugin/test targets and reran full core/host test validation.

---

## [4.0.9] - 2026-06-20

### Fixed
- **Monitor drift trim over-correction**: The v4.0.8 monitor latency drift trim now accounts for both the main audio callback producer block size and the monitor-device consumer block size. This prevents the monitor ring buffer from being trimmed below the main callback granularity when the monitor buffer is smaller than the main buffer, reducing dropouts without reverting the long-session drift protection.
- **Monitor behavior clarification**: Confirmed the monitor path still receives the already processed post-VST/post-Safety audio buffer; no second VST processing pass is performed for monitor output.
- **Defensive audio buffer edge handling**: `AudioRingBuffer`, `OutputRouter`, `MonitorOutput`, `SharedMemWriter`, and `AudioRecorder` now guard zero-channel, null-channel, or short-source-buffer calls so edge-case silence paths do not reuse stale audio or read past the source buffer.
- **Preset slot switch crash guard**: Slot-cache hits now verify the cached plugin chain against the current slot file by plugin type/name/path before swapping instances, preventing stale preload entries from being reused after reset, restore, delete, or import operations.
- **Factory Reset slot cleanup**: Factory Reset and Clear All Presets now clear in-memory slot names, occupancy state, pending slot loads, and the preload cache immediately after destructive slot cleanup, so deleted slot names do not remain visible.
- **Preset backup cleanup**: Preset reset/delete/copy/import/export paths now consistently remove `.bak`, `.backup`, `.tmp`, and legacy numeric slot files, preventing stale atomic-write backups from reviving old settings or slot names.

### Tests
- Added `MonitorDriftPolicyTest`, `AudioRingBufferTest`, and `OutputRouterTest` coverage for small-monitor-buffer, large-producer-block, zero-channel, null-channel, and short-source-buffer cases.
- Rebuilt and ran targeted audio routing/drift tests, targeted preset/settings tests, and the full host test suite for the slot reset cleanup and audio edge-case paths.

---

## [4.0.8] - 2026-06-12

### Fixed
- **Full Restore audio refresh**: Full backup/preset restore now reopens the current audio device when the driver reports an invalid stopped state such as `SR=0`, so ASIO and WASAPI restores can recover audio without requiring a second restore or manual buffer/device change.
- **Monitor latency drift compensation**: Separate monitor output now trims stale ring-buffer frames when independent device clocks drift apart, keeping macOS/CoreAudio monitoring latency bounded instead of letting it grow until monitoring is toggled (#3).
- **Invalid audio device state guards**: Device start, driver switch, sample-rate apply, and IPC enable paths now reject invalid `SR=0`/buffer state before it can overwrite current or desired runtime audio settings.
- **Restore-time device loss state**: Channel mask restore now applies device setup through AudioEngine's intentional-change path, preventing normal restore stop/start cycles from being mistaken for external device loss.
- **Uninitialized driver type changes**: Setting a driver type before `AudioEngine::initialize()` now records intent without opening a real audio device or leaking callbacks into teardown.

---

## [4.0.7] - 2026-05-26

### Added
- **Tray Panic Mute toggle**: The tray/menu bar right-click menu now includes a checked `Panic Mute` item directly under `Show Window`, using the same restore-safe Panic Mute path as the main UI button.

### Changed
- **Version and release docs sync**: Updated app, Receiver plugin, Stream Deck plugin, README, user guide, architecture/spec docs, and release body references for v4.0.7.

### Fixed
- **Monitor output sample-rate mismatch freeze**: Monitor sample-rate mismatch is now treated as a disabled configuration state instead of a retryable device-loss state, preventing the UI message thread from entering a tight monitor reconnection loop. Fixes [#2](https://github.com/LiveTrack-X/DirectPipe/issues/2).
- **Monitor reconnection success reporting**: Monitor reconnection success logs and notifications now require the monitor output to actually become `Active`, avoiding false "reconnected" messages after a mismatch.
- **Monitor teardown loss noise**: Internal monitor restart/shutdown no longer reports its own teardown as an external device-lost event.
- **Sample-rate apply state alignment**: When an audio device applies a different sample rate than requested, DirectPipe now aligns desired/current sample-rate state to the actual runtime value instead of keeping a stale requested value.
- **Failed settings apply guards**: Failed driver/device/channel/monitor setting changes no longer mark settings dirty or overwrite desired runtime targets, preventing invalid selections from being saved or retried later.

---

## [4.0.6] - 2026-05-20

### Added
- **Panic Mute tray/menu bar indicator**: When Panic Mute is active, the tray/menu bar icon now shows a red slash overlay so the emergency muted state is visible even while the main window is hidden.

### Changed
- **Stream Deck update load reduction**: Split control-state broadcasts from high-frequency telemetry and throttle telemetry updates, reducing Stream Deck UI traffic while keeping control changes immediate.
- **Stream Deck render caching**: Added action render caching to avoid repeated SDK image/title updates when state has not actually changed.

### Fixed
- **Stream Deck Panic Mute visual state**: Panic Mute now forces the matching Stream Deck key image/title so muted and unmuted states do not appear inverted after Stream Deck profile cache refreshes.
- **Panic Mute restore path**: Host-side restore now tracks pending Panic Mute restoration separately from the engine mute flag, so explicit Stream Deck unmute commands can restore the previous output/monitor/IPC state on the first command.

### Known Issues / 확인 중
- **Full Restore runtime refresh gap / 전체 복원 후 런타임 갱신 누락 의심**: After importing a full backup, restored VST/IPC processing may not become active until the audio device is restarted, for example by changing buffer size or reselecting the device. This appears to be a restore-time runtime refresh issue when the saved device setup matches the current device setup. 전체 백업 복원 후 저장된 장치 설정이 현재 설정과 같으면 오디오 장치 재시작이 생략되어 VST/IPC 런타임이 바로 준비되지 않을 수 있습니다. 임시 우회는 버퍼 사이즈 변경 또는 장치 재선택입니다. v4.0.8에서 해결됨 / Fixed in v4.0.8.

---

## [4.0.3] - 2026-03-22

### Added
- **Startup behavior option (tray launch)**: Added `Start Minimized to Tray` toggle to both Settings > Application and tray right-click menu, backed by `settings.dppreset` persistence so both entry points stay in sync.

### Changed
- **Auto-start label (cross-platform UI consistency)**: Unified tray menu and Settings toggle to use a single platform label source via `Platform::getAutoStartLabel()` (`Open at Login` on macOS, `Start with System` on others), removing Windows-specific hardcoded wording from the Settings toggle path.

### Fixed
- **Global Safety Guard runtime (legacy SafetyLimiter naming)**: Global stage now runs zero-latency sample-peak guard behavior (stereo-linked, instant attack, release smoothing, final hard clamp) with legacy class/API/action names preserved for compatibility.
- **BuiltinAutoGain post limiter**: Added constant-latency post limiter after AGC (default `-1.0 dBTP`, fixed internal `1.0ms` lookahead + `50ms` release, constant delayed path, hard clamp). Advanced UI exposes `Limiter Ceiling` only.
- **ASIO channel selection reset on driver/device switch**: Preserved per-driver input/output channel masks in `DriverTypeSnapshot`, and persisted explicit `inputChannelMask`/`outputChannelMask` index arrays in preset JSON for restart-safe restore (including non-contiguous routing). Invalid saved indices now fall back to safe defaults.

---

## [4.0.2] - 2026-03-19

### Added
- **Input Mute**: Independent input mute — silences microphone while VST chain continues processing (reverb tails fade naturally, AGC enters freeze). [INPUT] button in INPUT section, green=active / red=muted
- **VSTChain.isStable()**: Additional auto-save safety net
- **XRun**: Click CPU/XRun label to manually reset counter

### Changed
- **State Model (breaking)**: `active_slot` now 0-5 (5=Auto). `auto_slot_active` deprecated
- **Input Mute Toggle**: Now independent from Panic Mute
- **`input_muted` state field**: Now independent from `muted`
- **Mute Button UX**: INPUT/OUT/MON/VST/PANIC/AUTO button colors and labels now clearly distinguish normal/user-mute/panic-lock states (PANIC active shows `UNMUTE`)

### Fixed
- **XRun**: 60-second window drift — now uses real elapsed time
- **Panic**: Shows notification when recording was stopped during panic mute
- **UI**: Freeze Level label LUFS → dBFS, AGC labels clarified (Boost/Cut)
- **Noise Removal**: `holdSamples` and `gateSmooth` are now recalculated from runtime sample rate to preserve intended timing across SR changes

---

## [4.0.1] - 2026-03-19

### Fixed
- **NoiseRemoval**: Ring buffer uint32_t overflow causing permanent silence after ~25h continuous use
- **HTTP API**: Strict numeric validation — reject mixed alpha-numeric input (e.g., "abc0.5")
- **UI**: Plugin chain editor negative height on very small window
- **State Broadcast**: activeSlot clamped to 0-4, added `auto_slot_active` field for WebSocket/SD clients
- **Linux**: Complete XDG Desktop Entry Exec key character escaping per spec §6
- **macOS**: Notify user when hotkey accessibility permission not granted
- **Linux**: Show "unsupported" message in Hotkeys tab instead of non-functional UI
- **HTTP API**: Escape JSON special characters in API responses
- **Platform**: AutoStart setters return bool, notify user on failure
- **IPC**: Restrict POSIX semaphore/shm permissions to owner-only (0600)
- **XRun Tracking**: Device restart no longer clears XRun history — display persists for full 60s window
- **Audio RT**: Moved MMCSS LoadLibraryA call from RT callback to audioDeviceAboutToStart
- **MIDI**: Fixed LearnTimeout use-after-free when timer callback destroyed itself
- **Preset**: Added loadingSlot_ guard to Reset Auto to prevent intermediate state auto-save
- **Audio**: Recorder now stops on device loss (audioDeviceStopped) to prevent WAV corruption
- **Preset**: Auto first-click failure now sets partialLoad_ to prevent saving incomplete chain
- **Preset**: pendingSlot_ cleared on Factory Reset / Clear All Presets
- **State**: Plugin name now included in quickStateHash — name changes trigger WebSocket broadcast
- **WebSocket**: broadcastToClients releases clientsMutex_ before socket writes — prevents slow client blocking shutdown
- **IPC**: Receiver VST now calls detach() before close() on failed producer check — fixes spurious multi-consumer warning
- **Thread Safety**: audioDeviceAboutToStart non-atomic variable writes deferred to message thread via callAsync
- **Update**: PowerShell batch script now escapes single quotes in paths (e.g., O'Brien user profiles)
- **Audio**: Added null guard on outputChannelData for ASIO legacy drivers
- **Preset**: parseSlotFile now uses .bak fallback (loadFileWithBackupFallback) for crash resilience
- **UI**: Plugin removal now identifies by index+name, not name-only (fixes duplicate-name removal)
- **WebSocket**: Sends RFC 6455 close frame (1009) before disconnecting oversized-message clients
- **Settings**: importAll/importFullBackup now check platform compatibility internally
- **Platform**: macOS/Linux AutoStart uses atomicWriteFile for crash-safe plist/desktop writes
- **MIDI**: Guard LearnTimeout callAsync with alive_ flag — prevent use-after-free on rapid shutdown
- **Audio RT**: Add release/acquire barrier for MMCSS cached function pointers (ARM memory ordering safety)
- **Audio RT**: Guard partial GetProcAddress failure — null both pointers to allow retry
- **VST**: Validate nodeId in openPluginEditor second lock scope — prevent TOCTOU use-after-free
- **HTTP**: Close client sockets on HttpApiServer::stop() — prevent shutdown hang on blocked handlers
- **WebSocket**: Close socket on handshake failure — prevent zombie connections in clients_ vector
- **Cache**: Remove dangerous thread detach in PluginPreloadCache::cancelAndWait — leak instead of use-after-free
- **IPC**: Add atomic detach guard to RingBuffer — prevent null deref on concurrent detach/write
- **Audio**: Protect desiredDevice_ reads in audioDeviceAboutToStart with SpinLock (cross-thread safety)
- **Settings**: Guard SettingsAutosaver callAsync with alive_ flag — prevent use-after-free on fast quit
- **State**: Fix masterBypassed computation — no longer reports true when plugins are unloaded (DLL missing)
- **WebSocket**: Handle continuation frame (opcode 0x0) — prevent stream corruption on fragmented messages
- **Audio**: Log error when driver snapshot restore fails (setAudioDeviceSetup return value was ignored)
- **Preset**: Sync loadSlot path now sets partialLoad_ — prevent auto-save overwriting incomplete chains
- **WebSocket**: Check sendFrame return on initial state delivery — disconnect on failure
- **Preset**: Allow clearing slot name to empty (previously ghost name persisted in JSON)
- **Settings**: Reset activeSlot to A on .dpbackup import (slot files not included in backup)
- **Receiver**: Guard against processBlock before prepareToPlay — prevent infinite loop on empty buffer
- **Receiver**: Reset lastOutputSamples_ in releaseResources — prevent stale fade-out data
- **Receiver**: Add isBusesLayoutSupported for mono — fix OBS mono source left-channel-only output
- **Receiver**: Report latency via setLatencySamples — enable DAW latency compensation
- **Receiver**: Detect stale consumer_active after OBS crash — suppress false multi-consumer warning
- **Receiver**: Add drift compensation hysteresis — reduce micro-gaps at Ultra Low preset
- **Receiver**: Use saved buffer data in fade-out — eliminate click artifact on underrun
- **Stream Deck**: Enable autoReconnect — recover from host restarts without UDP
- **Stream Deck**: Clear stale state on reconnect — prevent displaying previous session data
- **Stream Deck**: Handle activeSlot -1 and auto_slot_active — correct preset display
- **Stream Deck**: Per-target volume override check — prevent unrelated targets from blocking
- **Build**: Guard RNNoise x86 sources for ARM compatibility — fix Universal macOS build
- **Build**: Conditional VST2 target in pre-release test — handle missing VST2 SDK
- **Build**: Remove stale DeviceSelector.cpp/h files
- **Audio**: Catch plugin processBlock exceptions — prevent app crash from third-party VST bugs
- **Audio**: Add 48kHz warning when Auto button clicked at non-48kHz sample rate
- **MIDI**: Overwrite duplicate CC bindings instead of creating duplicates
- **Audio**: Notify user when monitor sample rate mismatches main device
- **Audio**: Reset chainCrashed_ flag on device restart — user can recover after removing crashing plugin
- **Audio**: Revert MMCSS registration in audioDeviceStopped — prevent handle leak on device restart
- **Audio**: Protect audit log desiredDevice_ reads with SpinLock
- **Preset**: Fix onResetSettings loadingSlot_ timing — let loadFromFile manage the guard internally
- **Settings**: Clear partialLoad_ on successful self-heal in loadFromFile
- **State**: masterBypassed requires at least one loaded plugin — unloaded slots no longer trigger false bypass
- **Audio**: Windows SEH crash guard (__try/__except) for VST processBlock — catches access violations that try/catch misses
- **Audio**: chainCrashed_ now resets on chain modification (plugin add/remove), not on every device restart
- **Audio**: setInputDevice clears outputAutoMuted_ — prevents permanently stuck muted output after input device change
- **Audio**: mmcssTaskHandle_ is now std::atomic<HANDLE> — prevents data race between RT and device threads on ARM
- **Audio**: Guard SharedMemWriter::shutdown() against double call in AudioEngine::shutdown()
- **Settings**: Add null guard on getDynamicObject() in ControlMapping::load() — prevent crash on corrupt config
- **Audio**: Guard audioDeviceAboutToStart against BS=0 or SR=0 — prevent VST prepareToPlay with invalid params
- **Audio**: Move crash notification from RT thread to 30Hz message-thread timer — eliminate heap alloc in crash handler
- **Action**: Add loadingSlot_ guard to AutoProcessorsAdd fallback path — prevent intermediate state auto-save
- **File I/O**: Check atomicWriteFile return values at 4 sites — log warning on write failure instead of silent data loss
- **Security**: HTTP server enforces 64-handler connection limit — prevents DoS via connection flooding
- **Security**: WebSocket 32-client limit with atomic check+increment under clientsMutex_ — fixes TOCTOU race
- **AGC**: Internal LUFS offset increased from -4dB to -6dB — output level closer to commercial levelers

---

## [4.0.0] — Cross-Platform Release

> **v3에서 아키텍처 리팩토링 + 크로스플랫폼 확장 + 내장 프로세서 + 외부 제어 강화.**
> MainComponent를 7개 focused module로 분할, Platform/ 추상화 레이어 도입, 294+ 테스트.
>
> **Architecture refactoring + cross-platform + built-in processors + enhanced external control.**
> MainComponent split into 7 focused modules, Platform/ abstraction layer, 294+ tests.

### Added — 새 기능

- **Cross-platform support** — macOS (beta), Linux (experimental) alongside Windows (stable) / 크로스 플랫폼: macOS(베타), Linux(실험적)
- **Platform abstraction layer** (`Platform/`) — PlatformAudio, AutoStart, ProcessPriority, MultiInstanceLock with per-OS implementations / 플랫폼 추상화 레이어
- **Built-in Processors (내장 프로세서)** — VST 없이 기본 마이크 처리 제공:
  - **Filter** — HPF (60Hz ON) + LPF (16kHz OFF), 프리셋 + Custom 슬라이더 / High-pass + Low-pass filter
  - **Noise Removal** — RNNoise AI 노이즈 제거, 3단계 강도 (Light/Standard/Aggressive), 48kHz 전용, VAD 게이팅 / AI noise suppression with VAD gating
  - **Auto Gain** — LUFS 기반 자동 볼륨 레벨러, WebRTC 듀얼 envelope 패턴 / LUFS-based AGC with WebRTC dual-envelope
- **[Auto] 프리셋 슬롯** — A-E와 별도인 특수 슬롯 (인덱스 5). 원클릭 Filter+NR+AGC 기본 체인 / Special preset slot for one-click built-in processor chain
- **Safety Limiter** — VST 체인 후 모든 출력 경로 전에 적용되는 피드포워드 리미터 (0.1ms attack, 50ms release, -0.3dBFS) / Feed-forward limiter after VST chain
- **Stream Deck 10 액션** — 기존 7개 + Performance Monitor, Plugin Parameter (SD+), Preset Bar (SD+) / 10 actions (was 7)
- **19 통합 액션** — XRunReset, SafetyLimiterToggle, SetSafetyLimiterCeiling, AutoProcessorsAdd 추가 / 19 actions (was 15)
- **IPC consumer_active 감지** — Receiver VST 다중 연결 시 경고 표시 / SPSC violation warning when multiple Receivers connect
- **DPC Latency 대책** — main MMCSS "Pro Audio" AVRT_PRIORITY_CRITICAL, IPC SetEvent 최적화, 콜백 오버런 감지 / MMCSS registration, IPC optimization, callback overrun detection
- **SHA-256 체크섬 검증** — 자동 업데이터 다운로드 무결성 확인 (`checksums.sha256`) / Auto-updater integrity check
- **48kHz NotificationBar 경고** — Auto/NR 추가 시 비-48kHz 샘플레이트 경고 / Warning when NR added at non-48kHz
- **ActionHandler** — 중앙 액션 라우팅, MainComponent에서 추출 / Centralized action routing
- **SettingsAutosaver** — dirty-flag + 1초 디바운스 자동 저장 / Auto-save with debounce
- **StatusUpdater** — 30Hz UI 상태 갱신, MainComponent에서 추출 / Periodic status updates
- **PresetSlotBar** — 프리셋 슬롯 A-E 버튼, 우클릭 컨텍스트 메뉴 / Preset slot buttons with context menu
- **UpdateChecker** — GitHub API 업데이트 체크 + 다이얼로그 / Update check + dialog
- **HotkeyTab / MidiTab / StreamDeckTab** — Controls 서브탭 분리 / Split into separate files
- **ActionResult** 패턴 — ok/fail 구조화 반환값 / Structured error handling
- **HTTP CORS preflight** — 브라우저 클라이언트용 OPTIONS 핸들러 / Browser client support
- **CONTRIBUTING.md / SECURITY.md** — 기여 가이드 + 보안 취약점 보고 절차 / Contributor and security guidelines
- **294+ 테스트** — NR, AGC, VSTChain, DeviceState, PresetManager, Safety Limiter 등 / Comprehensive test suite

### Fixed — 버그 수정

- **AGC freeze gate** — 무음 구간에서 게인을 0dB로 리셋하던 버그 → 현재 게인 유지 (hold) / Freeze now holds current gain instead of resetting to unity
- **AGC 오버슈트** — 1.5s LUFS 윈도우 + IIR envelope 이중 지연 → WebRTC 듀얼 envelope + direct gain으로 해결 / Dual-envelope resolves overshoot from double-smoothing
- **Mono 합산 +3dB** — L+R 합산 시 나눗셈 누락 → numInputChannels로 평균 / Fixed mono summing to average instead of raw sum
- **MIDI Continuous 게인** — InputGainAdjust에 0-1.0 delta 적용되던 버그 → SetVolume으로 절대 게인 설정 / Continuous CC now maps to absolute gain via SetVolume
- **HTTP gain 범위** — `/api/gain/:delta` 범위 검증 추가 (-2.0~2.0) / Added range validation
- **outputFifoWrite/Read 오버플로** — BuiltinNoiseRemoval의 `int` → `uint32_t` (12시간 후 정의되지 않은 동작 방지) / Prevent undefined behavior after ~12h
- **quickStateHash 누락** — chainPDCMs 필드 미포함 → 해당 변경이 브로드캐스트 안 되던 문제 / Added missing field to state hash
- **Panic mute 모든 액션 차단** — 패닉 뮤트 중 바이패스, 볼륨, 프리셋 등 모든 액션 차단 / All actions blocked during panic mute
- **Panic mute 녹음 중지** — 패닉 뮤트 시 녹음 자동 중지 (해제 시 재시작 안 함) / Recording stops on panic engage
- **HTTP gain delta 스케일링** — `*0.1f` 보상용 `*10.0f` 스케일링 문서화 / Documented gain scaling convention

### Changed — 변경사항

- **AGC 아키텍처** — IIR envelope → WebRTC 듀얼 envelope (fast 10ms/200ms + slow 0.4s LUFS) + direct gain / Architecture rewrite
- **AGC 기본값** — hiCorr 0.75→0.90, maxGain 24→22dB, LUFS 1.5s→0.4s, release 700→100ms, -4dB 타겟 오프셋 / Updated defaults
- **CI/CD 릴리스 에셋** — `win64.zip` → `Windows.zip`, `linux-x64.tar.gz` → `Linux.tar.gz` (업데이터 플랫폼 태그 일치) / Asset names match updater
- **CI checksums.sha256** — 릴리스 아티팩트 SHA-256 체크섬 자동 생성 / Auto-generated checksums
- **MainComponent** — ~1,835줄 → ~729줄 (7개 클래스 추출) / Reduced via extraction
- **기본 핫키** — 11개 (Ctrl+Shift+F6=Input Mute, Ctrl+Shift+1~3=Plugin 1-3 Bypass 등) / 11 default hotkeys
- **juce_cryptography** 모듈 추가 — SHA-256 검증용 / Added for checksum verification

---

## [3.10.3] — Final Stable Release

> **이 버전은 v3.10.x 라인의 최종 안정 릴리스입니다 (Windows 전용).**
> 이후 치명적 버그와 보안 패치만 적용됩니다. 새 기능과 크로스 플랫폼은 v4.0+을 참조하세요.
>
> **This is the final stable release of the v3.10.x line (Windows only).**
> Only critical bug fixes and security patches will be applied after this point.
> For new features and cross-platform support, see v4.0+.

### Fixed
- `outputPanelPtr_` 댕글링 포인터 위험 — `SafePointer<OutputPanel>`로 교체 / Dangling pointer risk — replaced with `SafePointer<OutputPanel>`
- 슬롯 이름 변경 다이얼로그 AlertWindow 이중 해제 — `enterModalState` 소유권 수정 / AlertWindow double-delete in slot rename dialog — fixed `enterModalState` ownership
- pre-release-test.sh 테스트 exe 경로 수정 + summary 렌더링 버그 수정 / Fixed test exe paths and summary rendering bug

### Changed
- README에 최종 안정 버전 안내 문구 추가 / Added final stable version notice to README
- CHANGELOG.md 생성 (전체 버전 히스토리) / Created CHANGELOG.md with full version history

---

## [3.10.2]

### Fixed
- ASIO device selection fallback and driver combo sync

## [3.10.1]

### Fixed
- VST bypass state, preset slot oscillation, and cache corruption

## [3.10.0]

### Added
- Multi-instance external control priority (Named Mutex coordination)
- Audio-only mode for secondary instances
- Driver type snapshot/restore (including Output None state)
- Per-direction device loss detection with "(Disconnected)" UI
- Quit button in Settings tab

### Fixed
- Output None bug when switching WASAPI to ASIO
- PluginChainEditor delete failure (name mismatch)
- LevelMeter smoother for visual consistency

## [3.9.12]

### Fixed
- ASIO startup buffer size bounce (wrong device selection)
- pushNotification MPSC race condition
- MonitorOutput alive_ lifetime guard
- AudioRingBuffer reset ordering
- StateBroadcaster slotNames hash

## [3.9.11]

### Fixed
- Output device switching fallback false positive
- Input channel loss when changing WASAPI output device

## [3.9.10]

### Fixed
- ASIO buffer size persistence (desiredBufferSize_ preserves user request)

## [3.9.9]

### Added
- Slot naming (right-click Rename, display as `A|Name`)
- Individual slot export/import (.dppreset)
- StateBroadcaster slot_names array

## [3.9.8]

### Added
- Device fallback protection (intentionalChange_ flag)
- Hotkey drag-and-drop reorder
- MIDI HTTP API test endpoints
- MIDI Learn / key recording cancel buttons

## [3.9.7]

### Added
- Instant preset switching (keep-old-until-ready)
- Settings scope separation (Save/Load vs Full Backup)
- Full Backup/Restore (.dpfullbackup)

## [3.9.6]

### Added
- Device auto-reconnection (dual mechanism: ChangeListener + timer polling)
- Monitor device reconnection
- Device combo click-to-refresh
- StateBroadcaster device_lost/monitor_lost

## [3.9.5]

### Added
- WASAPI Exclusive Mode (5th driver type)
- Audio optimizations (timeBeginPeriod, ScopedNoDenormals, RMS decimation)
- XRun monitoring (rolling 60s window)

## [3.9.4]

### Fixed
- Modal dialog fixes
- HTTP API input gain range
- Constructor SafePointer patterns

## [3.9.3]

### Fixed
- 25 bug fixes: thread safety, lifetime guards, server fixes, RT-safety

## [3.9.2]

### Added
- Categorized logging ([AUDIO], [VST], [PRESET], etc.)
- LogPanel batch flush optimization

### Fixed
- VSTChain lock-ordering hazard with DirectPipeLogger

## [3.9.0]

### Added
- Buffer display in status bar
- Sample rate propagation (main SR applies globally)
- Monitor SR mismatch detection
- Receiver VST SR warning

## [3.8.0]

### Added
- Auto-updater UI (download + auto-restart on Windows)
- CJK font fix (platform-specific font selection)

## [3.7.0]

### Fixed
- Plugin scanner crash (moreThanOneInstanceAllowed)

## [3.6.0]

### Added
- IPC Toggle action (Ctrl+Shift+I)
- Receiver VST buffer size configuration (5 presets)
- Panic mute lockout (all controls locked during panic)

## [3.5.0]

### Added
- NotificationBar (non-intrusive, color-coded, auto-fade)
- LogPanel (Settings tab with log viewer + maintenance tools)

### Fixed
- 4 callAsync lifetime guard fixes

## [3.4.0]

### Added
- System tray tooltip (current state on hover)
- Plugin scanner search/sort
- Audio recording (WAV, lock-free)
- Settings save/load (.dpbackup)
- MIDI plugin parameter mapping
- In-app auto-updater (version check)
