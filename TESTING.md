# DirectPipe 테스트 가이드

> [4.5.7 로컬 검증 / Local checks](docs/RELEASE_4_5_7.md) · [4.5.6 공개판 / Published](docs/RELEASE_4_5_6.md) · [4.5.5 공개판 / Published](docs/RELEASE_4_5_5.md) · [4.5.4 검증 / Release checks](docs/RELEASE_4_5_4.md) · [4.5.2 공개판 검증 / Published release](docs/RELEASE_4_5_2.md) · [4.4.0 다중 Receiver 검증 / Earlier Receiver checks](docs/MULTI_RECEIVER_4_4_0.md)
>
> 자동 검사 결과와 실제 OBS·DAW, 오디오 장치, 청취 및 대화형 UAC 검증은 따로 기록합니다. / Record OBS and DAW sessions, physical device checks, listening and interactive UAC separately from automated results.

## 릴리스 전 체크리스트 / Pre-Release Checklist

릴리스 전에 아래 3단계를 순서대로 실행합니다.
Run the following 3 steps in order before each release.

### Step 1: 자동 릴리즈 게이트 / Automated release gates

```bash
# 1) Version/release metadata, UTF-8, and patch hygiene
bash tools/pre-release-test.sh --version-only
python tools/check_release_consistency.py
python tools/check_text_integrity.py --repo-root .
git diff --check
(cd com.directpipe.directpipe.sdPlugin && npm audit && npm audit --omit=dev)

# 2) Build and run non-API suites with this build-directory candidate stopped.
bash tools/pre-release-test.sh --skip-api
ctest --test-dir build --build-config Release --output-on-failure

# 3) Check the API client/parser without contacting a DirectPipe instance.
node --test tools/test_api_parser.test.js
```

Windows의 정확한 후보 API 게이트는 빌드 후 별도 PowerShell 단계로 실행합니다.
격리된 CI 실행과 동일하게 새 포터블 설정을 만들고, 자신이 시작한 프로세스의
HTTP/WebSocket PID와 버전을 확인한 뒤 그 프로세스만 종료합니다.
/ After the build, run the exact Windows candidate API gate in a separate PowerShell step:

```powershell
./tools/test_windows_candidate_api.ps1 `
  -Candidate build/host/DirectPipe_artefacts/Release/DirectPipe.exe
