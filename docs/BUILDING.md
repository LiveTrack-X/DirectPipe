# Building DirectPipe / 빌드 가이드

> **DirectPipe 4.5.7** · [로컬 검증 / Local checks](RELEASE_4_5_7.md)
> Historical v4.3.0 release results below are separate from [4.4.0 validation](MULTI_RECEIVER_4_4_0.md). / 아래 v4.3.0 검증 수치는 당시 기록이며 현재 소스의 검증과 구분합니다.

> 공개 4.5.6과 같은 소스를 빌드하려면 [태그 v4.5.6](https://github.com/LiveTrack-X/DirectPipe/releases/tag/v4.5.6)을 사용하세요. 4.5.7은 로컬 개발 버전입니다.
> Use tag v4.5.6 to reproduce the [4.5.6 release build](https://github.com/LiveTrack-X/DirectPipe/actions/runs/52445985105). Version 4.5.7 is in local development.

## Support Status / 지원 상태

| Platform | Release status | CI target | Audio backend | Notes |
|---|---|---|---|---|
| Windows 10/11 x64 | Stable release / 안정 릴리즈 | `windows-latest` | WASAPI Shared/Low Latency/Exclusive, ASIO when SDK is available | CI checks the signing configuration and staged binaries. / CI에서 서명 설정과 패키지에 담을 파일을 확인합니다. |
| macOS 10.15+ universal | Beta / 베타 | `macos-15` | CoreAudio | CI-generated DMG; ad-hoc signed, not treated as fully field-validated. |
| Linux x86_64 | Experimental / 실험적 | `ubuntu-24.04` | ALSA, JACK | CI-generated tarball; desktop/audio-device behavior can vary by distro. |
| Stream Deck plugin | Separate cross-platform package / 별도 크로스 플랫폼 패키지 | `ubuntu-latest` | WebSocket/UDP control client | Manifest targets Windows 10+, macOS 13+, Stream Deck 7.1+. |

## Requirements / 요구 사항

### Windows

- **Windows 10/11** (64-bit)
- **Visual Studio 2022** (C++ Desktop Development workload, C++17)
- **CMake 3.22+**
- **Git**

### macOS

- **macOS 10.15+** (Catalina 이상)
- **Xcode 14+** (Command Line Tools)
- **CMake 3.22+**
- **Git**

### Linux

The 4.5.4 binaries built on Ubuntu 24.04 require `GLIBC_2.38` and `GLIBCXX_3.4.32`.
The tools below are for building from source. On older distributions, build locally if the packaged binaries cannot load.

Ubuntu 24.04에서 빌드한 4.5.4 배포본에는 `GLIBC_2.38`과 `GLIBCXX_3.4.32`가 필요합니다.
아래 목록은 소스 빌드용입니다. 구형 배포판에서 패키지를 불러오지 못하면 해당 환경에서 직접 빌드하세요.

- **GCC 9+** 또는 **Clang 10+**
- **CMake 3.22+**
- **Git**
- 시스템 패키지 / System packages:

```bash
# Ubuntu/Debian
sudo apt-get install libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libx11-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libgl-dev libcurl4-openssl-dev

# Fedora
sudo dnf install alsa-lib-devel jack-audio-connection-kit-devel \
  freetype-devel libX11-devel libXrandr-devel libXinerama-devel \
  libXcursor-devel mesa-libGL-devel libcurl-devel
```

The host disables JUCE's browser and curl features. The bundled Linux x64 LiveTrack RNNoise VST3 uses libcurl. Install its development package for the build and keep the runtime library available.

호스트는 JUCE의 브라우저와 curl 기능을 사용하지 않습니다. Linux x64용 LiveTrack RNNoise VST3에는 빌드할 때 libcurl 개발 패키지, 실행할 때 libcurl 런타임이 필요합니다.

### Optional / 선택

- **ASIO SDK** (Windows only) — For ASIO driver support. Place in `thirdparty/asiosdk/`. / ASIO 드라이버 지원용.
- **VST2 SDK** (all platforms) — Place VST2 interface headers in `thirdparty/VST2_SDK/pluginterfaces/vst2.x/` (`aeffect.h`, `aeffectx.h`). **Not included in this repository** — Steinberg prohibits redistribution of VST2 headers. You must obtain them separately if you have a valid VST2 license agreement. Without VST2 SDK, the build succeeds with VST3-only support. / Steinberg이 VST2 헤더 재배포를 금지하므로 저장소에 미포함. 유효한 VST2 라이선스 계약이 있는 경우 직접 배치. VST2 SDK 없이도 빌드 가능 (VST3만 지원).

### RNNoise (Noise Suppression) / 노이즈 제거

- Included in `thirdparty/rnnoise/` (BSD-3-Clause, vendored source) / `thirdparty/rnnoise/`에 포함 (BSD-3-Clause, 벤더링)
- Built automatically by CMake as a static library / CMake에서 정적 라이브러리로 자동 빌드
- No external download or SDK setup required / 외부 다운로드 불필요
- Pure C — no platform-specific dependencies / 순수 C — 플랫폼 의존성 없음

### Auto-fetched Dependencies / 자동 다운로드 의존성

Downloaded automatically by CMake FetchContent: / CMake FetchContent로 자동 다운로드:

- **JUCE 7.0.12** — Audio framework / 오디오 프레임워크
- DirectPipe applies hash-guarded JUCE endpoint-ID, WASAPI sample format and bootstrap-target
  extensions during configuration. The bootstrap passes the configured macOS
  deployment target to juceaide, preserving 10.15 compatibility on newer build
  hosts. Unknown upstream source fails configuration. See [patch provenance and guard tests](../tools/cmake/JuceEndpointIdentity.md).
- **Google Test 1.14.0** — Unit testing / 유닛 테스트

## Quick Build / 빠른 빌드

모든 플랫폼 공통 / Common to all platforms:

```bash
# Clone
git clone https://github.com/LiveTrack-X/DirectPipe.git
cd DirectPipe

# Configure and build / 설정 및 빌드
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run tests / 테스트 실행
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

For the macOS configure step, run this from the repository root / macOS 설정 단계는 저장소 루트에서 다음과 같이 실행하세요:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
```

### Windows — Visual Studio

```powershell
# Generate Visual Studio solution / VS 솔루션 생성
cmake -B build -G "Visual Studio 17 2022" -A x64

# Build / 빌드
cmake --build build --config Release
```

Or open `build/DirectPipe.sln` in Visual Studio and build from the IDE. / 또는 VS에서 직접 빌드.

### macOS — Xcode

```bash
cmake -B build -G Xcode \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
cmake --build build --config Release
```

Or open `build/DirectPipe.xcodeproj` in Xcode. / 또는 Xcode에서 직접 빌드.

Fresh macOS build directories default to `arm64;x86_64` and deployment target
`10.15`. Existing CMake caches retain their values; pass the explicit options
above when reusing a build directory. CI passes both options and uses `lipo` to
print and verify both architectures in the host and every packaged Receiver
bundle before creating the DMG.

새 macOS 빌드 디렉터리는 `arm64;x86_64`, 배포 대상 `10.15`를 기본값으로
사용합니다. 기존 CMake 캐시는 값을 유지하므로 재사용할 때 위 옵션을 명시하세요.
CI도 두 옵션을 명시하며 DMG 생성 전에 본체와 모든 Receiver 번들의 아키텍처를
`lipo`로 출력하고 `arm64`와 `x86_64`가 모두 포함되어 있는지 검사합니다.

### Linux

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j$(nproc)
```

## ASIO SDK Setup / ASIO SDK 설정 (Windows Only)

To enable ASIO driver support: / ASIO 드라이버를 사용하려면:

1. Download ASIO SDK from [Steinberg](https://www.steinberg.net/asiosdk) / Steinberg에서 다운로드
2. Extract to `thirdparty/asiosdk/` so that `thirdparty/asiosdk/common/asio.h` exists / 경로에 맞게 압축 해제
3. CMake will detect the SDK and enable `JUCE_ASIO=1` automatically / 자동 감지됨

Without the ASIO SDK, the build still succeeds; ASIO is disabled while the platform-native audio drivers remain available. / ASIO SDK 없이도 빌드 가능하며, ASIO만 비활성화되고 플랫폼 기본 오디오 드라이버는 유지됩니다.

## Build Options / 빌드 옵션

| Option | Default | Description |
|--------|---------|-------------|
| `DIRECTPIPE_BUILD_TESTS` | ON | Build unit tests (Google Test) / 유닛 테스트 빌드 |
| `DIRECTPIPE_BUILD_HOST` | ON | Build JUCE host application / 호스트 앱 빌드 |
| `DIRECTPIPE_BUILD_RECEIVER` | ON | Build Receiver plugin (VST2/VST3/AU) / 리시버 플러그인 빌드 |

Note: `JUCE_DISPLAY_SPLASH_SCREEN=0` is set in CMakeLists.txt (GPL v3 license). / GPL v3 라이선스로 JUCE 스플래시 비활성화.

## Output Files / 빌드 결과물

### Windows
Run the following check from PowerShell on a Windows desktop. It uses a
disposable portable profile and verifies the host's muted startup, IPC state,
clean exit and preservation of the original profile and update receipt.

```powershell
./tests/test_windows_safe_mode.ps1 -Candidate build/host/DirectPipe_artefacts/Release/DirectPipe.exe
```

```
build/host/DirectPipe_artefacts/Release/DirectPipe.exe                          Host application
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST/*.dll           Receiver VST2
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST3/*.vst3         Receiver VST3
build/bin/Release/directpipe-tests.exe                                          Core tests
build/tests/directpipe-host-tests_artefacts/Release/directpipe-host-tests.exe   Host tests
build/tests/directpipe-receiver-tests_artefacts/Release/directpipe-receiver-tests.exe  Receiver processor tests
```

### macOS
```
build/host/DirectPipe_artefacts/Release/DirectPipe.app                          Host application
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST/*.vst           Receiver VST2
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST3/*.vst3         Receiver VST3
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/AU/*.component      Receiver AU
```

### Linux
```
build/host/DirectPipe_artefacts/Release/DirectPipe                              Host application
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST/*.so            Receiver VST2
build/plugins/receiver/DirectPipeReceiver_artefacts/Release/VST3/*.vst3         Receiver VST3
```

### Common / 공통
```
build/lib/Release/directpipe-core.*                                             Core IPC library (multi-config generators)
build/lib/directpipe-core.*                                                     Core IPC library (single-config generators)
dist/com.directpipe.directpipe.streamDeckPlugin                                 Stream Deck plugin
```

## Stream Deck Plugin Build / Stream Deck 플러그인 빌드

```bash
cd com.directpipe.directpipe.sdPlugin
npm install                  # Install dependencies / 의존성 설치
npm run icons                # Generate PNG icons from SVG / SVG -> PNG 생성
npm run build                # esbuild bundle src/ -> bin/plugin.js
streamdeck validate .        # Validate structure / 구조 검증
streamdeck pack . --output ../dist/ --force  # Package (official CLI required) / 패키징 (공식 CLI 필수)
```

Requires `@elgato/cli` (`npm install -g @elgato/cli@1.10.7`). Custom ZIP packaging will NOT work for Maker Console — must use official CLI. / `@elgato/cli` 필요. 커스텀 ZIP은 Maker Console에서 거부됨 — 반드시 공식 CLI 사용.

## Pre-Release Dashboard / 프리릴리즈 대시보드

An interactive HTML test dashboard is available for manual and automated pre-release testing.

릴리즈 전 수동/자동 테스트를 위한 대화형 HTML 대시보드가 제공됩니다.

- **Location / 위치**: `tools/pre-release-dashboard.html`
- **Usage / 사용법**: Open in a browser while DirectPipe is running. Auto tests use the HTTP API (`localhost:8766`), manual tests require user verification.
  브라우저에서 열기 (DirectPipe 실행 중). 자동 테스트는 HTTP API 사용, 수동 테스트는 사용자 확인 필요.
- **Sections / 섹션**: API, Volume, Mute, Presets, Plugins, Devices, Hotkeys, MIDI, Stream Deck, IPC, Settings, UI, Regression tests
- **Platform selector / 플랫폼 선택**: Tests are tagged per OS (Windows/macOS/Linux). Select your platform at the top to show only relevant tests. Platform stored in localStorage and included in exported reports.
  테스트는 OS별 태그 지정. 상단에서 플랫폼 선택하면 관련 테스트만 표시. 플랫폼은 localStorage에 저장되며 내보내기 리포트에 포함.
- **Features / 기능**: One-click auto test run, pass/fail tracking, export report, localStorage persistence, GTest JSON result loading
  원클릭 자동 테스트, 통과/실패 추적, 리포트 내보내기, localStorage 저장, GTest JSON 결과 로딩

## Test Suite / 테스트

Five test targets are available when host and Receiver are enabled:
`directpipe-tests` (core, no JUCE dependency), `directpipe-host-tests` (host),
`directpipe-endpoint-watcher-tests` (endpoint notifications), and
`directpipe-receiver-tests` (actual Receiver processor using isolated in-memory
connections and uniquely named test mappings), plus `directpipe-stft-tests`
(the native shared DSP core, registered as `StreamingStftNativeCore`). Receiver
tests never attach to the user's production IPC stream. `fanout-test-child`
supports separate-process core tests; it is a helper, not another CTest suite.

호스트와 Receiver를 활성화하면 다섯 테스트 target을 빌드합니다. Receiver 전용
테스트는 실제 processor 코드를 로컬 메모리와 고유한 테스트 mapping으로 실행하며
사용자 운영 IPC에 연결하지 않습니다.

Build and run focused routing/persistence/Receiver tests without launching the application or opening an audio device:

```bash
cmake --build build --config Release --target directpipe-tests directpipe-host-tests directpipe-receiver-tests
ctest --test-dir build -C Release --output-on-failure -R "AudioSettingsTest|WindowsMicLevelKeeperTest|StartupUpdateSupportTest|HostUpdateStartupTest|UpdateStartupScriptTest|PairedStartupScriptTest|SettingsAutosaverTest|PresetManagerTest|Receiver.*Test"
```

### Native DSP core and host integration (4.5.2)

The shared production `StreamingStftDenoiser.h` is also exercised by a standalone
C++17 target in the published source. It needs no JUCE, GoogleTest, VST2 or ASIO
SDK, device, installed application, or audio fixture:

```bash
cmake -S experiments/low_latency_nr -B build/stft-core -DCMAKE_BUILD_TYPE=Release
cmake --build build/stft-core --config Release --target stft-nr-tests
ctest --test-dir build/stft-core -C Release --output-on-failure --no-tests=error
```

The historical experiment directory is the test entrypoint; its compatibility
header includes the current host core. For the JUCE processor, plot, graph and
preset checks, build `directpipe-host-tests` in the normal configured build and run:

```bash
ctest --test-dir build -C Release --output-on-failure --no-tests=error -R "BuiltinNoiseRemovalDSPTest|DspNoiseSpectrumViewTest|VSTChainTest|PresetManagerTest"
```

The regular test build also includes `directpipe-stft-tests`; full CTest runs the
same native checks as `StreamingStftNativeCore` on Windows, macOS and Linux.
The standalone commands above remain useful without downloading host dependencies.

These check software processing, serialization, plotted data and reported/actual
graph delay. They do not establish microphone/DAW compatibility, singing quality,
physical loopback latency or long-session deadline performance. Fixture-dependent
skips remain distinct from passes. See the [test guide](../TESTING.md) and
[current evidence](RELEASE_4_5_4.md).

The Windows mic-level controller and UI tests inject fake endpoints; they never
change a real Windows microphone level. Startup integration tests launch only a
copied, consoleless, audio-free fixture in owned TEMP storage, with interactive
notifications suppressed. They do not launch the installed DirectPipe app.

The Windows CI desktop-launch harness aligns only its process TEMP/TMP to the
existing current user's `LocalAppData/Temp/<current-session-ID>` directory after
checking the known-folder identity and exact current session. The diagnostic
matrix confirmed that the desktop shell and caller otherwise used different
TEMP roots under the same SID/session. This leaves the probe's strict containment
guard and production updater unchanged; it does not change system TEMP settings.
The corrected harness matrix passed; the complete exact-source release workflow
remains an independent gate. Consult the verification record for its result.

macOS release CI must pass the full CTest suite and then the exact saved-driver
snapshot regression in **25 fresh processes** (`ctest --repeat until-fail:25
--no-tests=error` with the exact filter). The uploaded JUnit and
`snapshot-repeat.log` retain these separate results. Windows static DMG checks
cannot substitute for native macOS mount, architecture and deployment-target
checks. See [4.5.4 verification boundaries](RELEASE_4_5_4.md).

The tables below preserve the **v4.3.0 historical inventory** (582 CTest
registrations: 580 passed, 2 environment-dependent skips, 0 failed; exact-tag CI
`30701998763`). Version 4.4.0 adds independent transport, preset, actual Receiver and updater coverage;
see the [4.5.2 release record](RELEASE_4_5_2.md) and [4.5.4 checks](RELEASE_4_5_4.md). Use the CTest log for the exact build under review. Do not treat old counts as new release evidence.
Authenticode remains optional until a trusted certificate is configured.

아래 표는 **v4.3.0 이력**입니다. 4.4.0의 추가 테스트와 통합 결과는 별도 검증
보고서에 기록하며 이전 성공 수치를 새 릴리즈의 통과 수치로 재사용하지 않습니다.

### directpipe-tests (Core)

| Test Group | Tests | Description |
|------------|-------|-------------|
| RingBufferTest | 23 | SPSC ring buffer correctness, atomic consumer claim, restart generation, bounds checks, and concurrency / 링 버퍼 정확성, atomic consumer 획득, 재시작 generation, 경계 검사, 동시성 |
| SharedMemoryTest | 9 | Shared memory create/map, named events, full IPC pipeline / 공유 메모리 생성/매핑, named event, 전체 IPC 파이프라인 |
| LatencyTest | 3 | Write/read latency, throughput benchmark / 레이턴시, 처리량 벤치마크 |
| IPCIntegrationTest | 12 | End-to-end IPC pipeline, data integrity / IPC 파이프라인 무결성 |
| ReceiverSimulationTest | 10 | Receiver VST processBlock simulation (de-interleave, underrun, clock drift, producer death) / Receiver VST processBlock 시뮬레이션 |
| CrossProcessIPC | 2 | Cross-process shared memory + ring buffer validation via child process / 자식 프로세스를 통한 크로스 프로세스 IPC 검증 |

### directpipe-host-tests (Host)

| Test Group | Tests | Description |
|------------|-------|-------------|
| WebSocket server/protocol | 39 | Shutdown/shared lifetime, handshake-ready ordering, idle sweep, listen and strict action-parameter validation / 종료·shared lifetime, handshake-ready 순서, idle sweep, listen 및 action parameter 엄격 검증 |
| StateSerializationTest | 13 | State JSON fields, reproducibility, device-loss/recording/IPC fields / 상태 JSON 필드, 재현성, 장치 손실/녹음/IPC 필드 |
| ActionDispatcherTest | 31 | Action dispatch, listener management, thread safety, ActionResult / 액션 디스패치, 리스너 관리, 스레드 안전, ActionResult |
| HttpApiServerTest | 7 | Restart/socket lifetime, input/listen-port validation, queued `202` compatibility, PDC-inclusive performance latency / 재시작·검증·queued `202` 호환·PDC 포함 성능 레이턴시 |
| ActionResultTest | 12 | ActionResult data type: ok/fail factory methods, bool conversion, message propagation / ActionResult 데이터 타입 테스트 |
| ControlMappingTest | 19 | Hotkey/MIDI/server roundtrip plus strict enum/range/type validation / 핫키·MIDI·서버 왕복 및 enum/range/type 검증 |
| NotificationQueueTest | 10 | Lock-free SPSC notification queue: push/pop, FIFO, overflow, wrap-around, cross-thread / 락프리 SPSC 알림 큐 |
| PresetManager + portable/constants | 57 | Slot save/load/copy, canonical Base64 validation, structural backup fallback even when repair-copy fails, cache/ASIO/import/channel-mask guards / slot 저장·로드·복사, canonical Base64 검증, repair-copy 실패 시에도 backup fallback, cache·ASIO·import·채널 mask 보호 |
| SettingsExporterTest | 27 | Settings/full-backup exact restore, strict optional-action schema, transactional rollback, structural slot rejection / 설정·전체 백업 정확 복원, optional action schema 엄격 검증, transaction rollback, 잘못된 slot 거부 |
| SettingsAutosaverTest | 25 | Debounced save, transitional/partial-chain guard, preserved-chain merge, shutdown recovery sidecar, bounded retry, backup fallback, reset behavior, manual/automatic mute separation / debounce 저장, 전환·부분 chain 보호, 보존 chain 병합, 종료 복구 sidecar, 제한 재시도, backup fallback, reset 및 수동·자동 mute 분리 |
| OutputRouterTest | 10 | Monitor output routing, mute state, inactive meter reset / 모니터 출력 라우팅, 뮤트 상태, 비활성 meter reset |
| LatencyMonitorTest | 2 | Device/PDC total-estimate behavior / 장치·PDC 총 추정 레이턴시 동작 |
| AudioEngineTest | 90 | Transactional driver/device/SR/BS/channel recovery, per-candidate runtime validation, packed/sparse selected-pair routing, input-front dual mono, genuine-mono output switching, exact rollback/fail-closed behavior, endpoint restart, mute ownership, ASIO/channel/XRun behavior / 트랜잭션 driver·장치·SR·BS·channel 복구, 후보별 runtime 검증, packed/sparse 선택 pair 라우팅, 입력단 dual mono, 실제 1채널 출력 전환, 정확 rollback·fail-closed, endpoint restart, mute ownership, ASIO·channel·XRun 동작 |
| AudioRecorderTest | 7 | Recording lifecycle, output-path fallback, playback readiness, and invalid-state guards / 녹음 수명주기, 출력 경로 fallback, 재생 준비 상태, invalid-state 방어 |
| AudioRingBufferTest | 8 | Lock-free audio ring buffer reset/discard and fractional interpolation behavior / 오디오 링 버퍼 reset/discard 및 fractional interpolation 동작 |
| MonitorDriftPolicyTest | 10 | Adaptive monitor target, PLL ratio, and emergency trim policy / adaptive 모니터 target, PLL ratio, emergency trim 정책 |
| MonitorOutputTest | 17 | Selected-device-first open, bounded failed recovery, enumerated-open backoff, reconnect log cadence, RT drain, lifecycle generation, active/fallback, priming/re-prime and drift behavior / 선택 장치 우선 open, 실패 복구 제한, 열거 장치 open backoff, 재연결 로그 주기, RT drain, lifecycle generation, active·fallback, priming·re-prime 및 drift 동작 |
| DeviceStateTest | 10 | Device state FSM and invalid-state guards / 장치 상태 FSM 및 invalid-state 방어 |
| MidiHandlerTest | 11 | MIDI CC/Note mapping, learn mode / MIDI CC/노트 매핑, 학습 모드 |
| ActionHandlerTest | 8 | Panic mute engage/restore, callback order, explicit set-mode idempotency / 패닉 뮤트 활성화/복원, 콜백 순서, 명시 set 모드 멱등성 |
| SafetyLimiterTest | 15 | Guard ceiling, gain reduction, zero-latency sample-peak guard behavior / 가드 실링, 게인 리덕션, zero-latency 샘플-피크 가드 동작 |
| BuiltinFilterTest | 8 | HPF/LPF filter, frequency clamp, state roundtrip / HPF/LPF 필터, 주파수 클램프, 상태 왕복 |
| BuiltinNoiseRemoval / conversion / FIFO / runtime evidence | See current execution report | RNNoise 8-192 kHz conversion, speech/noise evidence, truthful status/PDC, anti-aliasing, block invariance and actual counter-wrap ordering / 변환·실제 억제·상태·지연·장시간 카운터 순서 |
| BuiltinAutoGainTest | 8 | AGC boost/cut, freeze level, max gain clamp, post limiter ceiling/state/latency / AGC 부스트/컷, 프리즈 레벨, 최대 게인 클램프, post limiter 실링/상태/레이턴시 |
| VSTChainTest | 18 | VST chain operations, late active-path PDC refresh/bypass, stable status snapshot, cached-swap partial-failure guard / VST chain 연산, 늦은 활성 경로 PDC 갱신·bypass, 안정된 snapshot |
| PlatformTest | 8 | Platform abstraction: auto-start, process priority, multi-instance lock / 플랫폼 추상화 테스트 |
| PlatformAudioTest | 1 | Shared/exclusive Windows driver classification / Windows shared·exclusive 드라이버 분류 |
| SharedMemWriterTest | 4 | Initialization failure cleanup and in-flight write drain before unmap / 초기화 실패 정리 및 unmap 전 진행 write drain |
| EndpointChangeWatcherTest | 2 | Exact selected-endpoint filtering and signal coalescing / 선택 endpoint 정확 일치 및 signal coalescing |
| UpdateChecker/UpdateScript tests | 21 | Finished-worker reap/retry, strict semver/PID wait, checksum/identity validation, single-EXE staging, retained backup/rollback, ZIP and percent-path handling / 완료 worker reap·재시도, 엄격 semver·PID wait, checksum·신원 검증, 단일 EXE staging, backup 보존·rollback, ZIP·percent path 처리 |

Host test source files additionally include HTTP/WebSocket shutdown, shared-memory writer, endpoint watcher, and updater-script coverage. `test_endpoint_change_watcher.cpp` is also built as the dedicated focused executable so the two endpoint cases can run independently of the full host binary.

호스트 테스트에는 HTTP/WebSocket 종료, shared-memory writer, endpoint watcher, updater script 범위도 포함됩니다. `test_endpoint_change_watcher.cpp`는 host 전체와 독립적으로 실행할 수 있도록 endpoint 전용 실행 파일에도 빌드됩니다.

### GTest JSON Output / GTest JSON 출력

`tools/pre-release-test.sh` includes `directpipe-receiver-tests` in its Step 2
build targets and executes it in Step 4b, alongside core, host and endpoint tests.
This target tests the actual Receiver processor with isolated test connections.
It generates `core-test-results.json`,
`host-test-results.json`, `receiver-test-results.json` and `endpoint-test-results.json`.
Retain these as validation evidence; dashboard support depends on the result type.

`tools/pre-release-test.sh`는 Step 2에서 `directpipe-receiver-tests`도 빌드하고
Step 4b에서 실행합니다. 실제 Receiver processor에 격리된 테스트 연결을 주입하는
target이며 위 네 JSON을 생성합니다. 대시보드 지원 형식과 구분하여 보존할 수 있습니다.

Exact-tag CI uploads 30-day JUnit/CTest logs for Windows, macOS, and Linux plus
the Stream Deck TAP log as separate evidence artifacts; these logs are not
included in the public release payload or `checksums.sha256`.

정확 태그 CI는 Windows·macOS·Linux JUnit/CTest 로그와 Stream Deck TAP
로그를 별도 검증 artifact로 30일 보존합니다. 이 로그는 공개 릴리즈
payload와 `checksums.sha256`에는 포함하지 않습니다.

```bash
# Run all tests / 전체 테스트 실행
ctest --test-dir build -C Release --output-on-failure --no-tests=error

# Run specific test group / 특정 그룹만 실행
ctest --test-dir build -C Release --output-on-failure --no-tests=error -R "^(RingBufferTest|ActionDispatcherTest)\."

# Generate JSON output for dashboard / 대시보드용 JSON 출력 생성
bash tools/pre-release-test.sh --skip-api
```

> `tools/pre-release-test.sh`는 Windows Git Bash와 고정 Visual Studio CMake 경로 기준입니다. 실행 중인 DirectPipe를 강제 종료하지 않으므로 API는 의도적으로 실행한 instance에 `--api-only`로 먼저 검증하고, build/unit 단계는 `--skip-api`로 실행할 수 있습니다. macOS/Linux에서는 동일 흐름을 수동 명령으로 실행하는 것을 권장합니다.
>
> `tools/pre-release-test.sh` targets Windows Git Bash and a fixed Visual Studio CMake path. It never force-terminates DirectPipe: run `--api-only` against a deliberate test instance, then use `--skip-api` for build/unit steps. On macOS/Linux, run equivalent steps manually.

---

## CI/CD (GitHub Actions)

워크플로우 파일: `.github/workflows/build.yml`

### 트리거 / Triggers

| 이벤트 / Event | 조건 / Condition | 동작 / Action |
|---|---|---|
| Pull Request | `v4` 또는 `main` 브랜치 대상 / targeting `v4` or `main` | Windows/macOS/Linux + Stream Deck 빌드/테스트 (릴리스 업로드 없음) / Build + test (no upload) |
| workflow_dispatch | 공개할 버전의 `vX.Y.Z` 입력, 비우면 CI만 실행 / Supply the next release's exact tag; leave empty for CI only | 소스/tag/version 검증 → 전체 빌드/테스트 → draft asset/checksum 업로드 (별도 공개 판정 필요) / Validate source/tag/version, build/test and upload a draft; publication is separate |

### 빌드 매트릭스 / Build Matrix

The Windows ZIP contains four files. Verify the host, Receiver VST2 and VST3
binaries and VST3 module metadata against the staging directory with
`python tools/verify_windows_candidate.py <candidate-directory>`. Start with a
fresh release folder. Only the host and two Receiver binaries belong in the
Windows signing step. Before generating checksums, CI runs
`python3 tools/verify_windows_candidate.py --release release` to check the
same Windows ZIP layout and the exact four package names. This step writes
no files to the release folder. No standalone Windows executable is a release asset.

| 플랫폼 / Platform | Runner | 결과물 / Output | 포함 내용 / Includes |
|---|---|---|---|
| Windows | `windows-latest` | `DirectPipe-{tag}-Windows.zip` | DirectPipe.exe + Receiver VST2(.dll) + VST3(.vst3) |
| macOS | `macos-15` (universal arm64 + x86_64, minimum 10.15) | `DirectPipe-{tag}-macOS.dmg` | DirectPipe.app + Receiver VST2(.vst) + VST3(.vst3) + AU(.component) |
| Linux | `ubuntu-24.04` | `DirectPipe-{tag}-Linux.tar.gz` | DirectPipe + Receiver VST2(.so) + VST3(.vst3) |
| Stream Deck | `ubuntu-latest` | `com.directpipe.directpipe.streamDeckPlugin` | Node.js 24, npm ci + test + esbuild + validate + streamdeck pack |

### GitHub Secrets (필수 / Required)

| Secret | 용도 / Purpose | 없을 때 / Without |
|---|---|---|
| `VST2_SDK_B64` | Base64-encoded VST2 SDK archive | PR에서는 VST2 생략, release-tag 실행은 실패 / VST2 skipped on PR; release-tag run fails |
| `ASIO_SDK_B64` | Base64-encoded Steinberg ASIO SDK (Windows only) | PR에서는 ASIO 비활성, release-tag 실행은 실패 / ASIO disabled on PR; release-tag run fails |
| `WINDOWS_SIGNING_PFX_B64` | Optional Base64-encoded trusted Authenticode PFX | 비어 있으면 Windows package를 명시적으로 unsigned 게시 / explicitly unsigned when absent |
| `WINDOWS_SIGNING_PFX_PASSWORD` | Password paired with the optional PFX | PFX와 둘 중 하나만 있으면 구성 오류로 release 실패 / partial configuration fails |

> VST2/ASIO SDK는 라이선스 제약으로 리포지토리에 포함되지 않습니다. CI에서는 Secrets에서 디코딩하여 `thirdparty/` 하위에 복원합니다. Windows 서명 secret은 선택 사항이며 둘 다 있으면 서명·검증하고, 둘 다 없으면 모든 staged 바이너리가 `NotSigned`인지 확인한 뒤 unsigned 상태를 명시합니다. 하나만 설정된 불완전 구성이나 서명 상태 불일치는 실패합니다.
> VST2/ASIO SDKs are restored from Secrets. Windows signing is optional: both secrets sign and verify the binaries; neither requires every staged binary to be `NotSigned` before publishing an explicitly unsigned package. Partial configuration or any signature-state mismatch fails.

### 릴리스 프로세스 / Release Process

1. 차기 버전의 검증된 commit을 `main`에 push합니다. 기존 공개 tag를 이동하거나 재사용하지 않습니다 / Push the validated next-version commit to `main`; never move or reuse a published tag.
2. `gh workflow run build.yml --repo LiveTrack-X/DirectPipe --ref main -f release_tag=vX.Y.Z`로 `Build & Release` 실행. CI는 실행 소스의 버전을 확인하고 해당 commit의 immutable tag를 생성합니다. 기존 tag는 정확히 같은 commit일 때만 허용합니다 / Dispatch on `main`; CI validates the source version and creates its immutable tag, accepting an existing tag only at the identical commit.
3. CI가 tag/version을 확인하고 Windows/macOS/Linux + Stream Deck을 모두 빌드·테스트 / CI validates the tag/version and builds/tests every platform artifact.
4. CI는 모든 산출물과 `checksums.sha256`을 포함한 draft만 생성합니다. 최종 파일 신원·checksum·검사 보고서·필수 게이트를 확인하고 명시된 한계를 노트에 기록한 뒤 별도로 public latest로 전환 / CI creates a draft only; verify final-file identities, checksums, exact-hash scan evidence and required gates, record actual limits, then promote separately to public latest.
5. 릴리스 asset 네이밍: `DirectPipe-{tag}-{platform}.{ext}` / Asset naming convention.

> Release CI는 draft를 자동 공개하지 않습니다. 먼저 public 릴리스를 만들지 말고, 최종 artifact 검사와 별도 공개 판정을 완료하세요. 공개 후에는 실제 다운로드로 checksum·payload·tag/commit·노트를 다시 확인합니다.
> Release CI never automatically publishes its draft. Keep it private until final artifact checks and the publication decision are complete; independently download public assets afterward to verify hashes, payloads, tag/commit identity and notes. Historical scan reports apply only to matching file hashes.

### 기존 공개 빌드의 정식 전환 / Promoting an existing build

4.5.4에서는 같은 GitHub 릴리스를 정식판으로 전환하고 태그와 배포 패키지를 유지했습니다.
이미 공개한 태그로 릴리스 작업을 다시 실행하면 워크플로가 기존 릴리스 교체를 거부합니다.
새 실행 파일을 배포해야 한다면 버전을 올리세요. 앱은 설치 버전보다 높은 정식판만 안내합니다.

Version 4.5.4 kept the same GitHub release, tag and packages when it became stable.
The workflow refuses to replace a public release for an existing tag. If the binaries
must change, use a higher version so the updater can offer the new build.

다음 시험판을 정식판으로 전환할 때는 아래 순서로 확인하세요.

1. 최종 배포 패키지와 Windows ZIP 안의 본체 EXE, Receiver VST2·VST3 바이너리의 SHA-256을 계산합니다.
2. 각 해시와 일치하는 완료된 VirusTotal 보고서를 **정식 전환 전에** 확인합니다. 새 제출이 필요하면 해당 파일에 대해 약관 동의와 샘플 공유 승인을 먼저 받습니다. 파일명이나 버전이 같아도 해시가 다른 보고서는 사용하지 않습니다.
3. 전환 후 최신 정식 릴리스와 공개 다운로드를 다시 확인합니다. 배포 파일과 ZIP 내부 바이너리의 해시를 검사 보고서 및 해당 체크섬 항목과 대조합니다.

For future promotions from preview to stable:

1. Hash the final release packages and the host EXE and Receiver VST2/VST3 binaries inside the Windows ZIP with SHA-256.
2. **Before promotion**, verify a completed VirusTotal report for each exact hash. If a new submission is needed, obtain approval for the submission terms and sample sharing for those files first. Never reuse a report for a different hash, even if the name and version match.
3. After promotion, check GitHub Latest and download the public assets again. Compare package and ZIP member hashes with the reports and applicable checksum entries.

## Bundled VST3s / 내장 VST3

New and reset Auto chains use the embedded LiveTrack RNNoise v1.0.0 engine with its original editor. The manual VST3 keeps separate settings. DPWIM is manual only. Saved Auto chains keep their original effects. The host embeds a separate VST3 directory, license, notices and source reference for each supported effect. This also covers Windows updates that replace only `DirectPipe.exe`. The host verifies the files on first use and before loading them from the configuration folder. No system VST installation is needed. The plug-ins keep their own editors, including any upstream links.

| Host | Build inputs |
| --- | --- |
| Windows x64 | [LiveTrackRNNoise-v1.0.0-windows.zip](https://github.com/LiveTrack-X/LiveTrack-RNNoise/releases/tag/v1.0.0) and [DPWIM-v0.3.5-Windows-x64-VST3.zip](https://github.com/LiveTrack-X/DPWIM/releases/tag/v0.3.5) |
| macOS arm64, including the arm64 slice of a universal host | [LiveTrackRNNoise-v1.0.0-macos.zip](https://github.com/LiveTrack-X/LiveTrack-RNNoise/releases/tag/v1.0.0) for macOS 13 or later |
| Linux x64 | Build the upstream [v1.0.0 VST3 target](https://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/68c51bc25ae721b31b9d1f5d7ba940a34c6af29d) on Ubuntu 24.04 with its own JUCE 7.0.12, RNNoise 0.2, model, patches and editor. |

The original Linux release binary requires `GLIBC_2.43`. A separate CMake build keeps the upstream sources intact and targets Ubuntu 24.04's runtime. Building the host with a newer system library alone would leave the original plug-in's requirement unchanged. Do not replace the user's glibc. Building on a newer distribution can raise the minimum runtime again.

CMake downloads and verifies the inputs during configuration. See [archive names and SHA-256 pins](../tools/cmake/BundledVst3.cmake) and [Linux source pins and build flags](../tools/cmake/LiveTrackLinux.cmake). To use a local archive cache, pass `-DDIRECTPIPE_PLUGIN_ARCHIVE_DIR=/absolute/path`. Supply the platform ZIPs above where applicable. All host builds need the pinned LiveTrack source and RNNoise tarballs for Auto. Only the Linux x64 VST3 rebuild requires the extra JUCE archive. See [native build inputs](../tools/cmake/LiveTrackAuto.cmake). The host's own JUCE, GoogleTest and SDK requirements still apply.

- `LiveTrack-RNNoise-68c51bc25ae721b31b9d1f5d7ba940a34c6af29d.tar.gz`
- `JUCE-4f43011b96eb0636104cb3e433894cda98243626.tar.gz`
- `rnnoise-0.2.tar.gz`

For distribution keep the GPL license, third-party notices and corresponding source available for [LiveTrack RNNoise](https://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/v1.0.0) and [DPWIM](https://github.com/LiveTrack-X/DPWIM/tree/v0.3.5). Verify the final host's embedded files against the selected inputs and Linux build output. Test loading, saved state and bypass on each supported platform.

Windows와 macOS에는 공식 VST3 파일을 그대로 넣습니다. Linux x64는 Ubuntu 24.04의 기본 glibc에서 열리도록 v1.0.0 소스를 별도 빌드합니다. 배포판의 시스템 라이브러리를 직접 바꿀 필요가 없습니다. Auto를 처음 만들거나 초기화하면 LiveTrack RNNoise v1.0.0 내장 엔진과 원본 편집 화면을 사용합니다. 수동으로 추가한 VST3와 설정은 서로 독립적입니다. DPWIM은 직접 추가할 때만 들어갑니다. 저장된 Auto 체인은 그대로 불러옵니다. [DPWIM 사용법과 이전 프리셋](DPWIM_WINDOWS_SETUP.md)을 참고하세요.