```

8765/8766 포트가 이미 사용 중이거나 후보 폴더에 설정이 있으면 이 helper는
검사를 거부합니다. 다른 설치본을 대신 검사하거나 기존 앱을 자동 종료하지
않습니다. 필수 플러그인·슬롯·설정·녹음 폴더가 누락되면 검사에 실패합니다.
녹음 요청의 HTTP 202는 접수만 의미합니다. `audio_running=true`이면 녹음 시작,
시간 증가, 새 WAV 생성과 녹음 중지를 확인합니다. `audio_running=false`이면
녹음이 꺼진 채 시간이 그대로이고 새 WAV가 생기지 않아야 합니다. 이때만 실제
녹음 샘플 진행 검사를 건너뜁니다. 오디오 상태가 불분명하거나 검사 도중 바뀌면
실패합니다. CI의 TEMP 정렬 도우미는 Windows Actions 전용입니다.

수행 항목:
- App/Receiver/Stream Deck/package-lock/current release docs/versioned release body version consistency
- UTF-8 text integrity and `git diff --check`
- Stream Deck full and production-only dependency audit (0 vulnerabilities required)
- Exact-candidate API integration tests (`tools/test_api.js`, HTTP 8766 / WebSocket 8765)
- Release build
- Google Test unit tests (core + host + actual Receiver processor + focused endpoint watcher)
- Full CTest registration/integration pass
- Stream Deck test, build, and package validation
- Git status check

Receiver processor 테스트는 Step 2의 `directpipe-receiver-tests` target으로 빌드하고
Step 4b에서 실행해 `receiver-test-results.json`을 생성합니다. 독립 DLL/OBS 엔진
harness 결과는 별도 검증 기록입니다. / The script builds the Receiver processor
test target in Step 2 and runs it in Step 4b; standalone DLL/OBS-engine harness
results are recorded separately.

옵션: `--skip-build`, `--skip-api`, `--api-only`, `--version-only`

> `bash tools/pre-release-test.sh`를 인자 없이 실행하면 Windows에서 실행 중인 candidate와 EXE relink가 충돌할 수 있습니다. 먼저 후보를 빌드한 뒤 위 격리 API helper를 사용합니다. 기존 후보를 직접 실행한 수동 검사는 `--api-only`로 분리하고, 그 후보를 종료한 뒤 다시 빌드합니다.
>
> Build before using the isolated Windows API helper. For manual API-only runs, close that candidate before rebuilding; a one-shot invocation can conflict with relinking a running executable.

### Step 2: GUI 대시보드 + AI 코드 리뷰

**GUI 대시보드** — 브라우저에서 `tools/pre-release-dashboard.html` 열기:
- API 자동 테스트와 수동 체크리스트를 실행/기록 (개수는 대시보드 버전 및 테스트 스크립트 업데이트에 따라 달라질 수 있음) / Run and track API auto tests + manual checklist (counts may change with dashboard/script updates)
- 현재 기준 개수는 대시보드 상단/섹션별 카운터를 우선 확인 / For current counts, trust dashboard counters first
- 결과 JSON 내보내기 (Export Report → Claude에 전달 가능)
- localStorage에 체크 상태 저장

**AI 코드 리뷰** — Claude Code에서:

> "pre-release review"

9개 버그 카테고리별 구조화 분석:
1. Thread safety & lifetime
2. Audio device state & fallback
3. RT audio callback safety
4. Lock ordering & deadlock
5. State persistence
6. Plugin chain async loading
7. UI modal dialog safety
8. Server protocol correctness
9. Stream Deck & version sync

### Step 3: 릴리스 판정

| 결과 | 판정 |
|------|------|
| 필수 자동·artifact 게이트 PASS + 중요 결함 해결 + 실제 수동 검증 범위/한계 기록 + 공개 승인 / Required automated/artifact gates pass, important findings resolved, actual manual evidence/limits recorded, publication authorized | 최종 draft 검사 후 공개 가능 / Eligible for publication after final draft checks |
| Step 1 FAIL (버전 불일치) | 버전 수정 후 재실행 |
| Dashboard auto FAIL | 해당 API 확인 후 수정 |
| AI Critical > 0 | 코드 수정 후 재실행 |

Unchecked manual items remain unverified. A source review, software fixture pass,
or release authorization does not mark device, listening, OBS frontend, UAC,
long-run or signing/notarization checks complete. Exact-source platform CI,
final-file identity/checksums and exact-hash scan evidence are separate release
gates; keep the release as draft until they pass. See [current evidence](docs/RELEASE_4_5_7.md).

---

## 4.5.7 regression checks / 회귀 검증

- Run `LiveTrackRNNoiseTest.*` and `BuiltinNoiseRemoval*`. Compare V1 voice probabilities and processed output with the [V1 reference](thirdparty/livetrack-rnnoise/README.md). Check 1,440 samples at 48 kHz and 1,448 at 44.1 kHz.
- Load an existing `builtin_noise_removal` preset with bypass and a custom threshold. Check the chain order and bypass, then enable the slot and confirm the model, threshold and delay. Verify that **Credits** works offline. Check **Auto** and manual insertion separately.
- In a temporary directory, run `tools/cmake/EmbedLiveTrackRNNoise.cmake` with missing and altered inputs. Each run must fail before emitting data. Check each packaged host for the complete pinned weights and acknowledgements.

Use disposable portable profiles. Keep the original DirectPipe instance, live
audio paths and system shortcuts separate. Record the binary identity and OS.

- Check the Windows sample-format predicate for plain IEEE float, extensible float and integer PCM. With the same USB device and a muted route, compare channel 1 and a full input pair against a simultaneous reference. Record levels, channel mask and sample rate.
- Check a clean first run, a valid fallback and a missing or invalid setup. A healthy launch must not show Recovery. For a protected launch, preview a slot and quit. Compare the original settings, last working setup, slot A and both slot backups byte for byte. Block copying and check that saving stays paused. Retry a full restore, then restart and verify input and output mute, monitor and IPC off, no active slot and no repeated prompt.
- Run `GlobalHotkeyTest.*` and `ControlMappingTest.*`. In an isolated Windows controls window, use **+ Add Shortcut** for a combination and a single key. Check the latter needs **Use key**. Change a key with **Set**, cancel with Esc, try a duplicate and a locked file, then restart and trigger both actions. Check that edits never toggle a live action. Check **Audio Only** shows read-only rows and a restore refreshes the list.
- The cross-thread benchmark records 5,000 ordered, complete blocks. A full ring retries the same block and includes the wait. A missing or partial read fails before computing latency. Keep the existing local and CI thresholds.

## 4.5.6 regression checks / 회귀 검증

Use a new portable test folder and disposable backups. Keep the regular
installation, saved slots and external controls separate. Windows startup
tests launch an audio-free probe below the desktop user's temporary directory.

- During plugin preparation, toggle panic, attempt bypass and request exit. Check silence on every path, one recorder stop and a coherent previous or committed snapshot. Confirm a manually muted OUT stays muted.
- Interrupt a restore after pressing panic and input mute. Verify both on restart, together with the old gain and slot. Force a control or slot write failure during an import that requests panic. Verify the original latch, OUT state and controls.
- Try Load Settings with a version-only file and a version-only audio section paired with valid control mappings. Both must fail before changing controls. A control-only backup and valid positive-version data without a platform field must work.
- With a missing plug-in array, check the fallback chain. Try invalid slot files, a full backup with an unknown key, an empty backup and an A-only merge. Check old copies after failures and the scope listed in the restore dialog.
- Restart with input muted. Test REC with a disconnected device, no frames and actual silent frames. Only the last of these should become a playable take.
- Start Learn, pause callbacks and press Finish. Save immediately and compare the learned state after audio resumes. Test a silent or interrupted replacement.
- Replay metadata and format changes during a simulated Windows reopen. Confirm one real change after the suppression window and bounded retries when reads fail.
- Verify fresh state, silence and single fader steps. Run the Stream Deck tests with Node.js 24. Drop the connection before a press and verify no command reappears at the new endpoint. Turn the volume encoder twice and reset a parameter before the first state. Check for rejected gestures, then verify that the first fresh volume step uses the host value.
- Check Windows host and paired updates with ready, missing and stale acknowledgements. Inspect retained files on failure and the cleanup warning for a locked ZIP.

## 4.5.4 안정화 회귀 검사 / Stabilization regressions

Windows Release 빌드 후 다음 명령으로 관련 검사를 골라 실행합니다. 전체 검사 결과를 기록할 때는 건너뛴 항목과 재검사를 구분합니다.

After building the Windows Release targets, run the focused checks below. Report skipped tests separately, including any later reruns.

```powershell
ctest --test-dir build -C Release --output-on-failure --no-tests=error -R 'DeviceRoutingTest|AudioEngineTest.InputSwitch|AudioSettingsTest|MonitorOutputTest|FullPluginScan|DpwimInstallerTest|PresetManager(Portable)?Test|LegacyReceiverPresetTest|VSTChainTest.(BothRemoveButtons|DelayedRemoval)|AudioRecorderTest|ReceiverProcessorTest|ReceiverFanOutTest|ActionDispatcherTest.ConcurrentDispatch|PlatformTest.MultiInstance'
```

- **Audio** — 1채널 마이크에서 다채널 인터페이스로 전환하고, 출력 재연결 중 입력 채널 유지와 모니터 재시작을 확인합니다. / Test native mono to multichannel switching, microphone selection during output recovery and monitor restarts.
- **VST** — 31개와 32개 모듈에서 스캐너 수, 충돌 후 재개, 취소, 폴더 연결 해제와 삭제를 확인합니다. / Check the worker threshold, crash recovery, cancellation, disconnected folders and intentional removal.
- **Presets** — 이동한 클래스가 하나일 때 복원하고, 중복이면 현재 체인과 원본 파일을 보존하는지 확인합니다. / Restore a unique relocated class and preserve both the live chain and saved preset on ambiguity.
- **Legacy presets** — 스캔 목록에서 빠진 원래 DLL과 VST3 번들로 복원하고, 파일이 없거나 차단됐거나 클래스가 일치하지 않으면 복원을 중단하는지 확인합니다. / Restore the original unindexed DLL or VST3 bundle. Reject missing files, blocked modules and class mismatches.
- **Removal** — 행의 X와 하단 Remove에서 확인을 보류한 뒤 같은 이름의 항목을 재정렬하거나 그래프를 교체합니다. / Defer confirmation on both removal buttons, reorder identical names and replace the graph with one reusing the previous node ID.
- **WAV** — 출력 스트림의 쓰기·헤더·동기화 실패를 주입합니다. / Inject write, header and flush failures. Keep physical disk exhaustion separate.
- **Receiver** — 누락·손상 상태와 연결별 진단을 검사합니다. 4.5.2에서 저장한 VST2·VST3 상태는 [4.5.4 Windows 패키지로 별도 복원](docs/RELEASE_4_5_4.md)했습니다. / The tests cover partial and corrupt state and per-connection counters. The [packaged 4.5.4 Windows Receiver](docs/RELEASE_4_5_4.md) also restored ten 4.5.2 states in each format.

## NoiseRemover (DSP) in 4.5.5 and Receiver defaults

Reproduce the standalone production-core checks without JUCE or proprietary SDKs
using the [native DSP build commands](docs/BUILDING.md#native-dsp-core-and-host-integration-452).
The JUCE host suite covers `BuiltinNoiseRemovalDSPTest`, `DspNoiseSpectrumViewTest`
and graph/preset integration. The separate Receiver suite covers fresh defaults and
saved-choice restoration. See [4.5.5 local results](docs/RELEASE_4_5_5.md).
To inspect the editor, run the host tests with
`--gtest_filter=BuiltinNoiseRemovalDSPTest.EditorControlsSelectModesAndShowExactLatency`.
Set `DIRECTPIPE_DSP_EVIDENCE_DIR` to an absolute output directory for PNGs and
`DIRECTPIPE_DSP_DESKTOP=1` to show the JUCE test window with generated audio.
The desktop audition check needs the window in the foreground. Use a separate
test desktop if another program has focus.

Manual follow-up checklist (unchecked until explicitly observed):

- [ ] Manually add **Built-in → NoiseRemover (DSP)**. Check that Simple opens
  in Auto. AUTO creation/reset and `auto_processors_add` still add only Filter,
  RNNoise and Auto Gain.
- [ ] Select **Learn → Start Learning** with only background noise. Check that
  elapsed audio time continues past two seconds. Expand and collapse without
  interrupting capture. Select **Finish Learning** when ready. In Advanced,
  orange freezes while blue continues moving.
- [ ] Begin **Relearn**, then switch to Auto or close the window. Returning to
  Learn should restore the last completed capture. Also try immediately finishing
  and capturing digital silence. Neither should replace a working result.
- [ ] Check the reduction meter, sensitivity, band limits, Auto tracking speed,
  voice and transient protection. Off air, hold the left mouse button on
  **Noise Only** and verify normal output returns on release, collapse or close.
  Check that Enter and right-click leave audio unchanged. Audition affects live outputs.
- [ ] Save and load a slot or preset with the mode, controls and finished capture.
  An incompatible sample rate requires learning again. Check old DSP presets,
  RNNoise and ordinary VST states too.
- [ ] At 48 kHz both modes show 256 samples / 5.333 ms, including Learn required,
  capture and 0 dB. Other native rates follow the DSP guide, with graph PDC included.
- [ ] L/Mono and R show their own input/noise/mask data; purple is applied reduction,
  not removed audio. Bin resolution/unresolved low frequencies are labelled and
  stopped-callback curves disappear after 750 ms.
- [ ] A new Receiver selects Medium (1024); projects saved with each of the five
  choices reopen with the saved choice, without migration to Medium.
- [ ] Assess weak/sustained voice, singing, transients, CPU deadline behavior and
  long-session monitoring on actual intended devices; record the setup and limits.

Neither this checklist nor the software plot screenshots prove those manual items.

---

## Native routing and backup diagnostics

4.5.0의 개별 입력·기존 Mono fold-down·설정 호환성은 fake-device/graph 회귀
검사로 구분합니다. Windows mic-level hold 테스트도 가짜 endpoint를 사용하며
실제 마이크 레벨을 변경하지 않습니다. 현재 결과와 한계는
[4.5.0 검증 기록](docs/RELEASE_4_5_0.md)을 기준으로 확인합니다.

The host tests enable VST2 hosting when the optional SDK is available, matching
the app. Set `DIRECTPIPE_TEST_GFORM_VST2` to an isolated official GForm DLL, then
run `directpipe-host-tests.exe --gtest_filter=VSTChainTest.GFormVst2KeepsBothOutputChannels`.
It records JUCE main/total bus counts and renders dual-mono input at 48 kHz,
checking finite, nonzero, matching L/R output. Without the SDK or environment
variable this one test skips. The remaining routing probes are self-contained.
This software harness does not open an audio device or prove WASAPI/VB-Cable,
listening or the reporter's exact binary/settings. Plug-in binaries are not
bundled or redistributed. Existing presets and control suites must still pass.

The native `SettingsExporterTest.*` suite separately covers settings/full-backup
failure diagnostics, preserved legacy acceptance, safe log messages, rollback
failure reporting and async diagnostic precedence. It runs without importing an
owner backup or opening a native file chooser. Dialog interaction/read failures
require a separate manual check; do not treat fixture results as that evidence.

## 자동 테스트 (tools/test_api.js)

### 요구사항
- Node.js 24로 Stream Deck 플러그인 빌드 및 테스트 / Build and test the Stream Deck plugin with Node.js 24
- 릴리스 게이트는 위 Windows 격리 helper 사용 / Use the isolated helper above for the release gate
- 직접 실행하는 수동 검사만 별도의 테스트용 DirectPipe 후보가 실행 중이어야 함 (HTTP 8766, WebSocket 8765)

### 실행
```bash
# Manual mode only: use a test candidate whose state may be changed/restored.
node tools/test_api.js
```

### 동작 방식
1. 시작 시 현재 상태(볼륨, 슬롯, 뮤트, IPC, 바이패스 등) 스냅샷 저장
2. 33개 섹션의 현재 체크 항목을 순차 실행합니다. 실제 개수·필수 fixture 검사·SKIP 사유는 `tools/test_api.js` 실행 로그가 기준입니다.
3. 테스트 완료 또는 에러 시 자동으로 원래 상태 복원 (`try/finally`)

### 테스트 섹션 (33개, 이전 체크 수 스냅샷 / historical count snapshot)
| # | 섹션 | 체크 수 |
|---|------|---------|
| 1 | Volume Control | 9 |
| 2 | Input Gain Adjust | 3 |
| 3 | Global Mute Toggle | 3 |
| 4 | Input Mute Toggle | 2 |
| 5 | Panic Mute Lockout | 8 |
| 6 | Slot Switching | 8 |
| 7 | IPC Toggle | 2 |
| 8 | Master Bypass | 2 |
| 9 | Plugin Bypass | 4 |
| 10 | Recording | 3 |
| 11 | API Error Handling | 9 |
| 12 | Auto-Save | 1 |
| 13 | Device State | 4 |
| 14 | State JSON Completeness | 1 |
| 15 | WebSocket Connection | 2 |
| 16 | Panic State Restore | 3 |
| 17 | Slot Data Integrity | 4 |
| 18 | Preset File Integrity | 2 |
| 19 | Monitor Toggle | 2 |
| 20 | API Info & CORS | 3 |
| 21 | Preset Load | 3 |
| 22 | State Field Types | 10 |
| 23 | Plugin Slot Info | 3 |
| 24 | Multiple Plugin Bypass | 2 |
| 25 | Gain Adjust Clamp | 2 |
| 26 | Recording File | 2 |
| 27 | Slot Switch Timing | 2 |
| 28 | WebSocket Dead Client | 1 |
| 29 | Concurrent API Requests | 2 |
| 30 | API Edge Cases | 6 |
| 31 | Settings File | 1 |
| 32 | Volume Precision | 2 |
| 33 | Panic During Operations | 3 |

> 위 숫자는 과거 실행 기록입니다. 현재 빌드의 총합은 해당 실행 로그에서 확인하세요. [4.5.4 검사](docs/RELEASE_4_5_4.md)와 [4.5.2 공개판 검증](docs/RELEASE_4_5_2.md)은 서로 다른 빌드의 기록입니다.
>
> Counts above are historical, not the current release gate total. Isolated mode fails missing required coverage; only explicitly unavailable audio sample progression can skip.

### 주의사항
- 플러그인이 로드된 상태(슬롯 A에 플러그인 있음)에서 실행해야 모든 항목이 PASS
- 직접 실행하는 수동 모드에서는 플러그인 없는 선택적 검사가 SKIP될 수 있으나, 격리 릴리스 fixture의 필수 항목 누락은 실패입니다.
- 앱 시작 직후에는 초기화 시간 필요 — 5초 이상 대기 후 실행
- Ctrl+C로 중단하면 상태 복원 안 됨 — 수동 복원 필요

---

## 수동 테스트 (자동화 불가 항목)

자동 테스트로 커버할 수 없는 GUI, 하드웨어, 외부 연동 항목.

### 앱 시작/종료/트레이
1. DirectPipe.exe 실행 → 정상 시작, 시스템 트레이 아이콘 표시
2. 트레이 아이콘 더블클릭/좌클릭 → 창 복원
3. 창 닫기(X 버튼) → 트레이로 최소화(종료 아님)
4. 트레이 우클릭 → Show/Quit/자동 시작 토글 메뉴 표시
5. Quit 클릭 → 완전 종료
6. 앱 종료 후 재시작 → 마지막 설정(슬롯, 볼륨, 장치 등) 정상 복원
7. 앱 두 번 실행 시도 → 두번째 인스턴스가 첫번째를 포커스하고 종료
8. 자동 시작 토글 → 플랫폼별 반영 확인 (Windows: 레지스트리, macOS: LaunchAgent, Linux: XDG autostart)
9. 트레이 툴팁 마우스 올리기 → 현재 프리셋/플러그인/볼륨 정보 표시

### 오디오 장치
10. Audio 탭에서 드라이버 타입 변경 (Windows Audio → Low Latency → Exclusive → ASIO) → 각각 정상 전환
11. 입력 장치 변경 → 마이크 입력 정상 캡처
12. 출력 장치 변경 → 오디오 정상 출력
13. Sample Rate 변경 (44100/48000/96000) → 정상 전환, 상태바 반영
14. Buffer Size 변경 → 정상 전환, 레이턴시 표시 업데이트
15. 입력/출력 콤보박스 클릭 → 장치 목록 새로고침(click-to-refresh) 확인
16. ASIO 드라이버 선택 시 → 채널 라우팅 옵션 표시, 정상 동작
17. 존재하지 않는 버퍼 사이즈 요청 → 가장 가까운 사이즈로 자동 폴백 + NotificationBar 알림

### 장치 자동 재연결
18. 오디오 장치 사용 중 USB 분리 → NotificationBar에 주황 경고 표시
19. USB 재연결 → 원하는 장치 감지 시 자동 재연결 + 보라색 알림 표시 (다른 장치로 폴백하지 않음)
20. 재연결 후 SR/BS/채널 설정 보존 확인
21. 모니터 장치 분리 → 독립적으로 monitor_lost 감지
22. 모니터 장치 재연결 → 독립적으로 자동 재연결

### Windows 입력 endpoint 속성 복구 / Windows input endpoint property recovery

- [ ] 선택된 마이크에서 **Audio enhancements / 오디오 향상 기능**을 변경합니다. 시스템 효과 설정이 실제로 바뀌면 같은 장치가 다시 열리고 입력이 복구되는지 확인합니다. 다른 마이크로 전환되면 안 됩니다.
- [ ] **Audit Mode**에서 같은 값이 반복되거나 일반 속성만 바뀔 때 정상 스트림과 수동 음소거가 유지되는지 확인합니다. Focusrite USB 입력과 가상 케이블 출력 조합에서는 48 kHz, 480샘플로도 확인합니다.
- [ ] **Voice Clarity** 및 **Voice focus / 음성 포커스**를 각각 변경합니다. 속성 키와 복구 사유를 대조하고 실제 스트림 중단 시 같은 장치로 복구되는지 확인합니다.
- [ ] 선택된 마이크의 **Default format / 기본 형식**을 변경한 뒤 같은 endpoint recovery와 SR/BS 상태 갱신을 확인합니다.
- [ ] 마이크의 물리 mute 버튼을 켜거나 정상적인 무음을 유지해도 endpoint loss/reopen 또는 장치 전환이 발생하지 않는지 확인합니다.

> 이 항목은 실제 Windows 오디오 장치가 필요한 수동 검증입니다. 이번 릴리즈의 현재 로컬 자동 검증에서는 실행하지 않았으며, 실기기에서 직접 확인한 뒤에만 체크합니다.
>
> These checks require real Windows audio hardware. They were not executed by the current release's local automated run; mark them complete only after direct hardware verification.

### Windows 시작 복구 / Windows startup recovery

- [ ] 임시 포터블 폴더에서 시작 설정과 백업을 제외하고 슬롯 A의 원본, `.bak`, `.backup`을 조합별로 준비합니다. 두 번 실행하고 자동 저장과 정상 종료 뒤 슬롯 파일의 해시를 비교합니다. 파일이 하나라도 남아 있으면 `activeSlot`은 `-1`, 완전히 새로 만든 설정은 `0`이어야 합니다.
- [ ] 손상된 시작 파일로 실행한 뒤 **Load Preset**을 사용합니다. 플러그인이 없는 경로를 가리키는 프리셋은 원본을 보호해야 합니다. 정상 프리셋만 불러와지고 슬롯 미선택과 음소거가 유지되는지 확인합니다.
- [ ] Run `tests/test_windows_safe_mode.ps1 -Candidate <Release EXE>` on Windows with audio and with no audio device. Add `-ExpectOffline` on the device-free host. Verify a responsive window, a clean close, an unchanged original profile and an unchanged update receipt. A normal update still needs a prepared audio graph.
- [ ] In the isolated window, verify that **Update Receiver...** is disabled. In a normal launch the button remains available. No installation is needed for this check.

### VST 플러그인 스캐너
23. 플러그인 스캐너 열기 → 스캔 시작
24. 스캔 완료 후 VST2/VST3 플러그인 목록 표시
25. 검색창에 텍스트 입력 → 실시간 필터링 동작
26. 열 헤더(Name/Vendor/Format) 클릭 → 정렬 동작
27. 크래시하는 플러그인 → 블랙리스트 처리, 다음 스캔에서 스킵

### 플러그인 체인 에디터
28. 스캐너에서 플러그인 선택 → 체인에 추가 → 오디오 처리 반영
29. 플러그인 드래그로 순서 변경 → 처리 순서 변경 확인 (귀로)
30. 플러그인 삭제 버튼 → 체인에서 제거, 에디터 창도 닫힘
31. 플러그인 더블클릭/Edit → 네이티브 에디터 GUI 열기
32. 에디터 창 닫기 → 상태 정상 저장
33. 여러 플러그인 에디터 동시 열기 → 각각 독립 동작

### [Auto] 프리셋 슬롯
- [ ] [Auto] 클릭 → 3개 내장 프로세서 삽입 확인 (Filter + Noise Removal + Auto Gain) / Click [Auto] → verify 3 built-in processors inserted
- [ ] [Auto] 상태에서 각 프로세서 Edit 패널 열기 → 기본값 확인 / Open each processor's Edit panel in Auto state → verify defaults
- [ ] 44.1/96 kHz에서 [Auto] → 체인/편집창의 변환 처리 상태와 실제 억제 확인; 이전 48 kHz 전용 경고가 나오면 실패 / At 44.1/96 kHz verify converted processing and actual suppression, with no obsolete 48 kHz-only warning
- [ ] [Auto] 우클릭 → Reset to Defaults → 기본 체인 복원 확인 / Right-click [Auto] → Reset to Defaults → verify chain restored
- [ ] 다른 슬롯(A-E) 선택 → Auto 비활성화 확인 / Select slot A-E → verify Auto deactivated

### Safety Guard (legacy SafetyLimiter)
- [ ] Safety Guard ON/OFF 토글 → 반영 확인 / Toggle Safety Guard → verify state reflected
- [ ] Safety Guard Ceiling 변경 (-0.3 → -3.0) → 반영 확인 / Change ceiling → verify applied
- [ ] 클리핑 신호 입력 시 [LIM] 상태바 표시 확인 / Input clipping signal → verify [LIM] indicator in status bar

### 프리셋 슬롯 (Keep-Old-Until-Ready)
34. 슬롯 전환 중 마이크에 소리를 내면서 확인 → old chain 이펙트 유지되다가 new chain으로 전환
35. 무거운 플러그인(6개) 있는 슬롯 전환 → 이전 대비 끊김 감소 체감 확인
36. 슬롯 전환 후 플러그인 내부 상태(파라미터, 프리셋) 정확히 복원되는지 확인
37. 슬롯에 플러그인 추가/삭제 후 자동 저장 → 슬롯 파일 업데이트 확인
38. 플러그인 에디터 창 열린 상태에서 슬롯 전환 → 에디터 정상 닫힘 + 새 슬롯 로드

### 볼륨/뮤트 (UI)
39. 모니터 볼륨 슬라이더 드래그 → 실시간 반영
40. 입력 게인 슬라이더 드래그 → 실시간 반영
41. OUT 버튼 클릭 → Output Mute 토글 (초록→빨강)
42. MON 버튼 클릭 → Monitor Enable 토글
43. VST 버튼 클릭 → Master Bypass 토글
44. PANIC MUTE 클릭 → 전체 음소거, OUT/MON/VST 버튼 잠김(빨강)

### 모니터 출력
45. Output 탭에서 모니터 장치 선택 → 별도 WASAPI 출력 활성화
46. 모니터 활성 시 상태 표시: Active + 레이턴시 ms 표시
47. 메인 ASIO 출력 사용 중에도 모니터(WASAPI) 독립 동작 확인
48. 모니터 장치 SR이 메인과 다를 때 → SampleRateMismatch 상태 표시
49. 모니터 장치 없음 선택 → No device 상태, 레이턴시 0

### 레벨 미터
50. Stereo pair에서 IN 1만 들어오면 입력 L만, IN 2만 들어오면 입력 R만 반응. Mono 출력은 혼합 신호를 양쪽에 복제하며 입력 게인·뮤트도 검증
51. 출력 L/R 미터가 VST 체인·최종 보호 후의 처리 신호를 표시
52. Panic Mute 시 양쪽 입력/출력 미터가 0으로 복귀
53. 입력 게인은 입력 미터에 반영. 목적지별 볼륨·뮤트는 처리 탭의 출력 미터를 바꾸지 않음

### 녹음 (UI)
54. REC 버튼 클릭 → 녹음 시작, 타이머 카운트 표시
55. Play 버튼 → 마지막 녹음 파일 재생
56. Open Folder → 녹음 폴더 탐색기 열기
57. 녹음 중 장치 변경 → 녹음 자동 중지

### 단축키
58. Ctrl+Shift+1~3 → 해당 플러그인 바이패스 토글
59. Ctrl+Shift+F1~F5 → 슬롯 A~E 전환
60. Ctrl+Shift+M → Panic Mute 토글
61. Ctrl+Shift+F6 → Input Mute 토글
62. Ctrl+Shift+H → Monitor 토글
63. Controls > Hotkeys 탭에서 단축키 추가/변경(예: Output Mute 또는 IPC) → 반영 확인

### MIDI
64. MIDI 장치 연결 → Controls > MIDI 탭에서 인식
65. MIDI CC/Note 바인딩 추가 → 해당 컨트롤러로 조작 확인
66. MIDI Learn(플러그인 파라미터 매핑) → 3단계 팝업(플러그인→파라미터→CC) 동작
67. Continuous MIDI 바인딩 → 볼륨/파라미터 부드럽게 조절

### Stream Deck
68. DirectPipe 시작 → UDP discovery → Stream Deck 자동 연결
69. Bypass 액션 → 플러그인 바이패스 토글 + 피드백 표시
70. Volume 다이얼 → 모니터/입력 볼륨 조절 + LCD 피드백
71. Preset 액션 → 슬롯 전환 + 피드백 표시
72. Panic 액션 → PANIC MUTE 토글 + 피드백
73. Recording 액션 → 녹음 토글 + REC mm:ss 표시
74. Monitor/IPC 액션 → 각각 토글
75. Stream Deck 소프트웨어 종료 후 재시작 → 자동 재연결

### IPC / Receiver VST
76. IPC 토글 → 활성화 시 공유 메모리 출력 시작
77. OBS에서 Receiver VST 로드 → DirectPipe 오디오 수신
78. Receiver 버퍼 사이즈 변경(5단계) → 반영 확인
79. SR 불일치 시 Receiver에 경고 표시

#### 독립 수신 (4.4.0부터) / Independent reception since 4.4.0

- [ ] 현재 후보 본체와 Receiver를 사용하고 같은 샘플레이트로 두 OBS 소스 또는
  OBS/DAW에 동시에 연결합니다. 두 곳에서 같은 처리 음성을 정상 수신해야 합니다.
  / With both ends on the candidate version and matching sample rates, verify the same processed
  audio arrives at two OBS sources or OBS/DAW instances simultaneously.
- [ ] 한 Receiver만 뮤트·정지·재연결하고 다른 Receiver가 계속 수신하는지 확인합니다.
  오래 정지한 쪽을 재개했을 때 묵은 음성이 재생되지 않아야 합니다.
  / Verify local mute/stall/reconnect isolation and fresh audio after overflow.
- [ ] 8개 연결 후 9번째는 `Receiver limit`을 표시해야 합니다. 사용하지 않는
  Receiver 필터/플러그인을 제거(unload)하거나 해당 앱을 종료하면 대기 중인
  Receiver가 자동 재시도해 연결되는지 확인합니다. 편집 창만 닫아서는 해제되지 않습니다.
  / The ninth Receiver reports capacity; unload an unused instance or close its
  host app to release the slot. Closing the editor alone does not release it.
- [ ] 새 Receiver + 구형 본체는 `Connected (v1)`과 단일 수신 제한을 확인합니다.
  새 본체 + 구형 Receiver도 legacy 경로 하나를 유지해야 합니다.
  / Verify both compatibility directions; legacy remains single-reader.
- [ ] 본체 정지/재시작, VST 출력 OFF/ON, 각 버퍼 선택에서 복구와 장시간 청취를
  확인합니다. `Connecting...`은 producer 확인 대기일 수 있으며 callback 정지만으로
  슬롯을 강제 회수해서는 안 됩니다. / Check restart/output toggles/buffer choices
  and long-session audio; inactivity alone must never reclaim a live Receiver's slot.

#### Receiver 갱신 / Receiver upkeep (Windows)

- [ ] 4.3.0의 본체 전용 갱신 후 업데이트된 본체를 실행하고 **Settings > Update Receiver...**로
  별도 Receiver 갱신이 가능한지 확인합니다. / Verify the two-step migration from
  the 4.3.0 host-only updater to current Receiver maintenance.
- [ ] **Settings > Update Receiver...**에서 설치 경로·버전과 `Choose Folder...`
  검색 결과를 확인합니다. 현재/더 최신 설치본은 갱신 대상에서 제외합니다.
  / Verify discovered/custom-folder targets and preservation of current/newer copies.
- [ ] 사용 중인 OBS/DAW가 있으면 **Retry / Later** 안내를 확인하고 직접 종료한 뒤
  재시도합니다. 자동 강제 종료는 없어야 합니다. Receiver만 갱신할 때 본체는 유지합니다.
  / Verify manual app-close handling and that Receiver-only maintenance leaves the host running.
- [ ] 보호된 경로의 UAC 승인/취소, 실패 시 백업 복구, 정상 재시작 후 실제 로드 버전과
  저장 OBS 설정을 확인합니다. / Verify UAC, rollback, loaded version and saved settings.
- [ ] 긴 VST3 경로·기존 백업·bundle 리소스를 포함한 갱신과, 지원 길이를 넘는
  경로의 본체 종료 전 거부를 확인합니다. / Check long VST3 paths, existing backups,
  bundle resources and rejection of unsupported transaction paths before host exit.

온라인 갱신은 공개 릴리즈를 사용합니다. **4.3.0 업데이터로 처음 갱신하면 본체만
교체**되므로 업데이트된 본체 실행 후 **Settings > Update Receiver...**로 Receiver도 갱신해야
합니다. 실제 설치·청취·UAC 검증은 격리된 helper/OBS 엔진 검사와 별도입니다.
/ Online maintenance uses published releases. **Updating from 4.3.0 replaces only
the host**; launch the updated host and update the Receiver from Settings too. Isolated helper
and OBS-engine results do not mark installation, listening or UAC checks complete.

### 설정 내보내기/가져오기
80. Settings 탭 > Save Settings → .dpbackup 파일 생성
81. Settings 탭 > Load Settings → .dpbackup에서 복원, 모든 설정 반영

### 로그 / 유지보수
82. Settings 탭 → 실시간 로그 표시, 타임스탬프 포함
83. Export Log → .txt 파일 저장
84. Clear Log → 로그 패널 비움
85. Clear Plugin Cache → 스캔 캐시 삭제 + 확인 다이얼로그
86. Clear All Presets → 모든 슬롯 파일 삭제 + 확인 다이얼로그
87. Reset Settings → 설정 초기화 + 확인 다이얼로그

### NotificationBar
88. 오디오 장치 에러 → 빨강 알림 표시 후 3~8초 자동 페이드
89. 장치 재연결 → 보라색 알림 표시
90. 플러그인 로드 실패 → 주황 경고 알림

### UI 일반
91. 4개 탭(Audio/Output/Controls/Settings) 전환 → 각 패널 정상 표시
92. Controls 서브탭(Hotkeys/MIDI/Stream Deck) 전환 → 정상
93. 창 리사이즈 → 레이아웃 정상 유지
94. 한글/CJK 장치 이름 → □□□ 없이 정상 렌더링
95. 상태바: 활성 플러그인 추가/바이패스 시 보고 PDC만큼 총 추정 레이턴시가 증감하고 CPU(%), XRun 카운트도 표시
96. XRun 발생 시 빨간 표시, 0이면 기본 색상
97. 버전 라벨 "Created by LiveTrack" 하단 표시
98. 새 버전 존재 시 "NEW vX.Y.Z" 주황 표시 → 클릭 시 업데이트 다이얼로그

### Optional DPWIM installer and input meters

`DpwimInstallerTest.*` covers trusted-release selection, SHA-256 and safe ZIP
handling, cancellation, owner lifetime, atomic manifest publication, side-by-side
updates and no downgrade. An optional exact published ZIP fixture exercises real
identity/extraction without loading the plugin; tests use owned temporary roots.
The optional Windows tests read the following inputs. Supply the ZIP files by absolute path.

- `DIRECTPIPE_DPWIM_TEST_ARCHIVE` points to the published 0.3.4 Windows x64 VST3 ZIP with the pinned SHA-256.
- `DIRECTPIPE_DPWIM_TEST_ARCHIVE_035` supplies the 0.3.5 candidate alongside the 0.3.4 ZIP. The upgrade test simulates GitHub metadata and download responses, installs both archives in a temporary root, and checks that the old binary survives and a repeat check avoids a second download.
- `DIRECTPIPE_DPWIM_ONLINE_SMOKE=1` separately checks the public release endpoint. This can select a different version than the candidate.

0.3.4와 0.3.5 ZIP을 함께 사용하는 검사는 GitHub 응답을 모의합니다. 온라인 검사는 공개 릴리스만 사용합니다. 두 검사 모두 임시 폴더에서 실행하며 실제 사용자의 설치본을 변경하지 않습니다.

Interactive GUI installation, plugin loading and live app capture require separate checks.
AudioEngine regressions cover one-sided pair capture before Mono conversion,
selected mono, input gain/mute, output levels and Panic. [Setup](docs/DPWIM_WINDOWS_SETUP.md).
