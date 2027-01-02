# DirectPipe 제품 기획서 / Product Specification

> 현재 구현된 모든 기능의 상세 동작 방식을 기술한 역기획서입니다. 사용법은 [User Guide](USER_GUIDE.md), 아키텍처 개요는 [Architecture](ARCHITECTURE.md) 참조.
>
> A reverse-engineered specification documenting the detailed behavior of all currently implemented features. For usage see [User Guide](USER_GUIDE.md), for architecture overview see [Architecture](ARCHITECTURE.md).

> DirectPipe 4.5.7 · [로컬 검증 / Local checks](RELEASE_4_5_7.md)
>
> The [4.5.6 record](RELEASE_4_5_6.md) describes the published baseline. See [4.5.7](RELEASE_4_5_7.md) for local verification.

---

## 1. 제품 개요 / Product Overview

### 제품명 / Product Name
DirectPipe

### 한 줄 설명 / One-Line Description
DAW 없이, 설치 없이, 마이크에 VST 이펙트를 거는 가장 가벼운 방법 (Windows / macOS / Linux)

The lightest way to apply VST effects to a microphone — no DAW, no installation (Windows / macOS / Linux)

### 버전 / Version
4.5.7 · [로컬 검증 / Local checks](RELEASE_4_5_7.md)

### 개발 배경 / Background
- DAW(Reaper, Ableton 등)를 마이크 이펙트 용도로 구동하는 것은 자원 낭비 / Running a DAW (Reaper, Ableton, etc.) just for mic effects is a waste of resources
- LightHost를 대안으로 사용했으나 2016년 이후 업데이트 중단 / LightHost was used as an alternative but hasn't been updated since 2016
- 스트리밍 및 방송 마이크 세팅 작업 중 겪은 불편함을 직접 해결 / Solved pain points encountered while setting up streaming/broadcasting mics
  - 방송 중 마우스 조작 불가 → 핫키/스트림덱 필요 / Can't use mouse during broadcast → need hotkeys/Stream Deck
  - 방송 사고 → 패닉 뮤트 필요 / On-air accidents → need panic mute
  - 상황별 세팅 전환 → 프리셋 슬롯 필요 / Situation-based setting changes → need preset slots
  - OBS에 깨끗한 오디오 전달 → DirectPipe Receiver 필요 / Clean audio to OBS → need DirectPipe Receiver
  - 자기 목소리 확인 → 독립 모니터 출력 필요 / Hearing your own voice → need independent monitor output

### 라이선스 / License
GPL v3 (오픈소스 / open source)

### 플랫폼 / Platform
- **Windows** 10/11 (64-bit) — stable release target / 안정 릴리즈 대상
- **macOS** 10.15+ (Apple Silicon & Intel universal binary) — beta / 베타 (빌드 최소 10.15, 권장 13+ / build min 10.15, recommended 13+)
- **Linux** x86_64 — experimental / 실험적 · [Ubuntu 24.04 빌드의 런타임 요구 사항 / Runtime requirements for the Ubuntu 24.04 build](PLATFORM_GUIDE.md#linux-experimental)
- **Stream Deck plugin** — separate cross-platform package targeting Windows 10+, macOS 13+, and Stream Deck 7.1+ / 별도 크로스 플랫폼 패키지
- Windows는 미서명이며 macOS 앱은 Apple 공증 없이 임시 서명합니다. / The Windows binaries are unsigned. The macOS app is ad-hoc signed without Apple notarization.

### 배포 형태 / Distribution
- 본체 / Host — Windows `DirectPipe.exe`, macOS `DirectPipe.app`, Linux `DirectPipe`
- Receiver VST2 — Windows `DirectPipe Receiver.dll`, macOS `DirectPipe Receiver.vst`, Linux `libDirectPipe Receiver.so`
- Receiver VST3 — `DirectPipe Receiver.vst3` · Receiver AU (macOS) — `DirectPipe Receiver.component`
- `com.directpipe.directpipe.streamDeckPlugin` — Stream Deck 플러그인 패키지 / Stream Deck plugin package
- 릴리즈 CI 산출물: Windows `DirectPipe-vX.Y.Z-Windows.zip` (exe + Receiver VST2/VST3), macOS `DirectPipe-vX.Y.Z-macOS.dmg` (app + VST/AU bundles), Linux `DirectPipe-vX.Y.Z-Linux.tar.gz` (binary + VST bundles), Stream Deck `.streamDeckPlugin`.
- Release CI artifacts: Windows `.zip`, macOS `.dmg`, Linux `.tar.gz`, and the Stream Deck `.streamDeckPlugin`. The Windows ZIP is the stable release asset; macOS/Linux assets are beta/experimental.

---

## 2. 타겟 사용자 / Target Users

| 사용자 유형 / User Type | 설명 / Description | 핵심 니즈 / Core Needs |
|------------|------|----------|
| **스트리머 / Streamers** | Twitch, YouTube 등 실시간 방송자 / Live broadcasters on Twitch, YouTube, etc. | 방송 중 원클릭 마이크 제어, 이펙트 전환 / One-click mic control and effect switching during broadcast |
| **팟캐스터 / Podcasters** | 녹음/실시간 팟캐스트 진행자 / Recording/live podcast hosts | 노이즈 제거, EQ, 컴프레서 상시 적용 / Always-on noise removal, EQ, compressor |
| **게이머 / Gamers** | Discord, 팀스피크 음성채팅 사용자 / Discord, TeamSpeak voice chat users | 백그라운드에서 저자원으로 마이크 처리 / Low-resource mic processing in the background |
| **세팅 도우미/전문가 / Setup Helpers/Experts** | 타인의 마이크 세팅을 해주는 사람 / People who configure mic settings for others | 포터블 실행, 프리셋 전달, 빠른 설정 / Portable execution, preset sharing, quick setup |
| **보이스챗 사용자 / Voice Chat Users** | Zoom, Teams 등 화상회의 참가자 / Zoom, Teams video conference participants | 깨끗한 음성, 간편한 설정 / Clean voice, easy setup |

---

## 3. 핵심 가치 / Core Values

### 3.1 가벼움 / Lightweight
- 단일 exe 파일, 설치 불필요 / Single exe file, no installation required
- 시스템에 드라이버/가상 장치를 설치하지 않음 / No drivers or virtual devices installed on the system
- 포터블 모드 지원 (exe 옆에 `portable.flag` 파일 → 설정을 `./config/`에 저장) / Portable mode supported (`portable.flag` file next to exe -> config stored in `./config/`)
- `HIGH_PRIORITY_CLASS`로 실행, 최소 자원으로 최대 성능 / Runs as `HIGH_PRIORITY_CLASS`, maximum performance with minimal resources

### 3.2 단순한 구조 / Simple Architecture
```
마이크 입력 → VST 플러그인 체인 → 출력
Mic Input  → VST Plugin Chain   → Output
```
- 이 한 줄이 전부. 멀티채널 믹서가 아님 / That one line is everything. Not a multi-channel mixer
- 열면 바로 이해되는 2열 레이아웃 / Two-column layout that's immediately understandable upon opening

### 3.3 방송 중 제어 / Live Broadcast Control
- 5종 외부 제어: 핫키, MIDI, Stream Deck, HTTP API, WebSocket / 5 types of external control: Hotkeys, MIDI, Stream Deck, HTTP API, WebSocket
- 방송 중 마우스에 손대지 않고 모든 것을 조작 가능 / Control everything without touching the mouse during broadcast

### 3.4 하드웨어 독립 / Hardware Independent
- 어떤 USB 마이크, 오디오 인터페이스든 사용 가능 / Works with any USB microphone or audio interface
- 특정 하드웨어에 종속되지 않음 / Not locked to any specific hardware

---

## 4. 기능 명세 / Feature Specification

### 4.1 오디오 엔진 / Audio Engine

#### 4.1.1 입력 / Input
| 항목 / Item | 상세 / Details |
|------|------|
| 드라이버 타입 / Driver Type | **Windows**: 5종 — DirectSound (레거시 / legacy), WASAPI Shared (권장 / recommended), WASAPI Low Latency (IAudioClient3), WASAPI Exclusive, ASIO. **macOS**: CoreAudio. **Linux**: ALSA, JACK |
| 드라이버 전환 / Driver Switching | 런타임 전환 가능 / Runtime switching supported. ASIO (Windows): 입력/출력을 하나의 duplex 드라이버로 취급, 동적 SR/BS, 채널 라우팅 / treats input/output as one duplex driver, dynamic SR/BS, channel routing. WASAPI: 입출력 분리 가능 / separate input/output possible |
| 샘플레이트·버퍼 복원 / Rate and buffer restore | 저장된 ASIO 장치가 활성화되면 실제 버퍼 크기를 수용합니다. 드라이버가 명시적으로 요청한 샘플레이트와 다른 값을 보고해도 다음 복원에는 요청값을 유지합니다. WASAPI·CoreAudio·ALSA에는 저장된 값을 요청하고 실제 적용값을 확인합니다. / On the saved ASIO device, accept the actual buffer size and retain an explicit sample-rate request for the next restore if it differs from the driver rate. For WASAPI, CoreAudio and ALSA, request the saved values and check what the device accepted. |
| 시작 흐름 / Startup Flow | Windows에서는 WASAPI로 먼저 시작 (안전한 폴백) → 설정 파일에서 드라이버 타입 로드 → ASIO 설정 시 저장된 ASIO 장치로만 전환 시도. 장치 초기화 시간은 드라이버에 따라 다름. 저장된 ASIO가 없으면 FL Studio ASIO/Realtek ASIO 같은 다른 ASIO로 넘어가지 않고 WASAPI에 남아 저장 target을 기다림 / On Windows, opens WASAPI first (safe fallback) → loads saved driver type from settings → switches only to the saved ASIO device if configured. Device initialization time depends on the driver. If the saved ASIO device is missing, DirectPipe stays on WASAPI and waits for the saved target instead of falling through to other ASIO drivers such as FL Studio ASIO or Realtek ASIO |
| 채널 모드 / Channel Mode | Mono / Stereo (기본값 / default: Stereo, `channelMode_` = 2) |
| 입력 캡처 / Input capture | Stereo pair (기본값) / Mono (single channel). 선택한 실제 입력 하나를 감쇠 없이 내부 L/R로 복제하며 기존 Channel Mode는 별도 유지 / Opt-in one physical input to internal L/R at unity; legacy Channel Mode remains independent |
| 장치 전환 / Device changes | 기본 입력 쌍 모드로 1채널 마이크에서 다채널 장치로 바꾸면 입력 1·2번을 요청합니다. 출력만 변경하면 선택한 마이크 채널을 유지합니다. / In pair mode, moving from a one-input mic to a multichannel device requests inputs 1 and 2. Changing only the output preserves the chosen microphone channel. |
| Windows 마이크 레벨 유지 / Windows mic-level hold | 기본 OFF, 정확히 식별한 선택 WASAPI 공유 입력(일반/Low Latency)만 Windows master level 100으로 보정. 다른 앱과 수동 Windows 조절에도 적용. ASIO/독점/DirectSound/다른 플랫폼/장치 식별 실패 시 비활성화하며 음소거·부스트·내부 게인은 변경하지 않음 / Default OFF, fixed100 correction for the exact opened selected WASAPI shared endpoint (normal/low-latency). Affects other apps and manual Windows changes; unsupported modes/identities disabled. Mute, boost and internal gain unchanged |
| 입력 게인 / Input Gain | 0.0x ~ 2.0x (기본 / default 1.0x). `abs(gain - 1.0f) > 0.001f`일 때만 SIMD 적용 / SIMD applied only when gain differs from 1.0 |
| 샘플레이트 / Sample Rate | 장치 지원 범위 (일반적 44.1kHz ~ 192kHz) / Device-supported range (typically 44.1kHz ~ 192kHz) |
| 버퍼 크기 / Buffer Size | 장치 지원 범위. 자동 폴백: 장치가 요청 크기를 거부하면 가장 가까운 지원 크기 선택 후 NotificationBar 알림 / Device-supported range. Auto-fallback: if device rejects requested size, selects closest supported size and shows NotificationBar alert |

마이크 레벨 유지의 장치별 선택은 설정·전체 백업에 포함되고 체인 전용 슬롯은
기존 선택을 유지합니다. 연결 해제·전환 시 이전 연결의 보정을 중지하며 다른
마이크에 자동 적용하지 않습니다. OFF/종료 시 과거 레벨을 복원하지 않습니다.
100은 드라이버의 최대값으로 0 dB를 보장하지 않습니다. 사용법은
[마이크 레벨 유지](USER_GUIDE.md#windows-mic-level-hold)를 참조하세요.

Mic-level choices persist per endpoint in settings/full backups; chain-only
slots preserve them. Disconnect/switch stops the old binding without opting
in another microphone. OFF/shutdown stops correction without restoring a stale
level. Scalar100 is the driver maximum, not guaranteed 0 dB. See the linked guide.

#### 4.1.2 오디오 콜백 처리 흐름 / Audio Callback Processing Flow
```
1. ScopedNoDenormals 적용 (비정규 부동소수점 방지) / Apply ScopedNoDenormals (prevent denormal floats)
2. 입력 L/R 미터는 4콜백마다 채널 변환 전 캡처 신호에 입력 게인·뮤트를 반영 / Meter captured inputs every fourth callback before routing, accounting for gain and input mute.
3. 단일 입력 캡처는 선택한 채널을 내부 L/R에 복제 / Single-channel capture copies the chosen input to both internal channels.
   입력 쌍 + Mono는 두 입력의 평균을 복제하며 한 입력만 있으면 그대로 복제 / In pair mode, Mono duplicates the average of two inputs or the sole available input at unity.
   입력 쌍 + Stereo는 활성 입력을 순서대로 L/R에 배치 / In pair mode, Stereo maps up to two active inputs to L/R in order.
4. 사전 할당 버퍼에 입력 게인과 입력 뮤트 적용 / Apply input gain and input mute in the preallocated buffer.
5. 변환 후 내부 채널 0의 선형 RMS를 4콜백마다 계산 / Measure linear RMS on internal channel 0 after routing every fourth callback.
6. VST 체인 processBlock() 통과 (SEH crash guard: Windows `__try/__except`, 기타 `try/catch`)
   / Pass through VST chain processBlock() (SEH crash guard: Windows `__try/__except`, others `try/catch`)
   - 예외 발생 시: 버퍼 클리어, `chainCrashed_` 플래그 설정, 이후 모든 콜백 무음 출력
     / On exception: clear buffer, set `chainCrashed_` flag, silent output for all subsequent callbacks
   - 메시지 스레드에서 지연 알림 (NotificationBar) / Deferred notification from message thread (NotificationBar)
7. Global Safety Guard 적용 + Safety Volume 최종 트림 (legacy API/action name: SafetyLimiter, zero-latency sample-peak guard + instant attack + hard ceiling clamp / 50ms release) / Apply Global Safety Guard + Safety Volume final trim (legacy API/action name: SafetyLimiter, zero-latency sample-peak guard + instant attack + hard ceiling clamp / 50ms release)
8. AudioRecorder에 RT-safe try-lock 쓰기 (녹음 중일 때, teardown 경합 시 drop) / RT-safe try-lock write to AudioRecorder (drop during teardown contention)
9. SharedMemWriter에 IPC 쓰기 (IPC 활성화 시) / IPC write to SharedMemWriter (when IPC enabled)
10. OutputRouter → 모니터 출력 (별도 shared-mode 장치) / OutputRouter → monitor output (separate shared-mode device)
11. 메인 출력 볼륨·뮤트를 적용해 활성 출력으로 복사 / Apply main volume and mute while copying to active output channels.
12. 보호 처리 후 경로별 볼륨·뮤트 적용 전의 L/R RMS 측정 / Meter the protected L/R signal before destination volume and mute.
```

#### 4.1.3 출력 경로 (3가지 + 녹음) / Output Paths (3 + Recording)

3가지 출력 경로는 **독립적으로 켜고 끌 수 있다**. 별도 볼륨은 Main/Monitor에 제공하며 IPC는 최종 처리 음성을 그대로 전달한다. OUT/MON/VST 버튼 또는 외부 제어로 경로를 제어하고, VST는 연결된 Receiver 전체 송신을 제어한다. 각 Receiver의 로컬 Mute는 해당 수신기에만 적용된다. Panic Mute(Ctrl+Shift+M)는 전체 출력을 차단하고 활성 녹음을 중지하며, 해제 시 이전 ON/OFF 상태를 복원한다(녹음은 자동 재시작하지 않음). 패닉 중에는 대부분의 액션이 차단되며 Input Mute/XRun Reset/Safety Guard(legacy SafetyLimiter names)/AutoProcessorsAdd는 유지보수·준비 용도로 허용된다.

All 3 output paths can be **independently toggled**. Main and Monitor have separate volume controls; IPC carries the final processed signal unchanged. OUT/MON/VST or external controls select the paths; VST controls transmission to every Receiver, while each Receiver's local Mute affects only itself. Panic Mute (Ctrl+Shift+M) kills all outputs and stops active recording; previous ON/OFF states restore on unmute (recording does not auto-restart). During panic, most actions are blocked; Input Mute/XRun Reset/Safety Guard controls (legacy SafetyLimiter names)/AutoProcessorsAdd remain allowed.

| 경로 / Path | 설명 / Description | 기술 / Technology | 제어 / Control |
|------|------|------|------|
| **Main Output** | 메인 출력 (스피커/가상 케이블) / Main output (speakers/virtual cable) | AudioSettings의 Output 장치에 직접 쓰기. WASAPI/ASIO 모두 지원 / Direct write to AudioSettings Output device. Both WASAPI/ASIO supported | OUT 버튼, ToggleMute, SetVolume |
| **Monitor Output** | 헤드폰 모니터링 (자기 목소리 확인) / Headphone monitoring (hear your own voice) | 별도 shared-mode AudioDeviceManager (Windows: WASAPI, macOS: CoreAudio, Linux: ALSA) + lock-free AudioRingBuffer (8192 프레임, 스테레오, power-of-2) + low-watermark priming + adaptive PLL fractional playback + emergency trim fallback / Separate shared-mode AudioDeviceManager + lock-free AudioRingBuffer (8192 frames, stereo, power-of-2) + low-watermark priming + adaptive PLL fractional playback + emergency trim fallback | MON 버튼, MonitorToggle, SetVolume |
| **IPC Output** | OBS/DAW용 DirectPipe Receiver / Receiver for OBS/DAWs | `Local\\DirectPipeAudioFanOutV1`: 독립 큐 최대 8개. `Local\\DirectPipeAudio`: 구형 Receiver 1개용 별도 호환 큐. 인터리브 float, POSIX 0600 / Eight independent FanOut queues plus one separate legacy queue; interleaved float, POSIX permissions 0600 | VST 버튼, IpcToggle (전체 송신 / all transmission); Receiver 로컬 Mute / local Mute |
| **Recording** | WAV 녹음 (VST 체인, Safety Guard, Safety Volume 이후) / WAV recording (after VST chain, Safety Guard, and Safety Volume) | AudioRecorder, ThreadedWriter, RT try-lock/drop during teardown | REC 버튼, RecordingToggle |

#### 4.1.4 오디오 최적화 / Audio Optimizations
| 최적화 / Optimization | 상세 / Details |
|--------|------|
| 타이머 해상도 / Timer Resolution | Windows: `timeBeginPeriod(1)` — 1ms (종료 시 `timeEndPeriod(1)` 복원 / restored on shutdown). macOS/Linux: platform timer APIs |
| 비정규 방지 / Denormal Prevention | `ScopedNoDenormals` — 매 콜백마다 적용 / applied every callback |
| Power Throttling | Windows: Intel 하이브리드 CPU E-코어 할당 방지 (시작 시 비활성화) / Prevents Intel hybrid CPU E-core assignment (disabled at startup). macOS/Linux: N/A |
| RMS 데시메이션 / RMS Decimation | `rmsDecimationCounter_` — 4콜백마다 1회 계산 (CPU 절약) / calculated every 4th callback (CPU savings) |
| 뮤트 처리 / Mute | 패닉 뮤트는 VST 처리를 건너뜁니다. 입력 뮤트는 체인에 무음을 보내 잔향이 자연스럽게 사라집니다. / Panic mute skips the chain. Input mute feeds silence into the chain so effects can decay. |
| 워크버퍼 / Work Buffer | 장치를 시작할 때 활성 입력·출력 채널 수에 맞춰 최소 8채널을 미리 할당합니다. / On device start, `workBuffer_` is sized to the larger active channel count, with a minimum of eight channels. |
| 프로세스 우선순위 / Process Priority | `HIGH_PRIORITY_CLASS` |
| MMCSS 스레드 등록 / MMCSS Thread Registration | Windows: 메인 오디오 콜백 스레드는 "Pro Audio" MMCSS에 AVRT_PRIORITY_CRITICAL로 등록 (WASAPI + ASIO 모두), 별도 monitor callback은 AVRT_PRIORITY_NORMAL로 등록해 main OUT을 선점하지 않음 / Registers the main audio callback thread to "Pro Audio" MMCSS at AVRT_PRIORITY_CRITICAL (both WASAPI + ASIO), while the separate monitor callback uses AVRT_PRIORITY_NORMAL so it does not preempt main OUT. MMCSS 함수 포인터는 `audioDeviceAboutToStart`에서 캐시한 뒤 release/acquire 순서로 RT 콜백에 공개 / MMCSS function pointers are cached in `audioDeviceAboutToStart`, then published to the RT callback with release/acquire ordering. `AvRevertMmThreadCharacteristics`는 Windows API 계약에 맞게 등록한 동일 콜백 스레드에서만 호출 / `AvRevertMmThreadCharacteristics` is called only from the same callback thread that registered the task, matching the Windows API contract. |
| IPC 이벤트 최적화 / IPC Event Optimization | `SetEvent` 시그널을 데이터 기록 시에만 발생 (불필요한 커널 호출 감소) / `SetEvent` signal only fired on data write (reduces unnecessary kernel calls) |
| 콜백 오버런 감지 / Callback Overrun Detection | LatencyMonitor: 처리 시간이 버퍼 주기를 초과하면 카운트 / counts when processing time exceeds buffer period (`getCallbackOverrunCount()`) |

#### 4.1.5 장치 자동 재연결 / Device Auto-Reconnection
| 항목 / Item | 상세 / Details |
|------|------|
| 감지 방식 / Detection Method | 이중 메커니즘: (1) `ChangeListener` 즉시 감지(장치 목록 변경 시 쿨다운 우회) + (2) 3초 타이머 폴링 (`checkReconnection`) / Dual mechanism: (1) `ChangeListener` immediate detection (bypasses cooldown on device-list changes) + (2) 3s timer polling (`checkReconnection`) |
| 의도 추적 / Intent Tracking | `desiredDeviceType_` / `desiredInputDevice_` / `desiredOutputDevice_`를 같은 SpinLock으로 보호하고 독립 권위 target으로 저장. 재부팅/시작 시 이 세 값을 복원하며 특정 장치명은 고정하지 않음 / protects driver/input/output targets with the same SpinLock and restores them independently; no device name is hard-coded |
| 폴백 보호 / Fallback Protection | 실제 loss가 먼저 보고된 경우에만 desired target과 다른 시작을 자동 폴백으로 처리한다. 선행 loss가 없는 유효한 시작은 v4.2.0과 같이 실제 기본 경로를 채택한다. `intentionalChange_`와 deferred generation은 intentional transaction 및 이후 설정 복원/수동 선택을 stale callback이 덮어쓰지 못하게 한다 / A desired-target mismatch is automatic fallback only after a real loss was published. A valid start with no preceding loss adopts the actual default route, matching v4.2.0. `intentionalChange_` and deferred generations keep stale callbacks from overwriting intentional transactions, later settings restores, or manual selections |
| 재연결 로직 / Reconnection Logic | `attemptReconnection()`은 장치 목록을 다시 읽고 저장한 샘플레이트·버퍼·채널을 요청합니다. 스트림 실행 여부, 유효한 샘플레이트·버퍼, 실제 활성 채널과 선택한 경로를 확인한 뒤 복구를 알립니다. / Rescan and request the saved rate, buffer and channels. Confirm a running stream, valid rate and buffer, and matching active channels before reporting recovery. |
| 채널 복원 / Channel recovery | 연결이 늦은 입력은 저장한 캡처 모드와 채널을 함께 복원합니다. 입력 쌍이나 출력은 필요할 때 드라이버 기본 채널로 재시도할 수 있습니다. 지정한 단일 입력은 다른 단자로 대체하지 않습니다. / Restore the saved mode and channels together when a device arrives late. Pair capture and output recovery can retry driver defaults. An explicit single input must match the selected socket. |
| 쿨다운 / Cooldown | `reconnectCooldown_` (30Hz 타이머 틱 / 30Hz timer ticks) |
| 알림 / Notification | 연결 끊김 시 경고(주황), 재연결 시 정보(보라) NotificationBar 표시 / Warning (orange) on disconnect, Info (purple) on reconnect in NotificationBar |
| 방향별 감지 / Per-Direction Detection | `inputDeviceLost_`: 입력 장치 분실 시 오디오 콜백에서 입력 무음 처리 (폴백 마이크 방지) / silences input in audio callback on input device loss (prevents fallback mic). `outputAutoMuted_`: 출력 장치 분실 시 자동 뮤트, 복원 시 자동 해제 / auto-mutes on output device loss, auto-unmutes on restore. 수동 선택/Output None은 해당 방향만 해제하고 aggregate `deviceLost_`를 다시 계산하며, 반대 방향 복구가 남으면 timer 재예약 / Manual selection/Output None clears only the matching direction, recomputes aggregate `deviceLost_`, and re-arms the timer if opposite-direction recovery remains |
| 재연결 실패 / Reconnection Failure | `reconnectMissCount_`: 5회 연속 실패(~15초) 후에도 크로스 드라이버 stale name 상황에서만 현재 드라이버 장치를 수락하고, 시작 복원/입력 손실/출력 자동 뮤트가 명시 대상 대기 중이면 폴백을 수락하지 않음 / after 5 consecutive failures (~15s), accepts current driver device only for stale cross-driver names. Startup restore, input loss, and output auto-mute keep waiting for the explicit target instead of accepting fallback |
| 드라이버 전환 복원 / Driver Switch Restore | `DriverTypeSnapshot`은 드라이버별 장치·샘플레이트·버퍼·채널과 단일 입력 설정 및 출력 None 여부를 보존합니다. 프리셋의 `inputChannelMask`·`outputChannelMask`에는 채널 인덱스 배열을 저장합니다. / Per-driver snapshots retain devices, rate, buffer size, channels, capture mode and Output None. Presets store channel masks as index arrays, including noncontiguous ASIO routes. |
| 모니터 독립 / Monitor Independence | 모니터 장치는 retry 가능한 장치 lost만 별도 패턴으로 독립 재연결 / Monitor device reconnects independently only for retryable device loss (`monitorLost_` + own cooldown); sample-rate mismatch stays paused |

#### 4.1.6 XRun 모니터링 / XRun Monitoring
| 항목 / Item | 상세 / Details |
|------|------|
| 윈도우 / Window | 60초 롤링 / 60-second rolling. 순환 버퍼 / circular buffer `xrunHistory_[60]` (1초당 1슬롯 / 1 slot per second) |
| 스레드 안전 / Thread Safety | `xrunResetRequested_` atomic 플래그로 장치 스레드 → 메시지 스레드 신호 / atomic flag signals from device thread → message thread |
| 표시 / Display | 상태 바에 카운트 표시. > 0이면 빨간색 하이라이트 / Count shown in status bar. Red highlight when > 0 |
| 비지원 / Unsupported | 장치가 XRun 지원 안 하면 -1 반환 / Returns -1 if device doesn't support XRun |

#### 4.1.7 레이턴시 모니터 / Latency Monitor
| 측정값 / Metric | 설명 / Description |
|--------|------|
| `inputLatencyMs_` | 드라이버 보고 입력 지연, 미보고 시 1버퍼 대체 / Driver-reported input latency, one-buffer fallback when unreported |
| `processingTimeMs_` | 전체 콜백 실행시간 진단 (단조 시계 델타, 총 지연에는 미합산) / Full callback execution diagnostic (monotonic-clock delta, not added to path latency) |
| `outputLatencyMs_` | 드라이버 보고 출력 지연, 미보고 시 1버퍼 대체 / Driver-reported output latency, one-buffer fallback when unreported |
| `cpuUsage_` | 콜백 시간 대비 처리 비율 (%) / Processing ratio relative to callback time (%) |
| 스무딩 / Smoothing | 지수 이동 평균 / Exponential moving average, `kSmoothingFactor = 0.1` |
| 사용자용 총 추정값 / User-facing total estimate | 드라이버 보고 입력 + 출력 지연 + 활성 그래프 보고 PDC / Driver-reported input + output latency + active-graph reported PDC |
| 제외 / Excluded | 하드웨어 루프백 실측, Receiver/OBS 버퍼 / Hardware loopback measurement and Receiver/OBS buffering |

#### 4.1.8 Global Safety Guard (legacy SafetyLimiter names)
| 항목 / Item | 상세 / Details |
|------|------|
| 타입 / Type | 전역 샘플-피크 Safety Guard (zero-latency runtime + hard ceiling clamp) / Global sample-peak Safety Guard (zero-latency runtime + hard ceiling clamp) |
| 위치 / Position | VST 체인 이후, Safety Volume 및 Recording/IPC/Monitor/Output 이전 / After VST chain, before Safety Volume and Recording/IPC/Monitor/Output |
| Look-ahead | 없음 (global stage는 zero-latency) / None (zero-latency in global stage) |
| Attack | 즉시(instant, target gain 하강 시) / Instant (when target gain drops) |
| Release | 50ms |
| Ceiling 범위 / Ceiling Range | -6.0 ~ 0.0 dBFS (기본값 / default: -0.3 dBFS) |
| 파라미터 / Parameters | `enabled` (atomic, 기본 / default true), `ceilingdB` (atomic), `safetyHeadroomEnabled` (atomic, default true), `safetyHeadroomdB` (atomic, default -0.3) |
| UI | PluginChainEditor: Safety Guard 토글 + ceiling 슬라이더 + Safety Volume 토글 + Safety Volume 슬라이더. 상태 바 [LIM] 표시 / Safety Guard toggle + ceiling slider + Safety Volume toggle + Safety Volume slider. Status bar [LIM] indicator |
| GR 피드백 / GR Feedback | atomic으로 UI에 전달 / Delivered to UI via atomic |

#### 4.1.9 Plugin Latency Data (PDC)
| 항목 / Item | 상세 / Details |
|------|------|
| 소스 / Source | `VSTChain::getPluginLatencies()` + `getTotalChainPDC()` — chainLock_ 하에서 각 플러그인의 PDC 조회 / queries each plugin's PDC under chainLock_ |
| UI | 별도 per-plugin/chain 행은 표시하지 않고 활성 chain PDC를 하단 상태바 총 추정 레이턴시에 포함 / No separate per-plugin/chain row; active chain PDC is folded into the bottom status-bar total estimate |
| 그래프 / Graph | AudioProcessorGraph가 활성 경로의 PDC를 추적하며 바이패스된 노드는 경로에서 제외 / AudioProcessorGraph tracks active-path PDC; bypassed nodes are excluded |
| 상태 전파 / State Propagation | `latency_ms`는 PDC 포함 총 추정값. `plugins[].latency_samples`, `chain_pdc_samples`, `chain_pdc_ms`는 세부값 / `latency_ms` is the PDC-inclusive total estimate; plugin and chain PDC fields provide the breakdown |

#### 4.1.10 Built-in Processors

4.5.6: [NoiseRemover (DSP)](DSP_NOISE_REMOVAL.md) opens in Simple with Auto and Learn, native 8-192 kHz processing and exact N-sample latency. Its editor plots actual input/estimated noise and applied gain, using bounded coherent telemetry with no extra audio delay. Existing RNNoise/AUTO behavior is retained. Publication and acceptance evidence remain in the release verification record.

Auto를 처음 만들거나 초기화하면 LiveTrack RNNoise v1.0.0 내장 엔진과 원본 편집 화면을 사용합니다. 수동으로 추가한 VST3와 설정은 서로 독립적입니다. DPWIM은 직접 추가할 때만 들어갑니다. 저장된 Auto 체인은 그대로 불러옵니다. NoiseRemover (DSP)도 수동으로 추가합니다.

New and reset Auto chains use the embedded LiveTrack RNNoise v1.0.0 engine with its original editor. The manual VST3 keeps separate settings. DPWIM is manual only. Saved Auto chains keep their original effects. NoiseRemover (DSP) remains a manual effect.

| 프로세서 / Processor | 클래스 / Class | 상세 / Details |
|---------|--------|------|
| **NoiseRemover (DSP)** | `BuiltinNoiseRemovalDSP` | 수동 전용 / Manual-only, excluded from AUTO. Native STFT/Wiener, Auto (adaptive by default on Add) or Learn (fixed). Reduction 0–24 dB (default 12 dB); exact N-sample delay and completed-profile persistence described below. |
| **Filter** | `BuiltinFilter` | HPF (기본 ON, 60Hz / default ON, 60Hz) + LPF (기본 OFF, 16kHz / default OFF, 16kHz). 범위 / Range: HPF 20-300Hz, LPF 4k-20kHz. IIR 필터 / IIR filters, atomic 파라미터 / atomic parameters. `isBusesLayoutSupported`: mono + stereo. `getLatencySamples()` = 0 |
| **Noise Removal** | `BuiltinNoiseRemoval` | RNNoise AI 기반 노이즈 제거 / RNNoise AI-based noise removal. 480-sample FIFO priming + 960-sample RNNoise intrinsic delay = 1440 samples (30 ms at 48 kHz). 8-192 kHz via internal low-pass conversion; native 48 kHz retains the original path. 듀얼 모노 / Dual mono (2 RNNoise 인스턴스 / instances). x32767 스케일링 전처리, /32767 후처리 / x32767 scaling before, /32767 after. 2-pass FIFO (in-place 버퍼 안전 / in-place buffer safety). 링 버퍼 출력 FIFO (modulo wrapping). 게이트 초기 / Gate starts CLOSED (0.0), 5프레임 워밍업 / 5-frame warmup. VAD 게이트 홀드 타임 / VAD gate hold time 300ms (`holdSamples_`, 내부 48 kHz 기준 / internal 48 kHz timing). 게이트 스무딩 / Gate smoothing 20ms (`gateSmooth_`, 내부 48 kHz 기준 / internal 48 kHz timing). `getLatencySamples()` = 1440 at native 48 kHz; other rates include host-rate FIFO and conversion latency. VAD 임계값 / VAD thresholds: Light 0.50, Standard 0.70 (기본값 / default), Aggressive 0.90 |
| **Auto Gain** | `BuiltinAutoGain` | LUFS 기반 AGC / LUFS-based AGC (WebRTC-inspired dual-envelope). Target LUFS -15.0 기본 / default (범위 / range -24~-6, 내부적으로 -6dB 오프셋 적용하여 오픈루프 오버슈트 보정 / internal -6dB offset for open-loop overshoot compensation). Low Correct 0.50 기본 / default (hold↔full correction 블렌드, 부스트 / blend, boost). High Correct 0.90 기본 / default (hold↔full correction 블렌드, 컷 / blend, cut). Max Gain 22 dB 기본 / default. ITU-R BS.1770 K-weighting 사이드체인 / sidechain (copy, 실제 오디오 미적용 / not applied to actual audio). Dual-envelope level detection: fast envelope (~10ms attack, ~200ms release) + slow LUFS window (0.4s EBU Momentary), effective = max(fast, slow). Direct gain computation (IIR gain envelope 없음 / none), per-block linear ramp으로 click-free 전환 / for click-free transitions. Freeze Level -45 dBFS (per-block RMS, NOT LUFS): freeze 시 현재 게인 유지 / holds current gain on freeze (0dB 리셋 아님 / NOT reset to 0dB), -65 dBFS 미만 시 바이패스 / bypassed below -65 dBFS. Incremental `runningSquareSum_` (O(blockSize)). lowCorr/hiCorr = hold↔full correction 블렌드 비율 (엔벨로프 속도 아님) / blend ratio between hold and full correction (NOT envelope speed). Fixed post limiter: limiter ceiling only user-facing (default -1.0 dBTP), fixed internal lookahead 1ms + release 50ms, constant latency path, final hard clamp. |

**[Auto] 버튼 / [Auto] Button**: 입력 게인 슬라이더 옆 특수 프리셋 슬롯 (A-E 바와 별도 위치, 인덱스 5 `PresetSlotBar::kAutoSlotIndex`). 활성 시 초록색 (green when active). 첫 클릭 시 Filter + LiveTrack RNNoise + Auto Gain 기본 체인 생성, 이후 마지막 저장 상태 로드. 우클릭 → Reset to Defaults. Auto Gain 내부에는 고정 post limiter가 포함됩니다.

Special preset slot next to input gain slider (separate from A-E bar, index 5 `PresetSlotBar::kAutoSlotIndex`). Green when active. First click creates default chain (Filter + LiveTrack RNNoise + Auto Gain), subsequent clicks load last saved state. Right-click → Reset to Defaults. Auto Gain includes a fixed post limiter internally.

**NoiseRemover (DSP), manual only:** `builtin_noise_removal_dsp` is a separate
processor/preset/API type. Fresh additions start in Auto. The editor always
opens in Simple. Learn captures background noise from Start Learning to
Finish Learning with no time limit. Switching to Auto or closing before
Finish cancels a capture. Missing or incompatible saved estimates require
relearning at the current rate and FFT size. Advanced exposes reduction,
sensitivity, Auto tracking speed, voice and transient protection, frequency
limits, per-channel metering and a momentary Noise Only audition. The mode,
sliders and last completed manual estimate persist. Auto estimates, audition
and incomplete captures do not. Earlier presets retain their saved mode.

Native rates are finite 8–192 kHz, with no resampling. FFT size N is the smallest
power of two at least rate/187.5, bounded to 64–1024; actual/reported delay is N
samples in both modes, including learning, missing profile and Reduction 0 dB.
At 48 kHz this is 256 samples / 5.333 ms; at 44.1 kHz, 256 / 5.805 ms.
Unsupported/unprepared/released states pass through with inactive status and zero
DSP delay. Other processors, devices and Receiver buffering add separate delay.

The Advanced view selects L/Mono or R and plots input power (blue, including voice),
estimated noise (orange, frozen after Learn) and applied reduction (purple).
It uses actual cached FFT/profile/gain snapshots, labels Hz/bin and omits DC from
the log-frequency display; low-frequency space below the first resolved bin is
shaded. Stale curves expire after 750 ms. Viewing adds no FFT, queue or audio
latency. Statistical tracking can damage weak/sustained voice; software tests do
not establish vocal quality or real-device acceptance. See the [DSP guide](DSP_NOISE_REMOVAL.md).

**Auto 프리셋 슬롯 / Auto Preset Slot**: 6번째 프리셋 슬롯 (인덱스 5). 이름 변경 불가, Next/Previous 사이클에서 제외. Reset 시 Filter + LiveTrack RNNoise + Auto Gain 기본값 복원. Factory Reset 시 Auto 슬롯도 포함 삭제 (`slot_Auto.dppreset` 와일드카드 삭제, 메시지 "(A-E + Auto)").

6th preset slot (index 5). Cannot be renamed, excluded from Next/Previous cycling. Reset restores Filter + LiveTrack RNNoise + Auto Gain defaults. Factory Reset also deletes the Auto slot (`slot_Auto.dppreset` wildcard deletion, message "(A-E + Auto)").

---

**+ Add Plugin → Built-in** exposes the original LiveTrack RNNoise v1.0.0 VST3 on Windows x64, Linux x64 and Apple Silicon running macOS 13 or later. Windows x64 also includes DPWIM v0.3.5. Open the original editors with **Edit**. Auto stores its native processor as `auto_livetrack_rnnoise`. Save manual instances as `builtin_livetrack_rnnoise` and `builtin_dpwim`. A saved external `vst` retains its own identity and path. [DPWIM setup](DPWIM_WINDOWS_SETUP.md).

### 4.2 VST 호스팅 / VST Hosting

#### 4.2.1 플러그인 지원 / Plugin Support
| 항목 / Item | 상세 / Details |
|------|------|
| 포맷 / Format | VST2 (SDK 포함 빌드 / builds with SDK), VST3, AU (macOS) |
| 스캐너 / Scanner | 전체 스캔은 검사할 모듈이 32개 미만이면 자식 프로세스 1개, 32개 이상이면 2개로 나눠 검사 / A full scan probes eligible modules in one worker below 32 modules and two workers at 32 or more. |
| 크래시 복구 / Crash recovery | 검사 중 종료된 프로세스의 기록으로 해당 파일을 식별해 건너뛴다. `Skipped files`에서 파일 하나만 재검사 가능 / A worker records the file being probed so a crash can be attributed to that file. Select it under `Skipped files` to retry it individually. |
| 스캔 UI / Scan UI | 실시간 텍스트 필터 + 칼럼 정렬 (이름/벤더/포맷) / Real-time text filter + column sorting (name/vendor/format). 프로그레스 바 / Progress bar |
| 기본 검색 경로 예시 / Default scan examples | Windows `C:\Program Files\VstPlugins`, `C:\Program Files\Common Files\VST`, `C:\Program Files\Common Files\VST3`, 이전 버전의 외부 DPWIM 폴더 / legacy external DPWIM folder. macOS `VST`, `VST3`, `Components` under `/Library/Audio/Plug-Ins` and `~/Library/Audio/Plug-Ins`. Linux `~/.vst`, `~/.vst3` and system VST folders. |
| 폴더 및 취소 / Folders and cancellation | 검색 폴더 변경은 `plugin-folders.xml`에 저장됩니다. 연결이 끊긴 폴더의 기존 항목은 유지하며 취소 시 마지막 완료 목록을 사용합니다. / Store folder overrides in `plugin-folders.xml`, retain offline entries and keep the last completed list on cancellation. |
| 스캔 캐시 / Scan Cache | 일반 스캔은 기존 XML 캐시를 이용해 변경되지 않은 모듈을 재사용하고, 추가·변경·삭제를 반영한다. 호환 캐시가 없거나 `Clear Cache & Rescan`을 누르면 전체 검사 / A normal scan reuses unchanged modules and updates the library for additions, changes and removals. A missing or incompatible cache, or `Clear Cache & Rescan`, triggers a full scan. |
| 스캔 로그 / Scan Log | 설정 폴더의 `scanner-log.txt` / `scanner-log.txt` in the [configuration directory](USER_GUIDE.md#설정-파일-위치--config-file-locations), including `config/` in portable mode. |
| 스캔 타임아웃 / Scan Timeout | 전체 스캔은 작업 프로세스의 진행 기록이 5분간 바뀌지 않으면 중단한다. 증분·폴더·단일 파일 스캔은 프로세스 실행 한 번당 5분 / A full scan times out a worker after five minutes without a progress checkpoint. Incremental, targeted-folder and single-file scans allow five minutes per worker attempt. |

#### 4.2.2 플러그인 체인 에디터 / Plugin Chain Editor
| 기능 / Feature | 상세 / Details |
|------|------|
| 순서 변경 / Reorder | 드래그앤드롭 (자동 그래프 재빌드) / Drag-and-drop (automatic graph rebuild) |
| 바이패스 / Bypass | 개별 플러그인 토글 / Individual plugin toggle |
| GUI 편집 / GUI Edit | 네이티브 플러그인 GUI 윈도우 열기/닫기 / Open/close native plugin GUI window |
| 삭제 / Delete | `callAsync`로 안전한 자기삭제 (UI 스레드 보호) / Safe self-deletion via `callAsync` (UI thread protection) |
| 추가 / Add | 메뉴: 스캐너에서 선택 / 파일에서 직접 추가 / Menu: select from scanner / add directly from file |
| 우클릭 메뉴 / Right-Click Menu | Edit, Bypass, Remove |

#### 4.2.3 플러그인 체인 내부 구조 / Plugin Chain Internal Structure
```
AudioProcessorGraph:
  InputNode → Plugin[0] → Plugin[1] → ... → Plugin[N-1] → OutputNode
```
- `PluginSlot` 구조 / structure: name, path, PluginDescription, bypassed, nodeId, instance 포인터 / pointer
- `chainLock_` (CriticalSection): 모든 체인 접근(읽기+쓰기) 보호 / Protects all chain access (read+write)
- `processBlock`에서는 lock 없이 capacity guard만 사용 / Only capacity guard in `processBlock`, no lock
- `chainLock_` 내부에서 절대 로그 쓰기 금지 (DirectPipeLogger `writeMutex_`와 데드락 방지) / Never write logs inside `chainLock_` (deadlock prevention with DirectPipeLogger `writeMutex_`)
- `onChainChanged` 콜백은 lock 범위 밖에서 호출 / `onChainChanged` callback invoked outside lock scope

#### 4.2.4 프리셋 슬롯 (A-E + Auto) / Preset Slots (A-E + Auto)
| 항목 / Item | 상세 / Details |
|------|------|
| 슬롯 수 / Slot Count | 5개 사용자 슬롯 / 5 user slots (A=0, B=1, C=2, D=3, E=4) + 1개 Auto 슬롯 / 1 Auto slot (인덱스 / index 5, 이름 변경 불가 / cannot rename, Next/Previous 사이클 제외 / excluded from Next/Previous cycling, Reset 시 Filter + LiveTrack RNNoise + Auto Gain 기본값 복원 / Reset restores Filter + LiveTrack RNNoise + Auto Gain defaults) |
| 저장 내용 / Stored Content | VST 체인만 / VST chain only — 플러그인 이름, 경로 / plugin name, path, PluginDescription, 바이패스 상태 / bypass state, 내부 상태(base64 인코딩) / internal state (base64 encoded) |
| 저장 위치 / Storage Location | 앱 데이터 디렉토리 / App data directory `Slots/slot_A.dppreset` ~ `slot_E.dppreset` (Windows: `%AppData%/DirectPipe/`, macOS/Linux: see platform paths above) |
| 전환 속도 / Switch Speed | 프리로드는 재생성 부담을 줄이지만 상태 복원·교체 시간은 플러그인과 시스템에 따라 다름. 고정 시간·무중단 보장 없음 / Preloading avoids construction work; restore/commit duration depends on plugins and system load, with no fixed or gap-free guarantee |
| 전환 방식 / Switch Method | **Keep-Old-Until-Ready** 유지. 준비 중 기존 처리 계속, 실제 상태 복원·교체 전 callback 진입 차단과 진행 callback 배출, 보호 구간 새 callback은 무음 / Keep processing during preparation; scoped admission close/drain protects actual state restore and commit, silencing newly arriving callbacks |
| 프리로드 / Preload | `PluginPreloadCache`: 슬롯 로드 후 백그라운드에서 다른 슬롯 플러그인 미리 로드 / After slot load, preloads other slot plugins in background. SR/BS 변경, 구조 변경(이름/경로/순서) 시 무효화 / Invalidated on SR/BS change or structure change (name/path/order). Cache hit 전 현재 슬롯 파일의 plugin type/name/path와 재검증, 불일치 시 stale cache 폐기 후 async load / Cache hits are revalidated against current slot-file plugin type/name/path; mismatches discard stale cache and fall back to async load. 공유 상태의 per-slot 버전 카운터로 프리로드 중 무효화 경합 방지, 종료 시 제한된 message-thread 대기 후 background cleanup 지속 / Shared-state per-slot version counters prevent invalidation races during preload; shutdown uses bounded message-thread waiting and continues background cleanup if needed |
| 자동 저장 / Auto-Save | 플러그인 에디터 닫을 때 (`onEditorClosed`) 활성 슬롯에 자동 저장 / Auto-saves to active slot when plugin editor closes (`onEditorClosed`) |
| 슬롯 이름 / Slot Naming | 커스텀 이름 지원 / Custom names supported. 표시 / Display: `A\|게임` (파이프 구분자, 최대 8자 + ".." 자동 잘림 / pipe delimiter, max 8 chars + ".." auto-truncation). `.dppreset` JSON `"name"` 필드에 저장 / stored in `"name"` field. StateBroadcaster `slot_names` 배열로 외부 전달 / externally delivered via `slot_names` array |
| 관리 / Management | 우클릭 메뉴 / Right-click menu: Rename, Copy A→B/C/D/E, Delete, Export (.dppreset), Import (.dppreset). 활성 슬롯 Copy 시 라이브 상태 캡처 / Active slot Copy captures live state |
| 보호 / Protection | 빈 체인 저장 방지 / Prevents saving empty chains. `partialLoad_` 부분 로드 감지 / partial load detection. 일반 load·활성 copy/import는 전체 target 준비→slot 파일 commit→단일 staged graph swap 순서이며 실패 시 기존 chain/file/active slot/partial state 보존 / Ordinary loads and active copy/import use complete prepare → slot-file commit → one staged graph swap; failure preserves the old chain, files, active slot, and partial state. `loadingSlot_` 동시 전환 방지 / concurrent switch prevention |
| 점유 캐시 / Occupancy Cache | `slotOccupiedCache_[5]` — 파일시스템 조회 없이 빠른 점유 확인 / Fast occupancy check without filesystem queries (NextPreset 사이클링용 / for NextPreset cycling) |

#### 4.2.5 비동기 체인 로딩 / Async Chain Loading (replaceChainAsync)
| 항목 / Item | 상세 / Details |
|------|------|
| 생성 카운터 / Generation Counter | `asyncGeneration_` (uint32_t atomic) — 호출마다 증가. 이전 요청의 콜백 폐기 / Incremented per call. Discards callbacks from previous requests |
| 백그라운드 스레드 / Background Thread | COM 초기화 후 외부 VST 인스턴스를 준비하며 built-in 요청/상태는 최종 staged 경로에서 처리. 이전 loader join은 worker에 인계 / External VST instances are prepared after COM initialization; built-in requests/state are handled in the final staged path. Prior loader joins are handed to a worker |
| 메시지 스레드 교체 / Message Thread Swap | 모든 target entry 준비·구조 확인 후 `callAsync`에서 explicit bool staged swap. 실패 시 old graph 유지 / Explicit-bool staged swap via `callAsync` only after every target entry and structure are ready; failure keeps the old graph |
| 수명 보호 / Lifetime Protection | `alive_` 플래그 (`shared_ptr<atomic<bool>>`) — callAsync 람다에서 this 접근 전 확인 / `alive_` flag checked before accessing `this` in callAsync lambda |
| 프리로드 경로 / Preload Path | `replaceChainWithPreloaded`: 미리 로드된 인스턴스로 동기 교체 (DLL 로딩 없음) / Synchronous swap with pre-loaded instances (no DLL loading) |

#### 4.2.6 그래프 재빌드 / Graph Rebuild (rebuildGraph)
```
rebuildGraph(bool suspend = true)
1. suspend=true일 때 ScopedProcessingSuspension 진입 (atomic admission 차단 + drain)
   / Enter ScopedProcessingSuspension when suspend=true (close atomic admission and drain)
2. 연결 목록 복사 후 모든 연결 제거 (async → 개별 리빌드 지연)
   / Copy connection list then remove all connections (async → deferred per-connection rebuild)
3. 현재 main bus 채널 수로 입력 → plugin[0] → ... → 출력 연결 (bypassed 스킵)
   / Connect current main buses through active plugins; exclude auxiliary buses
   모노 출력은 다음 stereo 입력/최종 L/R에 복제, stereo 출력은 그대로 유지
   / Fan mono output to both stereo inputs/final L/R; preserve stereo output
   모노 입력은 기존 channel 0 선택 유지 (입력 Mono 모드에서 L/R 평균)
   / Mono inputs retain channel 0; input Mono mode averages L/R before effects
4. 모든 연결은 async, 끝에서 명시적 rebuild() 한 번 (0-output도 갱신)
   / All connections async, then one explicit rebuild(), including zero-output stages
5. scope 종료 시 가장 바깥 suspension이 끝난 뒤 admission 재개
   / Restore admission only after the outer suspension scope exits
```
- `suspend=false`: bypass 토글 시 별도 chain suspension 없이 연결 변경. 기존 노드 우회/tail 절단 의미 유지 / Bypass changes connections without an explicit chain-suspension scope; existing node-routing and tail-cut behavior remain.
- bypassed 플러그인은 그래프 연결에서 제외 (오디오가 우회) / Bypassed plugins excluded from graph connections (audio bypasses them). `node->setBypassed()` + `getBypassParameter()` 동기화와 함께 이중 보호 / dual protection with synchronization

---

### 4.3 모니터 출력 / Monitor Output (MonitorOutput)

#### 구성 / Configuration
| 항목 / Item | 상세 / Details |
|------|------|
| 장치 / Device | 별도 AudioDeviceManager / Separate AudioDeviceManager (Windows: WASAPI, macOS: CoreAudio, Linux: ALSA) (메인 드라이버와 독립 / independent from main driver) |
| 모니터 샘플레이트 / Monitor sample rate | 새 모니터를 열 때 메인 장치에 실제 적용된 샘플레이트를 요청합니다. / A new monitor requests the actual rate negotiated by the main device. |
| 채널 fallback / Channel fallback | 선택한 모니터 장치는 스테레오 출력으로 먼저 열고, 실패하면 driver default 출력 채널로 재시도한다. 단일 출력 장치 지원용이며 스테레오 장치를 모노로 고정하지 않는다 / Opens the selected monitor device as stereo first, then retries driver default output channels. This supports mono-only outputs without forcing stereo devices to mono. |
| 링 버퍼 / Ring Buffer | AudioRingBuffer: 8192 프레임 / frames, 스테레오 / stereo, power-of-2 |
| Drift 보정 / Drift Compensation | adaptive PLL fractional playback으로 정상 drift를 playback ratio 미세 조정으로 흡수. overflow 임박 시에만 capped emergency trim. 부분 underrun은 재생 재개 전 re-prime / Adaptive PLL fractional playback absorbs normal drift with tiny playback-ratio correction. Capped emergency trim is used only near overflow. Partial underruns re-prime before playback resumes |
| 상태 / Status | `VirtualCableStatus` enum: NotConfigured, Active, Error, SampleRateMismatch |

#### 이중 스레드 브릿지 / Dual-Thread Bridge
| 역할 / Role | 스레드 / Thread | 동작 / Behavior |
|------|--------|------|
| 프로듀서 / Producer | 메인 오디오 콜백 (RT) / Main audio callback (RT) | `writeAudio()` → 링 버퍼에 RT-safe 쓰기 / RT-safe write to ring buffer |
| 컨슈머 / Consumer | 모니터 장치 콜백 / Monitor device callback | 링 버퍼 fractional read + linear interpolation → shared-mode 출력, near-overflow 시에만 emergency trim / Fractional ring-buffer read + linear interpolation → shared-mode output, emergency trim only near overflow |

#### 폴백 보호 / Fallback Protection
- `audioDeviceAboutToStart`에서 실제 장치명 vs desired 비교 / Compares actual device name vs desired in `audioDeviceAboutToStart`
- JUCE 자동 폴백 감지 시: Error 상태 설정, callAsync로 장치 닫기 / On JUCE auto-fallback detection: set Error state, close device via callAsync
- SR 불일치: `SampleRateMismatch` 상태, 링 버퍼 리셋, one-shot NotificationBar 경고, 재연결 루프 중지 / SR mismatch: `SampleRateMismatch` state, ring buffer reset, one-shot NotificationBar warning, reconnect loop stopped

#### 재연결 / Reconnection
- `monitorLost_` atomic 플래그는 retry 가능한 error/external stopped 이벤트에서 설정 / `monitorLost_` atomic flag is set for retryable error/external stopped events
- 내부 `shutdown()`/재초기화 callback은 intentional teardown guard로 lost 처리하지 않음 / Internal shutdown/reinitialization callbacks are ignored by an intentional teardown guard
- retry 가능한 lost만 3초 타이머 로직으로 재연결 시도, `SampleRateMismatch`는 설정 변경 전까지 중지 / Only retryable loss uses 3-second timer polling; `SampleRateMismatch` stays paused until configuration changes
- `actualSampleRate_` / `actualBufferSize_` 표시용 (shutdown 시 0으로 리셋) / For display purposes (reset to 0 on shutdown)

#### 레이턴시 계산 / Latency Calculation
```
레이턴시(ms) = (버퍼크기 / 샘플레이트) × 1000
Latency(ms) = (bufferSize / sampleRate) × 1000
```

---

### 4.4 AudioRingBuffer (Lock-Free 스레드 브릿지 / Lock-Free Thread Bridge)

| 항목 / Item | 상세 / Details |
|------|------|
| 구조 / Structure | 채널별 float 벡터 + atomic uint64 read/write 포지션 / Per-channel float vectors + atomic uint64 read/write positions |
| 정렬 / Alignment | `alignas(64)` — 캐시 라인 정렬로 false sharing 방지 / Cache-line aligned to prevent false sharing |
| 용량 / Capacity | 반드시 power-of-2 (assertion 강제) / Must be power-of-2 (assertion enforced). mask = capacity - 1 |
| 쓰기 / Write | relaxed load writePos, acquire load readPos → 채널별 복사 + wrap-around / per-channel copy + wrap-around → release store writePos |
| 읽기 / Read | relaxed load readPos, acquire load writePos → 채널별 복사 + wrap-around / per-channel copy + wrap-around → release store readPos |
| Mono→Stereo | 채널 0을 채널 1에 자동 복제 / Automatically duplicates channel 0 to channel 1 |
| reset() | read/write 포지션 0, 모든 채널 데이터 0.0f 초기화 / read/write positions to 0, all channel data initialized to 0.0f |

---

### 4.5 외부 제어 시스템 / External Control System

#### 통합 아키텍처 / Unified Architecture
```
핫키 / MIDI / WebSocket / HTTP → ControlManager → ActionDispatcher
Hotkey / MIDI / WebSocket / HTTP → ControlManager → ActionDispatcher
  → VSTChain (바이패스/bypass), OutputRouter (볼륨/volume), PresetManager (슬롯 전환/slot switching)
  → StateBroadcaster → WebSocket/HTTP 클라이언트에 상태 전파 / state propagation to WebSocket/HTTP clients
```
- **ActionDispatcher**: 메시지 스레드 전달 보장 / Guarantees message-thread delivery. 오프스레드 호출 시 `callAsync` / `callAsync` for off-thread calls. `alive_` 플래그 수명 보호 / `alive_` flag lifetime protection. 리스너 copy-before-iterate (재진입 안전) / Listener copy-before-iterate (reentrant-safe)
- **StateBroadcaster** — `quickControlHash()`로 감지한 제어 변경은 즉시 전송합니다. `quickTelemetryHash()`로 감지한 측정값만 변경되면 전송 간격은 최소 250ms입니다. / Control changes detected by `quickControlHash()` are sent immediately. Updates triggered only by `quickTelemetryHash()` are at least 250 ms apart.

#### 4.5.2 액션 목록 (19종) / Action List (19 Actions)

| # | Action | 설명 / Description | 파라미터 / Parameters |
|---|--------|------|---------|
| 1 | `PluginBypass` | 특정 플러그인 바이패스 토글 / Toggle bypass for a specific plugin | intParam = 플러그인 인덱스 / plugin index |
| 2 | `MasterBypass` | 전체 VST 체인 바이패스 토글 / Toggle bypass for entire VST chain | — |
| 3 | `SetVolume` | 볼륨 설정 / Set volume | stringParam = "monitor"/"input"/"output", floatParam = 값 / value |
| 4 | `ToggleMute` | 뮤트 토글 / Toggle mute | stringParam = 타겟명 / target name |
| 5 | `LoadPreset` | 프리셋 로드 / Load preset | intParam = 인덱스 / index |
| 6 | `PanicMute` | 패닉 뮤트 (모든 출력 즉시 차단) / Panic mute (instantly kill all outputs) | — |
| 7 | `InputGainAdjust` | 입력 게인 조정 / Adjust input gain | floatParam = 델타 / delta (±1.0) |
| 8 | `NextPreset` | 다음 슬롯으로 순환 / Cycle to next slot | — |
| 9 | `PreviousPreset` | 이전 슬롯으로 순환 / Cycle to previous slot | — |
| 10 | `InputMuteToggle` | 마이크 입력 뮤트 토글 / Toggle mic input mute | — |
| 11 | `SwitchPresetSlot` | 특정 슬롯 전환 / Switch to specific slot | intParam = 0~4 (A~E) |
| 12 | `MonitorToggle` | 모니터 출력 토글 / Toggle monitor output | — |
| 13 | `RecordingToggle` | 녹음 토글 / Toggle recording | — |
| 14 | `SetPluginParameter` | 플러그인 파라미터 설정 / Set plugin parameter | intParam=플러그인 / plugin, intParam2=파라미터 / parameter, floatParam=0.0~1.0 |
| 15 | `IpcToggle` | IPC 출력(DirectPipe Receiver) 토글 / Toggle IPC output (DirectPipe Receiver) | — |
| 16 | `XRunReset` | XRun 카운터 리셋 / Reset XRun counter | — |
| 17 | `SafetyLimiterToggle` | Safety Guard on/off 토글 (legacy action name) / Toggle Safety Guard on/off (legacy action name) | — (패닉 뮤트 가드 없음 / no panic mute guard) |
| 18 | `SetSafetyLimiterCeiling` | Safety Guard ceiling 설정 (legacy action name) / Set Safety Guard ceiling (legacy action name) | floatParam = dB 값 / dB value (-6.0~0.0) (패닉 뮤트 가드 없음 / no panic mute guard) |
| 19 | `AutoProcessorsAdd` | Auto 프로세서 추가 / Add Auto processors (Filter+NR+AGC) | — |

#### 4.5.3 키보드 핫키 / Keyboard Hotkeys

**기본 매핑 (12개) / Default Mappings (12):**
| 핫키 / Hotkey | 액션 / Action | 파라미터 / Parameters |
|------|------|---------|
| Ctrl+Shift+M | PanicMute | — |
| Ctrl+Shift+0 | MasterBypass | — |
| Ctrl+Shift+1~3 | PluginBypass | 인덱스 / Index 0~2 |
| Ctrl+Shift+F6 | InputMuteToggle | — |
| Ctrl+Shift+H | MonitorToggle | — |
| Ctrl+Shift+F1~F5 | SwitchPresetSlot | 0~4 |

**구현 / Implementation:**
- Windows: `RegisterHotKey()` via 숨겨진 메시지 전용 윈도우 / hidden message-only window (`HWND_MESSAGE`). macOS: `CGEventTap` (접근성 권한 필요 / accessibility permission required — 미허용 시 `onError` 콜백으로 사용자 알림 / user notified via `onError` callback if denied). Linux: 스텁 (미지원 / stub, not supported — HotkeyTab에 "unsupported" 메시지 표시 / shows "unsupported" message in HotkeyTab, MIDI/WebSocket/HTTP 대안 안내 / suggests MIDI/WebSocket/HTTP alternatives)
- 앱 최소화/트레이 상태에서도 동작 / Works even when app is minimized/in tray
- 드래그앤드롭으로 순서 재정렬 / Reorder via drag-and-drop (`moveBinding`)
- 인플레이스 키 재할당 / In-place key reassignment (`updateHotkey`)
- 포커스가 있는 편집 화면에서 키 누름 이벤트를 받습니다. 단독 키는 [Use key]로 확인하고 조합은 즉시 저장합니다. [Cancel], Esc 또는 포커스 이동으로 취소합니다. / The focused editor receives key-down events. A single key requires [Use key]. Combinations save immediately. Click [Cancel], press Esc, or leave the window to cancel.
- 변경 중 충돌이나 저장 실패 시 기존 등록을 유지합니다. 시작 시 사용할 수 없는 키에는 ! 표시가 붙고, 다시 저장해도 목록에서 사라지지 않습니다. / A failed edit preserves the previous binding. An unavailable shortcut is marked ! and survives other edits.

#### 4.5.4 MIDI

**바인딩 타입 / Binding Types:**
| 타입 / Type | 동작 / Behavior |
|------|------|
| `Toggle` | CC ≥ 64 → ON, < 64 → OFF (모멘터리 버튼 시뮬레이션 / momentary button simulation) |
| `Momentary` | CC ≥ 64 → 누르는 동안 ON / ON while pressed |
| `Continuous` | CC 0~127 → 파라미터 0.0~1.0 매핑 (페이더, 노브) / parameter 0.0~1.0 mapping (faders, knobs) |
| `NoteOnOff` | Note ON → 토글 / toggle |

**바인딩 구조 / Binding Structure:**
- CC 번호 (-1이면 Note 모드) / CC number (-1 for Note mode)
- Note 번호 (-1이면 CC 모드) / Note number (-1 for CC mode)
- 채널 (0 = 모든 채널, 1~16 = 특정 채널) / Channel (0 = all channels, 1~16 = specific channel)
- 장치명 ("" = 모든 장치) / Device name ("" = all devices)
- 마지막 상태 (토글 메모리) / Last state (toggle memory)

**MIDI Learn:**
- [Learn] 클릭 → 다음 CC 또는 Note 메시지 캡처 / Click [Learn] → captures next CC or Note message
- 플러그인 파라미터 매핑: 3단계 팝업 (플러그인 선택 → 파라미터 선택 → MIDI Learn) / Plugin parameter mapping: 3-step popup (select plugin → select parameter → MIDI Learn)
- [Cancel] 취소 가능 / [Cancel] to abort
- 기본 매핑: 없음 (사용자가 직접 학습) / Default mappings: none (user learns manually)

**바인딩 관리 / Binding Management:**
- `addBinding()` returns `bool` — 동일 CC/채널/장치의 기존 바인딩이 있으면 덮어쓰기(overwrite), 중복 추가 안 함 / overwrites existing binding with same CC/channel/device, no duplicate entries
- `alive_` 플래그 (`shared_ptr<atomic<bool>>`) — 소멸 후 callAsync 콜백 안전 보호 / lifetime safety for callAsync callbacks after destruction
- LearnTimeout (30초) — 타이머 콜백에서 자기 자신을 파괴하지 않도록 callAsync로 지연 정리 / 30-second timeout — deferred cleanup via callAsync to prevent self-destruction from timer callback

**스레드 안전 / Thread Safety:**
- `bindingsMutex_` (std::mutex)로 바인딩 접근 보호 / protects binding access
- `getBindings()`는 복사본 반환 / returns a copy
- `processCC`/`processNote`: lock 내에서 액션 수집 → lock 해제 후 dispatch (데드락 방지) / collect actions under lock → dispatch after lock release (deadlock prevention)

**테스트 API / Test API:**
- `injectTestMessage(MidiMessage)` — HTTP API를 통한 MIDI 하드웨어 없이 테스트 / Test without MIDI hardware via HTTP API

#### 4.5.5 Stream Deck 플러그인 / Stream Deck Plugin

**기본 정보 / Basic Info:**
| 항목 / Item | 상세 / Details |
|------|------|
| SDK | Elgato SDKVersion 3 (@elgato/streamdeck v2.0.1) |
| Node.js | v20+ |
| UUID | `com.directpipe.directpipe` |
| 최소 SD 버전 / Min SD Version | 6.9 |
| 빌드 / Build | Rollup → `bin/plugin.js` |
| 패키징 / Packaging | `streamdeck pack` CLI |

**액션 (10개, 모두 SingletonAction) / Actions (10, all SingletonAction):**

| # | 액션 / Action | UUID | 컨트롤러 / Controller | 상태수 / States | Property Inspector |
|---|------|------|---------|--------|-------------------|
| 1 | Bypass Toggle | `...bypass-toggle` | Keypad | 2 (Bypassed/Active) | bypass-pi.html |
| 2 | Volume Control | `...volume-control` | Keypad + Encoder | 2 (Unmuted/Muted) | volume-pi.html |
| 3 | Preset Switch | `...preset-switch` | Keypad | 1 | preset-pi.html |
| 4 | Monitor Toggle | `...monitor-toggle` | Keypad | 2 (ON/OFF) | 없음 / None |
| 5 | Panic Mute | `...panic-mute` | Keypad | 2 (MUTE/MUTED) | 없음 / None |
| 6 | Recording Toggle | `...recording-toggle` | Keypad | 2 (REC/REC) | 없음 / None |
| 7 | IPC Toggle | `...ipc-toggle` | Keypad | 2 (ON/OFF) | 없음 / None |
| 8 | Performance Monitor | `...performance-monitor` | Keypad + Encoder | 1 | performance-pi.html |
| 9 | Plugin Parameter | `...plugin-param` | Encoder (SD+) | 1 | plugin-param-pi.html |
| 10 | Preset Bar | `...preset-bar` | Encoder (SD+) | 1 | 없음 / None |

**Bypass Toggle 상세 / Details:**
- 숏프레스: 개별 플러그인 바이패스 / Short press: individual plugin bypass (`plugin_bypass`)
- 롱프레스 (500ms): 마스터 바이패스 / Long press (500ms): master bypass (`master_bypass`)
- 설정 / Settings: Plugin # (1-indexed)
- 타이틀 / Title: "{PluginName}\nBypassed" 또는 / or "Active", 빈 슬롯은 / empty slot shows "Slot {N}\nEmpty"

**Volume Control 상세 / Details:**
- 타겟 / Target: input (0~2.0), output (0~1.0), monitor (0~1.0)
- 모드 / Mode: mute, volume_up, volume_down
- 스텝 / Step: 1~25% (기본 / default 5%)
- SD+ 다이얼 / SD+ Dial: 회전=볼륨 조정 / rotation=volume adjust (틱당 / per tick ±0.05), 누르기=뮤트 / press=mute, 롱터치=100% 리셋 / long touch=100% reset
- LCD 표시 / LCD Display: input "x{gain}", output/monitor "{percent}%"
- 쓰로틀 / Throttle: 다이얼 전송 50ms / dial send 50ms, 로컬 오버라이드 억제 300ms / local override suppression 300ms (optimistic local update)

**Preset Switch 상세 / Details:**
- 설정 / Settings: cycle / A / B / C / D / E
- cycle 모드 / cycle mode: `next_preset` 명령 / command
- 슬롯 모드 / slot mode: `switch_preset_slot { slot: 0-4 }`

**Recording Toggle 상세 / Details:**
- 녹음 중: 타이틀에 "REC\n{MM}:{SS}" 표시 / During recording: title shows "REC\n{MM}:{SS}"

**연결 / Connection:**
| 항목 / Item | 상세 / Details |
|------|------|
| WebSocket | `ws://localhost:8765` |
| UDP 디스커버리 / UDP Discovery | 포트 / Port 8767, `127.0.0.1`. 메시지 / Message: `"DIRECTPIPE_READY:<actualPort>"`. 서버 시작 즉시 + 실행 중 2초 주기, 플러그인은 첫 WS 연결 전에 bind / Immediate at server start + every 2 seconds while running; plugin binds before first WS attempt |
| 재연결 / Reconnection | UDP 감지/사용자 액션 시 즉시 재시도 + 일반 연결 해제 후 exponential backoff. 고정 주기 availability polling 없음 / Immediate retry on UDP discovery/user action + exponential backoff after ordinary disconnects. No fixed-interval availability poll |
| 백오프 / Backoff | 초기 / Initial 2초 / 2s, 최대 / Max 10초 / 10s, 배율 / Multiplier 1.5x |
| 명령 처리 / Commands | 새 연결에서 첫 상태를 받기 전의 명령은 버림 / Drop commands until the current socket receives its first state |
| 킵얼라이브 / Keepalive | 15초 간격 ping/pong / 15-second interval ping/pong |

#### 4.5.6 HTTP REST API

| 항목 / Item | 상세 / Details |
|------|------|
| 포트 / Port | 8766 (폴백 / fallback: 8767~8771) |
| 방식 / Method | GET-only |
| CORS | `Access-Control-Allow-Origin: *` |
| 타임아웃 / Timeout | 3초 읽기 타임아웃 / 3-second read timeout |
| 응답 / Response | JSON. 상태 코드 / Status codes: 200/400/404/405 |

**엔드포인트 (23개) / Endpoints (23):**
| 엔드포인트 / Endpoint | 액션 / Action | 파라미터 검증 / Parameter Validation |
|-----------|------|-------------|
| `GET /api/status` | 전체 상태 JSON / Full state JSON | — |
| `GET /api/bypass/master` | 마스터 바이패스 토글 / Master bypass toggle | — |
| `GET /api/bypass/{index}/toggle` | 플러그인 바이패스 토글 / Plugin bypass toggle | index 범위 검증 / index range validation |
| `GET /api/mute/panic` | 패닉 뮤트 / Panic mute | — |
| `GET /api/mute/toggle` | 마스터 뮤트 토글 / Master mute toggle | — |
| `GET /api/volume/{target}/{value}` | 볼륨 설정 / Set volume | target: monitor(0~1)/input(0~2)/output(0~1). 범위 초과 시 400 / 400 on out-of-range |
| `GET /api/xrun/reset` | XRun 카운터 리셋 / Reset XRun counter | ActionDispatcher를 우회해 엔진에 직접 요청 / Direct engine request |
| `GET /api/preset/{index}` | 프리셋 로드 / Load preset | A-E 슬롯 0~4 / A-E slots 0-4. Auto는 `/api/auto/add` 사용 / use `/api/auto/add` for Auto |
| `GET /api/slot/{index}` | 슬롯 전환 / Switch slot | A-E 슬롯 0~4 / A-E slots 0-4. Auto는 `/api/auto/add` 사용 / use `/api/auto/add` for Auto |
| `GET /api/gain/{delta}` | 입력 게인 조정 / Adjust input gain | float 델타 / delta |
| `GET /api/input-mute/toggle` | 입력 뮤트 토글 / Input mute toggle | — |
| `GET /api/monitor/toggle` | 모니터 출력 토글 / Monitor output toggle | — |
| `GET /api/recording/toggle` | 녹음 토글 / Recording toggle | — |
| `GET /api/ipc/toggle` | IPC 출력 토글 / IPC output toggle | — |
| `GET /api/plugins` | 플러그인 목록 조회 / List plugins | — |
| `GET /api/plugin/{idx}/params` | 플러그인 파라미터 목록 조회 / List plugin parameters | index 범위 검증 / index range validation |
| `GET /api/plugin/{pIdx}/param/{paramIdx}/{value}` | 플러그인 파라미터 설정 / Set plugin parameter | 인덱스 + 값(0~1) 범위 검증 / index + value (0~1) range validation |
| `GET /api/perf` | 성능 통계 조회 / Get performance stats | — |
| `GET /api/limiter/toggle` | Safety Guard on/off 토글 (legacy endpoint name) / Safety Guard on/off toggle (legacy endpoint name) | — |
| `GET /api/limiter/ceiling/{value}` | Safety Guard ceiling 설정 (legacy endpoint name) / Set Safety Guard ceiling (legacy endpoint name) | -6.0~0.0 범위 / range |
| `GET /api/auto/add` | Auto 프로세서 추가 / Add Auto processors (Filter+NR+AGC) | — |
| `GET /api/midi/cc/{ch}/{num}/{val}` | MIDI CC 테스트 주입 / MIDI CC test injection | ch:1~16, num:0~127, val:0~127 |
| `GET /api/midi/note/{ch}/{num}/{vel}` | MIDI Note 테스트 주입 / MIDI Note test injection | ch:1~16, num:0~127, vel:0~127 |

**응답 형식 / Response Format:**
```json
// 비동기 변경 수락 / Queued mutation accepted (202)
{"ok": true, "accepted": true, "action": "..."}
// 동기 조회 또는 완료 / Synchronous query or completed operation (200)
{"ok": true, "action": "...", /* 액션별 추가 필드 / additional fields per action */}
// 실패 / Failure
{"error": "설명 / description"}
```

#### 4.5.7 WebSocket 서버 / WebSocket Server

| 항목 / Item | 상세 / Details |
|------|------|
| 포트 / Port | 8765 (폴백 / fallback: 8766~8770) |
| 프로토콜 / Protocol | RFC 6455 (커스텀 SHA-1 핸드셰이크 / custom SHA-1 handshake) |
| 헤더 / Headers | 대소문자 무시 / Case-insensitive (RFC 7230) |
| 연결 준비 / Connection Readiness | HTTP 101 + 초기 상태 전송 완료 후에만 브로드캐스트 대상 / Broadcast-visible only after HTTP 101 and initial state delivery |
| 프레임 제한 / Frame Limit | 1MB |
| 최대 클라이언트 / Max Clients | 32개 / 32 |
| 파라미터 검증 / Parameter Validation | 엄격한 JSON 타입, 유한 숫자, 액션별 범위; 잘못된 메시지는 무시 / Strict JSON types, finite numbers, action-specific ranges; invalid messages ignored |
| 데드 클라이언트 / Dead Clients | `sendFrame` 실패 시 즉시 소켓 종료, accept/broadcast 경로에서 주기적 회수 / Immediate socket close on `sendFrame` failure; periodic reap from accept/broadcast paths |
| 브로드캐스트 / Broadcast | 전용 스레드, 클라이언트별 잠금 후 최신 상태 재조회, `shared_ptr` snapshot, `clientsMutex_` 밖에서 thread join / Dedicated thread, latest-state refresh after per-client lock, `shared_ptr` snapshots, thread join outside `clientsMutex_` |

**수신 명령 (19개) / Incoming Commands (19):**
```json
{"type": "action", "action": "command_name", "params": {/* optional */}}
```

| 명령 | params |
|------|--------|
| `plugin_bypass` | `{"index": 0}` |
| `master_bypass` | — |
| `set_volume` | `{"target": "monitor", "value": 0.75}` |
| `toggle_mute` | `{"target": ""}` |
| `load_preset` | `{"index": 0}` |
| `panic_mute` | `{"muted": true}` (optional, explicit set mode) / optional; omitted = legacy toggle |
| `input_gain` | `{"delta": 1.0}` |
| `switch_preset_slot` | `{"slot": 0}` |
| `input_mute_toggle` | — |
| `next_preset` | — |
| `previous_preset` | — |
| `monitor_toggle` | — |
| `recording_toggle` | — |
| `ipc_toggle` | — |
| `set_plugin_parameter` | `{"pluginIndex": 0, "paramIndex": 2, "value": 0.5}` |
| `xrun_reset` | — |
| `safety_limiter_toggle` | — |
| `set_safety_limiter_ceiling` | `{"value": -0.5}` |
| `auto_processors_add` | — |

**상태 브로드캐스트 (서버 → 클라이언트) / State Broadcast (Server → Client)**

`level_db`는 호환을 위해 유지하는 필드명입니다. 실행 중 값은 채널 변환과 입력 게인·뮤트 적용 후 내부 채널 0의 선형 RMS입니다. 입력 L/R 미터는 변환 전 캡처 채널을 표시합니다.

The legacy `level_db` field reports live linear RMS on internal channel 0. It reflects input routing, gain and input mute. The input L/R meters show captured channels before mapping.

```json
{
  "type": "state",
  "data": {
    "plugins": [{"name": "Plugin 1", "bypass": false, "loaded": true, "type": "vst", "latency_samples": 128}],
    "volumes": {"input": 1.0, "monitor": 1.0, "output": 1.0},
    "master_bypassed": false,
    "muted": false,
    "output_muted": false,
    "input_muted": false,
    "preset": "Default",
    "latency_ms": 22.9,
    "monitor_latency_ms": 32.9,
    "level_db": 0.053,
    "cpu_percent": 5.2,
    "sample_rate": 48000.0,
    "buffer_size": 480,
    "audio_running": true,
    "channel_mode": 2,
    "monitor_enabled": true,
    "active_slot": 0,
    "auto_slot_active": false,
    "slot_names": ["게임", "토크", "", "", "", "Auto"],
    "recording": false,
    "recording_seconds": 0.0,
    "ipc_enabled": true,
    "device_lost": false,
    "monitor_lost": false,
    "xrun_count": 0,
    "chain_pdc_samples": 128,
    "chain_pdc_ms": 2.67,
    "safety_limiter": {"enabled": true, "ceiling_dB": -0.3, "headroom_enabled": true, "headroom_dB": -0.3, "gain_reduction_dB": 0.0, "is_limiting": false}
  }
}
```

---

### 4.6 사용자 인터페이스 / User Interface

#### 4.6.1 메인 윈도우 레이아웃 (800×800 기본) / Main Window Layout (800×800 default)
```
┌─────────────────────────────────────────────────────────┐
│ [좌측 열]                        │ [우측 열]              │
│                                  │                       │
│ ┌─INPUT─────────────────────┐    │ ┌─탭 패널─────────────┐│
│ │ 레벨미터 │ 게인 슬라이더   │    │ │ Audio│Output│       ││
│ │  (40px)  │ (0.0x~2.0x)    │    │ │ Controls│Settings   ││
│ └───────────────────────────┘    │ │                     ││
│                                  │ │ (탭 내용)            ││
│ ┌─VST 체인 에디터───────────┐    │ │                     ││
│ │ [Plugin 1] [Edit][Bp][X]  │    │ │                     ││
│ │ [Plugin 2] [Edit][Bp][X]  │    │ │                     ││
│ │ (드래그앤드롭 순서 변경)    │    │ │                     ││
│ │ [+ Add Plugin] [Scan...]  │    │ │                     ││
│ └───────────────────────────┘    │ │                     ││
│                                  │ │                     ││
│ ┌─프리셋 슬롯───────────────┐    │ │                     ││
│ │ [A] [B] [C] [D] [E]      │    │ │                     ││
│ │ (우클릭: Rename/Copy/Del/  │    │ │                     ││
│ Export/Import)             │    │ │                     ││
│ └───────────────────────────┘    │ │                     ││
│                                  │ │                     ││
│ ┌─뮤트 컨트롤──────────────┐    │ │                     ││
│ │ [OUT] [MON] [VST]        │    │ │                     ││
│ │ [  PANIC MUTE  ]         │    │ │                     ││
│ └───────────────────────────┘    │ └─────────────────────┘│
│                                  │                       │
│ 출력 레벨미터                     │                       │
├─────────────────────────────────────────────────────────┤
│ [레이턴시] [CPU%] [SR/BS/Ch] [포터블] [Created by LiveTrack]│
└─────────────────────────────────────────────────────────┘
```

**프리셋 슬롯 버튼 / Preset Slot Buttons:**
- 5개 TextButton, 4px 간격 / 5 TextButtons, 4px spacing
- 색상: 활성=하이라이트, 점유=채움, 빈=흐림 / Colors: active=highlighted, occupied=filled, empty=dimmed
- 싱글 클릭으로 슬롯 로드 (디바운스 적용) / Single click to load slot (debounced)
- 우클릭 / Right-click: Copy Slot X→Y, Delete Slot

**뮤트 버튼 / Mute Buttons:**
- OUT: 메인 출력 뮤트 / Main output mute
- MON: 모니터 뮤트 / Monitor mute
- VST: IPC 출력 토글 / IPC output toggle
- PANIC MUTE: 패닉 뮤트 (모든 출력 차단 + 컨트롤 잠금) / Panic mute (kill all outputs + lock controls)

#### 4.6.2 Audio 탭 / Audio Tab (AudioSettings)
| UI 요소 / UI Element | 설명 / Description |
|---------|------|
| 드라이버 타입 ComboBox / Driver Type ComboBox | Windows: DirectSound / WASAPI Shared / WASAPI Low Latency / WASAPI Exclusive / ASIO. macOS: CoreAudio. Linux: ALSA / JACK |
| 입력 장치 ComboBox / Input Device ComboBox | 클릭 시 `scanForDevices()` + 목록 재빌드 / `scanForDevices()` + list rebuild on click |
| Windows 마이크 레벨 체크박스 / Windows mic-level checkbox | `Keep Windows mic level at 100`: 기본 OFF, 선택한 지원 입력에만 적용. 시스템 전체 영향과 비활성화 이유 표시 / Default OFF for the exact selected supported input; shows system-wide effect and unavailable reason |
| 출력 장치 ComboBox / Output Device ComboBox | 클릭 시 `scanForDevices()` + 목록 재빌드 / `scanForDevices()` + list rebuild on click |
| 입력 캡처 ComboBox / Input Capture ComboBox | Stereo pair (기본) / Mono (single channel); 기존 Channel Mode와 별도 / Default pair capture; single-channel capture is independent of Channel Mode |
| 입력 채널 ComboBox / Input Channel ComboBox | ASIO 또는 개별 모노 캡처에서 표시 / Shown in ASIO or after opting into single-channel capture |
| ASIO 출력 채널 ComboBox / ASIO Output Channel ComboBox | ASIO 모드에서만 표시 / Shown only in ASIO mode |
| 샘플레이트 ComboBox / Sample Rate ComboBox | 장치에서 동적 팝업 / Dynamic popup from device |
| 버퍼 크기 ComboBox / Buffer Size ComboBox | 장치에서 동적 팝업 / Dynamic popup from device |
| Mono/Stereo 토글 버튼 / Mono/Stereo Toggle Button | 채널 모드 전환 / Channel mode switching |
| 레이턴시 라벨 / Latency Label | `Estimated I/O Latency`: 드라이버 보고 입력+출력 지연, 미보고 방향은 1버퍼 대체. 활성 chain PDC는 하단 상태바에 포함 / Driver-reported input+output latency with per-direction one-buffer fallback; active-chain PDC appears in the bottom status bar |
| 출력 볼륨 슬라이더 / Output Volume Slider | Output Volume (0.0~1.0) — Audio 탭에서 출력 볼륨 조절 / output volume control in Audio tab |
| ASIO Control Panel 버튼 / ASIO Control Panel Button | ASIO 모드에서만 표시 / Shown only in ASIO mode (Windows only). 드라이버 설정 패널 열기 / Opens driver settings panel |

#### 4.6.3 Output 탭 / Output Tab (OutputPanel)

**모니터 섹션 / Monitor Section:**
| UI 요소 / UI Element | 설명 / Description |
|---------|------|
| 장치 ComboBox / Device ComboBox | 클릭 시 목록 새로고침 / List refreshes on click |
| 볼륨 슬라이더 / Volume Slider | 0.0 ~ 1.0 |
| 버퍼 크기 ComboBox / Buffer Size ComboBox | 모니터 장치용 / For monitor device |
| 레이턴시 라벨 / Latency Label | Active 시 실시간 ms 표시 / Real-time ms display when Active |
| Enable 토글 / Enable Toggle | 모니터 출력 활성화/비활성화 / Enable/disable monitor output |
| 상태 라벨 / Status Label | Active / SampleRateMismatch / Error / No device |

**VST Receiver (IPC) 섹션 / VST Receiver (IPC) Section:**
| UI 요소 / UI Element | 설명 / Description |
|---------|------|
| Enable 토글 / Enable Toggle | "Enable VST Receiver Output" |
| 설명 라벨 / Description Label | "Send processed audio to DirectPipe Receiver plugin." |

**녹음 섹션 / Recording Section:**
| UI 요소 / UI Element | 설명 / Description |
|---------|------|
| REC 버튼 / REC Button | 녹음 토글 (녹음 중 눌린 상태) / Recording toggle (pressed state during recording) |
| 타이머 라벨 / Timer Label | "0m 15s" 형식 / format |
| Play 버튼 / Play Button | 현재 폴더에서 마지막으로 녹음을 마친 파일을 재생합니다. 시작·폴더 변경 시 수정 시각이 가장 최근인 `DirectPipe_*.wav`를 고릅니다. 부분 파일도 선택될 수 있습니다. / Play the last take in the selected folder. Startup and folder changes select the most recently modified `DirectPipe_*.wav`, which may be incomplete. Late notifications from a different folder are ignored. |
| Open Folder 버튼 / Open Folder Button | Windows: `explorer.exe /select,{lastFile}`, macOS: `open -R`, Linux: `xdg-open` |
| 폴더 변경 버튼 / Change Folder Button (...) | 녹음 폴더 선택 / Select recording folder |
| 폴더 경로 라벨 / Folder Path Label | 말줄임표로 축약 표시 / Truncated with ellipsis |

녹음 설정은 앱 데이터 디렉토리(Windows: `%AppData%/DirectPipe/`, macOS: `~/Library/Application Support/DirectPipe/`, Linux: `~/.config/DirectPipe/`)의 `recording-config.json`에 영속 저장한다. 시작/폴더 변경 시 선택 폴더의 최신 `DirectPipe_*.wav`를 복원하며, 같은 초에 빠르게 재시작하면 suffix를 붙여 파일명 충돌을 피한다. 설정 저장이 실패하면 live/UI 폴더도 이전 값으로 롤백하고 경고한다.

Recording settings are persisted in `recording-config.json` in the app data directory (Windows: `%AppData%/DirectPipe/`, macOS: `~/Library/Application Support/DirectPipe/`, Linux: `~/.config/DirectPipe/`)

#### 4.6.4 Controls 탭 / Controls Tab (ControlSettingsPanel) — 3개 서브탭 / 3 Sub-Tabs

**Hotkeys 서브탭 / Hotkeys Sub-Tab:**
- 스크롤 가능한 바인딩 리스트 / Scrollable binding list
- 행에 동작과 키 이름, [Set], [X] 표시 / Each row shows its action, shortcut, [Set] and [X].
- 드래그앤드롭 행 순서 변경 / Drag-and-drop row reordering
- 교대 행 배경색 / Alternating row background colors
- [+ Add Shortcut] 버튼 / button
- 입력 대기 중 [Cancel]을 표시하고, 단독 키 확인 시 [Use key]를 표시합니다. / [Cancel] is visible during capture. [Use key] confirms a single key.

**MIDI 서브탭 / MIDI Sub-Tab:**
- MIDI 장치 ComboBox + [Rescan] 버튼 / MIDI device ComboBox + [Rescan] button
- 스크롤 가능한 매핑 리스트 / Scrollable mapping list
- 행별: CC/Note 라벨, 액션 라벨, [Learn] 버튼, [Remove] 버튼 / Per row: CC/Note label, action label, [Learn] button, [Remove] button
- [+ Add Mapping] 버튼 / button
- [+ Plugin Param] 버튼 (3단계 팝업: 플러그인 → 파라미터 → Learn) / button (3-step popup: plugin → parameter → Learn)
- Learn 중: 상태 라벨 ("Waiting for MIDI...") + [Cancel] 버튼 / During Learn: status label ("Waiting for MIDI...") + [Cancel] button

**Stream Deck 서브탭 / Stream Deck Sub-Tab:**
- WebSocket 서버 상태 (Running/Stopped + 포트) / WebSocket server status (Running/Stopped + port)
- HTTP API 서버 상태 (Running/Stopped + 포트) / HTTP API server status (Running/Stopped + port)
- 연결된 클라이언트 수 / Connected client count

#### 4.6.5 Settings 탭 / Settings Tab (LogPanel)

**애플리케이션 섹션 / Application Section:**
- 자동 시작 토글 / Auto-start toggle (Windows/Linux: "Start with System", macOS: "Open at Login")

**설정 섹션 / Settings Section:**
- [Save Settings] 버튼 / button (`.dpbackup`)
- [Load Settings] 버튼 / button

**로그 섹션 / Log Section:**
- Audit Mode 토글 / toggle
- 로그 뷰어 (TextEditor, 읽기 전용, 모노스페이스, 타임스탬프) / Log viewer (TextEditor, read-only, monospace, timestamped)
- 최대 1000줄 인메모리 히스토리 / Max 1000 lines in-memory history
- DirectPipeLogger 링 버퍼에서 실시간 drain / Real-time drain from DirectPipeLogger ring buffer
- [Export Log] 버튼 (.txt 저장) / button (saves .txt)
- [Clear Log] 버튼 / button

**유지보수 섹션 / Maintenance Section:**
| 버튼 / Button | 동작 / Action | 확인 다이얼로그 / Confirmation Dialog |
|------|------|---------------|
| Full Backup | `.dpfullbackup`으로 전체 백업 / Full backup to `.dpfullbackup` | 없음 (파일 선택) / None (file chooser) |
| Full Restore | `.dpfullbackup`에서 전체 복원 / Full restore from `.dpfullbackup` | 있음 / Yes |
| Clear Plugin Cache | 스캔 캐시를 삭제하고 검색 폴더 설정은 유지 / Delete `plugin-cache.xml` and keep saved scan folder overrides in `plugin-folders.xml` | 있음 / Yes |
| Clear All Presets | `Slots/`와 `Presets/` 바로 아래 모든 파일을 삭제하고 활성 체인·슬롯 상태·프리로드 캐시를 초기화합니다. / Remove all files directly inside `Slots/` and `Presets/` including Auto, backups and temporary files. Reset the active chain, runtime slot state and preload cache. | 있음 / Yes |
| Update Receiver... (Windows) | 설치된 VST2/VST3 버전·정확한 경로 확인, 사용자 폴더 선택, Receiver만 갱신 / Inspect installed versions/exact paths, choose custom folder, update Receiver independently | Update / Choose Folder... / Later; 사용 중이면 Retry / Later |
| Factory Reset | 설정·컨트롤·프리셋(A–E와 Auto 포함)·스캔 캐시·검색 폴더 변경 사항·녹음 설정을 삭제하고 슬롯 및 프리로드 캐시를 초기화합니다. / Remove settings, controls, presets (including A–E and Auto), scan cache, scan folder overrides and recording configuration. Reset slot names, occupancy and preload state. WAV files in the default recording folder remain intact. | 있음 / Yes |

#### 4.6.6 상태 바 / Status Bar (30px)
| 요소 / Element | 설명 / Description |
|------|------|
| 레이턴시 라벨 / Latency Label | 메인: 드라이버 보고 입·출력 지연(방향별 1버퍼 fallback) + 활성 chain PDC. `Mon`: 메인 입력 지연 + PDC + monitor queue 목표량 + monitor 출력 장치 지연(메인 출력 지연 제외). Monitor unavailable 시 `Mon: unavailable`; 외부 상태값은 0. 하드웨어 루프백 실측 및 Receiver/OBS 버퍼 제외. 녹음 중 자동 숨김 / Main and separate-monitor route estimates; callback time is diagnostic only. Auto-hidden during recording |
| CPU% 라벨 / CPU% Label | 오디오 콜백 오버로드 시 빨간 하이라이트 / Red highlight on audio callback overload |
| 포맷 라벨 / Format Label | "48kHz 512 Stereo" 형식 / format |
| 포터블 라벨 / Portable Label | 포터블 모드에서만 표시 (노란 배경) / Shown only in portable mode (yellow background) |
| Credit 링크 / Credit Link | "Created by LiveTrack". 업데이트 가용 시 "NEW vX.Y.Z" 주황색 / "NEW vX.Y.Z" in orange when update available |

#### 4.6.7 NotificationBar (알림 시스템 / Notification System)
| 항목 / Item | 상세 / Details |
|------|------|
| 위치 / Position | 상태 바 영역 위에 일시적 오버레이 (레이턴시/CPU 라벨 대체) / Temporary overlay above status bar area (replaces latency/CPU labels) |
| 색상 / Colors | Info=보라 / purple (0xFF6C63FF), Warning=주황 / orange (0xFFCC8844), Error=빨강 / red (0xFFE05050), Critical=밝은빨강 / bright red (0xFFFF0000) |
| 자동 페이드 / Auto-Fade | 심각도에 따라 3~8초 / 3~8 seconds depending on severity |
| 트리거 / Triggers | 오디오 장치 에러, 플러그인 로드 실패, 녹음 실패, 장치 재연결 / Audio device error, plugin load failure, recording failure, device reconnection |
| 큐 오버플로 / Queue Overflow | 링 버퍼 용량 확인 후 쓰기 (오버플로 가드) / Checks ring buffer capacity before write (overflow guard) |

#### 4.6.8 시스템 트레이 / System Tray
| 동작 / Action | 결과 / Result |
|------|------|
| 창 닫기 (X) / Close Window (X) | 트레이로 최소화 (종료 아님) / Minimize to tray (not quit) |
| 트레이 좌클릭/더블클릭 / Tray Left/Double Click | 창 복원 + 포커스 / Restore window + focus |
| 트레이 우클릭 / Tray Right Click | 메뉴 / Menu: Show Window, Panic Mute checked toggle, 자동 시작 토글 / auto-start toggle, Quit |
| 마우스 호버 / Mouse Hover | 동적 툴팁: 프리셋명, 플러그인 수, 볼륨, 뮤트 상태 / Dynamic tooltip: preset name, plugin count, volume, mute state |
| 아이콘 / Icon | 16px/32px 듀얼 사이즈 / dual-size PNG |

#### 4.6.9 테마 / Theme (DirectPipeLookAndFeel)
| 색상 / Color | 값 / Value | 용도 / Usage |
|------|-----|------|
| 배경 / Background | `#1E1E2E` | 메인 배경 (다크 블루그레이) / Main background (dark blue-grey) |
| 표면 / Surface | `#2A2A40` | 컴포넌트 배경 / Component background |
| 액센트 / Accent | `#6C63FF` | 보라 (버튼, 하이라이트) / Purple (buttons, highlights) |
| 액센트2 / Accent2 | `#4CAF50` | 초록 (활성 상태) / Green (active state) |
| 텍스트 / Text | `#E0E0E0` | 기본 텍스트 (밝은 회색) / Default text (light grey) |
| 흐린 텍스트 / Dim Text | `#8888AA` | 보조 텍스트 (흐린 보라) / Secondary text (dim purple) |
| 빨강 / Red | `#E05050` | 에러, 뮤트 상태 / Error, mute state |

**CJK 폰트 지원 / CJK Font Support:**
- `getTypefaceForFont()` 오버라이드로 전역 적용 / Applied globally via `getTypefaceForFont()` override
- Bold Malgun Gothic — ComboBox, PopupMenu, ToggleButton
- 한국어 장치명 □□□ 깨짐 방지 / Prevents Korean device name □□□ rendering issues

#### 4.6.10 레벨 미터 / Level Meter (LevelMeter)
| 항목 / Item | 상세 / Details |
|------|------|
| 표시 / Display | 독립 L/R RMS 막대와 피크 홀드 / Independent L/R RMS bars and peak holds, in the existing meter areas. Input: selected capture channels before Mono conversion, with gain/mute applied. Output: post protection, pre destination volume/mute. |
| 피크 홀드 / Peak Hold | 피크 인디케이터 (30틱 ≈ 1초 @30Hz) / Peak indicator (30 ticks ≈ 1 second @30Hz) |
| 클리핑 / Clipping | 0dBFS 클리핑 인디케이터 / 0dBFS clipping indicator |
| 스무딩 / Smoothing | Attack: 0.3, Release: 0.12 (per-channel log-display coefficients) |
| 갱신 / Update | 부모 타이머에서 `tick()` 호출 (30Hz). 조건부 repaint / `tick()` called from parent timer (30Hz). Conditional repaint |

---

### 4.7 패닉 뮤트 / Panic Mute

| 항목 / Item | 상세 / Details |
|------|------|
| 동작 / Behavior | 즉시 모든 오디오 출력 뮤트 + 녹음 자동 중지 / Instantly mute all audio outputs + auto-stop recording |
| 잠금 / Lock | 패닉 뮤트 중 OUT/MON/VST 버튼 잠금 / OUT/MON/VST buttons locked during panic mute |
| 외부 제어 잠금 / External Control Lock | 패닉 중 OUT/MON/VST 경로 제어 잠금, 대부분 액션 차단. 예외: InputMuteToggle/XRunReset/SafetyLimiterToggle/SetSafetyLimiterCeiling/AutoProcessorsAdd / OUT/MON/VST path controls locked and most actions blocked. Exceptions: InputMuteToggle/XRunReset/SafetyLimiterToggle/SetSafetyLimiterCeiling/AutoProcessorsAdd |
| 액션 차단 / Action Blocking | 바이패스/볼륨/게인/프리셋/녹음/플러그인 파라미터 등 대부분 액션 차단 / Most actions blocked: bypass, volume, gain, presets, recording, plugin parameters |
| 녹음 / Recording | 녹음 중이면 자동 중지 (해제 시 자동 재시작 안 함) / Auto-stops if recording (does not auto-restart on unmute) |
| 모니터 상태 / Monitor State | 뮤트 전 모니터/출력/IPC 활성 상태 기억, 언뮤트 시 복원 / Remembers pre-mute monitor/output/IPC active state, restores on unmute |
| 상태 지속 / State Persistence | 패닉 뮤트 상태가 재시작 후에도 유지됨 / Panic mute state persists across restarts |
| 해제 / Release | PanicMute 액션으로만 해제 가능 / Can only be released by PanicMute action |
| input_muted | 독립 입력 뮤트 상태 (`muted`와 독립, 입력만 무음 처리) / Independent input mute state (independent from `muted`, input-only silence) |

---

### 4.8 DirectPipe Receiver 플러그인 / DirectPipe Receiver Plugin (VST2/VST3/AU)

**4.4.0 independent connections:** matching new host/Receiver versions support
up to eight receivers, each with its own queue and mute/buffer behavior. Older
plugins keep the original endpoint, while new plugins on old hosts use legacy
single-reader mode. Saved plugin identity, parameters and A-E/Auto behavior are
unchanged. The original v1 protocol description below applies to that compatibility
path; the additive transport is documented in [the 4.4.0 report](MULTI_RECEIVER_4_4_0.md).

**4.4.0 다중 수신:** 새 본체와 Receiver는 최대 8개 독립 연결을 지원합니다.
구형 본체 연결 시 단일 수신 제약이 남습니다. 각 연결은 같은 처리 음성을 받으며,
OBS 장면·필터를 다시 만들거나 별도 OBS 확장을 설치하는 개편은 아닙니다.

#### 기본 정보 / Basic Info
| 항목 / Item | 상세 / Details |
|------|------|
| 이름 / Name | DirectPipe Receiver |
| 포맷 / Format | VST2 / VST3 / AU (macOS) |
| 입력 / Input | **없음 (입력 버스 없음)** / **None (no input bus)** — `BusesProperties().withOutput(...)` only, no `.withInput()` |
| 출력 / Output | 스테레오 (2채널) 또는 모노 (1채널) / Stereo (2ch) or Mono (1ch). `isBusesLayoutSupported`가 mono와 stereo 모두 허용 / accepts both mono and stereo |
| 레이턴시 보고 / Latency Reporting | `setLatencySamples(targetFillFrames)` — 버퍼 프리셋 크기를 호스트 DAW에 보고 / Reports buffer preset size to host DAW. 프리셋 변경 callback은 요청값을 atomic에 저장하고 `AsyncUpdater`가 message thread에서 host latency를 갱신 / The parameter callback stores the request atomically and an `AsyncUpdater` updates host latency on the message thread |
| MIDI | 없음 / None |
| 프로그램 / Programs | 1개 (전환 없음) / 1 (no switching) |

#### 핵심 동작 원리 / Core Operating Principle
DirectPipe Receiver는 **입력 버스가 없는 출력 전용 플러그인**이다. `processBlock()`에서 호스트(OBS)가 전달하는 입력 오디오 버퍼를 IPC 공유 메모리에서 읽은 데이터로 **완전히 덮어쓴다**. 따라서:

DirectPipe Receiver is an **output-only plugin with no input bus**. In `processBlock()`, it completely **overwrites** the host (OBS) input audio buffer with data read from IPC shared memory. Therefore:

- OBS 오디오 소스(마이크 캡처 등)의 원본 오디오는 **무시됨** / Original audio from OBS audio sources (mic capture, etc.) is **ignored**
- OBS 필터 체인에서 Receiver 앞에 있는 다른 필터의 출력도 **무시됨** / Output from other filters preceding Receiver in the OBS filter chain is also **ignored**
- DirectPipe에서 VST 체인을 거쳐 IPC로 전송된 **최종 처리 오디오만 출력** / Only the **final processed audio** sent via IPC through DirectPipe's VST chain is output

이 설계 덕분에 OBS 마이크 소스의 자체 오디오와 DirectPipe 오디오가 중복되지 않는다. IPC 토글(VST 버튼)은 메인·모니터 출력과 별도로 연결된 모든 Receiver의 송신을 제어한다. 특정 Receiver 하나만 끄려면 해당 Receiver의 로컬 Mute를 사용한다.

This design prevents audio duplication between OBS source audio and DirectPipe audio. The IPC toggle (VST button) controls transmission to every Receiver independently of main and monitor output. Use local Mute to silence just one Receiver.

이는 처리 callback이 실행될 때의 동작이며, OBS 소스의 오디오 처리가 멈춘 동안 Receiver가 독립적으로 오디오를 생성한다는 뜻은 아니다. 여러 Receiver를 같은 믹스에 합치면 같은 신호가 중복될 수 있다. / This behavior requires processing callbacks; Receiver does not independently generate host audio while its source is suspended. Mixing several Receiver outputs together can duplicate the same signal.

#### 파라미터 / Parameters (AudioProcessorValueTreeState)
| ID | 타입 / Type | 기본값 / Default | 설명 / Description |
|----|------|--------|------|
| `mute` | Boolean | false | 오디오 뮤트 / Audio mute |
| `buffer` | Choice (0-4) | 2 (Medium) | 버퍼 프리셋 선택 / Buffer preset selection |

새 인스턴스의 기본값은 Medium(1024)이며, 기존 프로젝트에 저장된 선택은 그대로 복원한다. / New instances default to Medium (1024); saved project selections are restored unchanged.

4.5.4는 4.5.2 프로젝트에 저장된 Mute와 Buffer를 읽는다. 유효한 상태에 둘 중 하나만 있으면 나머지는 현재 값을 유지한다. 중복되거나 유효하지 않은 Mute·Buffer 값이 있으면 두 설정 모두 유지한다. / 4.5.4 reads Mute and Buffer saved by 4.5.2. A valid partial state updates only the supplied parameter. A duplicate or invalid value for either parameter leaves both current settings in place.

#### 버퍼 프리셋 / Buffer Presets
| # | 이름 / Name | targetFillFrames | highFillThreshold | lowFillThreshold | 보고 버퍼 지연 / Reported buffering @48kHz |
|---|------|-----------------|-------------------|------------------|----------------|
| 0 | Ultra Low | 256 | 768 | 64 | ~5ms |
| 1 | Low | 512 | 1536 | 128 | ~10ms |
| 2 | Medium | 1024 | 3072 | 256 | ~21ms |
| 3 | High | 2048 | 6144 | 512 | ~42ms |
| 4 | Safe | 4096 | 12288 | 1024 | ~85ms |

이 값은 `setLatencySamples`로 보고하는 버퍼 분량이며, 전체 마이크→수신 앱 경로의 실측 지연이나 실제 큐 점유량을 보장하지 않는다. / These values are reported through `setLatencySamples`; they are neither measured end-to-end latency nor a guarantee of actual queue occupancy.

#### IPC 연결 / IPC Connection
| 항목 / Item | 상세 / Details |
|------|------|
| 기본 연결 / Preferred transport | `Local\\DirectPipeAudioFanOutV1`: 독립 SPSC 큐 최대 8개, owner token과 producer ack로 준비 완료 확인 / Up to eight independent SPSC queues; ownership and producer acknowledgement gate readiness |
| 호환 연결 / Compatibility transport | `Local\\DirectPipeAudio`: 기존 192-byte protocol v1와 단일 Receiver 제약 유지. 새 경로가 없거나 inactive일 때만 시도 / Original 192-byte protocol v1 for one Receiver; attempted only when the new transport is absent or inactive |
| 대기·한도·비호환 / Waiting, full, invalid | Waiting은 claim을 보존하고 ack 대기. Full/Invalid는 v1로 우회하지 않고 상태 표시·재시도 / Waiting retains its slot; Full/Invalid show status and retry without falling back to v1 |
| 연결 확인 / Connection Check | RT counted lease 안에서 producer activity와 연결 세대를 확인. FanOut 세대·geometry는 mapping 수명 동안 불변 / Check producer activity and connection generation under a counted RT lease; FanOut generation/geometry are immutable for the mapping lifetime |
| 재연결 간격 / Reconnection Interval | 전용 connection worker가 약 100ms마다 확인 / Dedicated connection worker checks about every 100ms |
| 드리프트 워밍업 / Drift Warmup | 50 블록 후 클록 드리프트 체크 시작 / Clock drift checks start after 50 blocks |

#### 오디오 처리 / Audio Processing
0. 준비 전·빈 callback은 데이터를 소비하지 않고 반환 / Calls before prepare or with no samples do not consume audio.
1. output buffer 초기화, counted lease로 connection·generation 확인 / Clear output and validate the connection/generation through a counted lease.
2. FanOut overflow epoch가 달라지면 해당 큐의 오래된 데이터를 모두 버리고 fade-out/무음 후 새 데이터를 기다림. 로컬 Mute도 해당 FIFO를 배출하고 즉시 무음 유지 / A changed FanOut overflow epoch discards that queue's backlog, fades to silence and awaits fresh data. Local Mute also drains only its own FIFO while remaining silent.
3. high-fill trim은 현재 callback 길이 이상의 데이터를 남김 / Excess-fill trim retains at least the current callback length.
4. 실제 데이터 부족일 때만 low-fill cushion 정책 적용 / Apply low-fill cushioning only when a full callback is not available.
5. 사전 할당 scratch buffer를 나눠 읽고 planar 출력으로 변환 / Read in preallocated scratch chunks and convert to planar output, including callbacks larger than the preparation hint.
6. underrun·trim·재연결 경계를 마지막 출력 샘플부터 64샘플 전환으로 연결 / Join underrun/trim/reconnect events from the last emitted sample over 64 samples, persisting across short callbacks.

공유 메모리 open/retire/unmap과 latency host notification은 audio callback 밖의
connection worker/message thread에서 수행한다. worker는 새 lease 진입을 닫고
진행 중 lease가 0이 된 뒤 mapping을 해제한다. POSIX에서는 named object identity
변경도 감지한다. / Shared-memory open/retire/unmap and host latency notification
run outside the audio callback. The worker closes lease admission, drains active
leases, and also detects POSIX named-object replacement.

#### Clock Drift Compensation

호스트와 DAW/OBS의 오디오 클록이 미세하게 다를 때 발생하는 버퍼 드리프트를 자동 보상.

Automatically compensates buffer drift caused by slight differences between the host and DAW/OBS audio clocks.

| 상태 / State | 조건 / Condition | 동작 / Behavior |
|------|------|------|
| 정상 / Normal | fill ≥ actual callback frames, within high threshold | 실제 callback 전체 읽기 / Read the entire actual callback |
| 버퍼 과다 (호스트 빠름) / Excess fill | fill > max(highThreshold, actual callback frames) | max(targetFill, actual callback frames)까지 trim하여 충분한 callback 데이터 보존 / Trim while retaining at least a full current callback |
| 데드 밴드 (히스테리시스) / Dead band | lowThreshold/2 ≤ fill < lowThreshold | 정상 읽기; callback 전체가 있으면 읽기량 축소 없음 / Normal read; a complete available callback is never shortened |
| 실제 부족 / Genuine shortage | fill < actual callback frames | 가능한 데이터를 읽고 남은 구간은 연속 fade 후 무음. fill < lowThreshold/2에서만 기존 cushion 정책 적용 / Read available frames, fade into silence; historical cushion rule applies only below lowThreshold/2 |

버퍼 프리셋별 임계값 / Thresholds per buffer preset:

| 프리셋 / Preset | Target | High Threshold | Low Threshold |
|--------|--------|----------------|---------------|
| Ultra Low (256) | 256 | 768 | 64 |
| Low (512) | 512 | 1536 | 128 |
| Medium (1024) | 1024 | 3072 | 256 |
| High (2048) | 2048 | 6144 | 512 |
| Safe (4096) | 4096 | 12288 | 1024 |

#### 전환·페이드 로직 / Transition and Fade Logic
- 64샘플 출력 이력과 마지막 실제 출력값을 보존 / Retains 64-sample output history and the last emitted sample.
- underrun은 현재 출력값부터 보존 파형의 fade-out으로, 복구·trim은 새 오디오로 연결 / Underrun joins the current output to a retained-waveform fade-out; recovery/trim joins new audio.
- 64샘플 전환은 짧은 callback 여러 개에 걸쳐 이어지며 일반 정상 샘플은 변경하지 않음 / The 64-sample event transition continues across short callbacks; steady-state samples are unchanged.
- 리샘플링 없음. 실제 underrun·clock drift의 데이터 손실/무음은 여전히 가능 / No resampling; genuine underrun/clock drift can still cause data loss or silence.

#### 에디터 UI / Editor UI (240×282px)
| 요소 / Element | 설명 / Description |
|------|------|
| 타이틀 / Title | "DirectPipe Receiver" (볼드 화이트 / bold white, 16pt) |
| 상태 원 / Status Circle | 초록(연결) / 빨강(미연결) / Green (connected) / Red (disconnected) |
| 상태 텍스트 / Status Text | `Connected`, `Connected (v1)`, `Connecting...`, `Receiver limit`, `Update needed`, `Disconnected` |
| 오디오 정보 / Audio Info | 연결 시 / When connected: "{SR}Hz {Channels}ch" |
| Mute 버튼 / Mute Button | 빨강(ON) / 어두운(OFF) / Red (ON) / Dark (OFF), 32px 높이 / height |
| Buffer ComboBox | 5개 프리셋 / 5 presets |
| 레이턴시 라벨 / Latency Label | "X.XX ms (YYYY samples @ ZZZZ Hz)" |
| SR 경고 / SR Warning | 샘플레이트가 다르면 DirectPipe 송신값과 수신 앱의 값을 Hz로 표시하고 두 앱의 설정을 맞추도록 안내 / A mismatch shows both rates in Hz, labelled `DirectPipe` and `Host`, and prompts the user to match them. |
| 버퍼 진단 / Buffer diagnostics | 현재 연결의 `Dropped frames`는 송신 큐가 가득 차 거부된 프레임, `Short buffers`는 재생 시작 후 데이터가 부족한 콜백 횟수, `Trimmed frames`는 드리프트 보정으로 건너뛴 프레임이다. / Counters for this connection show frames rejected by a full queue, short callbacks after playback starts, and queued frames discarded to correct drift. Legacy v1 shows `N/A` for drops. All three show `N/A` without a ready connection. |
| 연결 안내 / Connection Detail | legacy 단일 Receiver 안내·충돌 경고, `8 in use: close an unused Receiver`, `Update host and Receiver together` / Legacy single-reader/conflict notice, slot-limit and update guidance |
| 버전 / Version | `JucePlugin_VersionString` (우하단 / bottom-right, 10pt; 접두사 v 없음 / no v prefix) |
| 갱신 / Update | 10Hz 타이머 콜백 / 10Hz timer callback |

---

### 4.9 IPC 코어 라이브러리 / IPC Core Library

#### 독립 수신 transport / Independent Receiver Transport (FanOut)

- 공유 이름 / Mapping name: Windows `Local\\DirectPipeAudioFanOutV1`, POSIX `/DirectPipeAudioFanOutV1`. `FANOUT_VERSION=1`은 이 별도 transport의 버전이며 legacy `PROTOCOL_VERSION=1`과 별개 / The version belongs to this additive transport, independently of legacy protocol v1.
- 64-byte 정렬 `FanOutHeader` 1664바이트 + 독립 PCM 큐 8개. 슬롯마다 owner/ack, write/read 위치, dropped frames와 overflow epoch 보유 / The 1,664-byte header is aligned to 64 bytes. Each of the eight PCM queues has its own owner/ack, positions and overflow counters.
- 기본 크기: 1664 + 8 × 16384 × 2 × 4 = 1,050,240바이트. capacity는 2..2^20의 2의 거듭제곱, 채널은 1..2, sample rate는 0이 아닌 장치 값 / Default size 1,050,240 bytes; bounded power-of-two capacity, mono/stereo and a nonzero device sample rate.
- 초기화와 PCM 메모리 준비는 비RT에서 완료한 뒤 active를 게시. RT writer는 최대 8개 슬롯만 순회하고 각 큐의 남은 공간까지만 기록 / Initialization and memory touching precede publication; RT writes visit a fixed maximum of eight slots and never overwrite unread cells.
- 공유 claim serial은 mapping 수명 안에서 재사용하지 않음. consumer는 고유 토큰을 확보하고 writer가 위치를 초기화한 뒤 같은 토큰을 ack할 때까지 읽지 않음 / Shared claim IDs do not repeat; readers wait for the writer to initialize and acknowledge their token.
- detach 전 해당 Receiver의 진행 중 callback을 배출. 비RT claim은 OS가 프로세스 종료를 확인한 슬롯만 회수하며, 느림·heartbeat 만료로 살아 있는 슬롯을 빼앗지 않음 / Drain local callbacks before detach; off-RT claim reclaims only proven-dead owners, never by timeout alone.
- 각 큐 포화는 그 독자의 쓰기만 drop. consumer가 overflow epoch 변경을 보고 오래된 큐를 비움. 구형 큐에는 이 새로운 지표가 없음 / Overflow drops only that reader's frames; the reader flushes stale backlog on epoch change. Legacy queues have no new overflow epoch.

#### 구형 호환 프로토콜 헤더 / Legacy Compatibility Header (DirectPipeHeader)
```
alignas(64) atomic<uint64_t> write_pos    — 프로듀서 증가 / producer increments
alignas(64) atomic<uint64_t> read_pos     — 컨슈머 증가 / consumer increments
uint32_t sample_rate                       — 샘플레이트 / sample rate
uint32_t channels                          — 채널 수 / channel count
uint32_t buffer_frames                     — 버퍼 프레임 수 / buffer frame count
uint32_t version                           — 프로토콜 버전 / protocol version (1)
atomic<bool> producer_active               — 프로듀서 활성 플래그 / producer active flag
atomic<bool> consumer_active               — 단일 consumer 연결 표시 / single-consumer attachment flag
atomic<uint64_t> producer_generation       — producer 수명 식별자 / producer-lifetime identifier (v1 reserved space)
```
헤더 크기는 192바이트로 고정되고 64바이트 정렬된다. 새 필드는 protocol v1의
reserved 공간을 사용하므로 기존 field offset과 `PROTOCOL_VERSION=1`을 유지한다. /
Header size remains fixed at 192 bytes and 64-byte aligned. New fields consume
protocol-v1 reserved bytes, preserving existing offsets and `PROTOCOL_VERSION=1`.

#### 구형 공유 메모리 레이아웃 / Legacy Shared Memory Layout
```
[Header (192 bytes)] [Ring Buffer PCM (interleaved floats)]
```
크기 / Size = sizeof(Header) + (buffer_frames × channels × sizeof(float))

#### 상수 / Constants
| 상수 / Constant | 값 / Value | 설명 / Description |
|------|-----|------|
| SHM_NAME | Windows: `Local\\DirectPipeAudio`, POSIX: `/DirectPipeAudio` | 구형 단일 수신 큐 / Legacy single-reader queue |
| EVENT_NAME | `Local\\DirectPipeDataReady` | 구형 큐의 데이터 이벤트 / Legacy data event |
| FANOUT_SHM_NAME | Windows: `Local\\DirectPipeAudioFanOutV1`, POSIX: `/DirectPipeAudioFanOutV1` | 새 독립 수신 mapping / Independent Receiver mapping |
| FANOUT_MAX_READERS | 8 | 새 경로의 최대 연결 수 / Maximum new-path connections |
| DEFAULT_BUFFER_FRAMES | 16384 | ~341ms @48kHz |
| DEFAULT_SAMPLE_RATE | 48000 | 기본 SR / Default SR |
| DEFAULT_CHANNELS | 2 | 스테레오 / Stereo |
| PROTOCOL_VERSION / FANOUT_VERSION | 1 / 1 | 별도 mapping의 각각의 버전 / Separate versions for separate mappings |

#### SharedMemWriter (호스트 측 / Host Side)
- `initialize(sampleRate, channels, bufferFrames)` — 새 FanOut과 구형 mapping을 독립 생성. 한 경로의 초기화 실패가 다른 경로를 해제하지 않으며 둘 다 실패하면 IPC 연결 실패 / Initializes FanOut and legacy mappings independently; one path can survive the other's failure, while failure of both disables IPC.
- `writeAudio(buffer, numSamples)` — 사전 할당 버퍼에 한 번 interleave한 뒤 사용할 수 있는 두 경로에 기록. FanOut은 OS 호출·대기 없음; 구형 경로의 기존 data event signal은 유지 / Interleaves once and writes both available paths. FanOut performs no OS calls or waits; the existing legacy data-event signal remains.
- `shutdown()` — RT admission 차단 → in-flight writer drain → 두 producer inactive → detach/unmap 및 구형 event 해제 / Closes RT admission, drains writes, retires both producers, then detaches/unmaps and releases the legacy event.
- Windows는 기존 mapping을 inactive로 만들고 핸들 해제를 제한 시간 동안 기다린 뒤 fresh object에서만 초기화하며 실패한 경로는 사용하지 않음. POSIX는 unlink/recreate의 object identity로 교체를 감지 / Windows initializes only a genuinely fresh object after bounded retirement; a failed path remains unavailable. POSIX consumers detect unlink/recreate through object identity.

---

### 4.10 오디오 녹음 / Audio Recording (AudioRecorder)

| 항목 / Item | 상세 / Details |
|------|------|
| 포맷 / Format | WAV, 24-bit |
| FIFO | 32768 샘플 / samples (~0.68초 / seconds @48kHz) |
| 락 / Lock | `juce::SpinLock` — start/stop publication 직렬화; RT write는 try-lock만 사용 / serializes start/stop publication; RT write only try-locks |
| 스레드 / Thread | `juce::TimeSliceThread "Audio Writer"` — FIFO → 디스크 / disk |
| 시작 / Start | writer 생성 후 lock 안에서 writer/generation/counters/current file 설치와 `recording=true`를 한 전이로 publish / Publishes writer, generation, counters, current file, and `recording=true` as one locked transition |
| 정지 / Stop | lock 안에서 `recording=false`, generation 무효화, writer flush/reset, 통계 snapshot, last-completed file publish / Invalidates state, flushes writer, snapshots stats, and publishes the completed file under the same lock |
| 쓰기 / Write | recording/generation 확인 → SpinLock try-lock → ThreadedWriter가 수락한 block만 samplesWritten 증가; contention/FIFO rejection은 drop 집계 / Checks recording/generation, try-locks, counts only accepted blocks, and records contention/FIFO drops |
| 자동 정지 / Auto-Stop | 오디오 장치 변경 시 / On audio device change |
| 녹음 손실 / Recording loss | 저장된 WAV에 누락된 오디오 블록이 있으면 정지 후 파일명과 누락 블록 수를 경고한다. / If audio blocks were dropped from a saved WAV, a warning after recording stops identifies the file and the number of dropped blocks. |
| 시간 표시 / Time Display | Timer 기반 / Timer-based. `getRecordedSeconds() = samplesWritten / sampleRate` |

---

### 4.11 설정 관리 / Settings Management

#### 4.11.1 자동 저장 / Auto-Save
- Dirty-flag 패턴 + 1초 디바운스 (30Hz 타이머에서 30틱 카운트다운) / Dirty-flag pattern + 1-second debounce (30-tick countdown at 30Hz timer)
- `onSettingsChanged` 콜백 → `markSettingsDirty()` → 카운터 리셋 → 0 도달 시 `saveSettings()` / callback → `markSettingsDirty()` → counter reset → `saveSettings()` on reaching 0
- 저장 실패 시 dirty를 유지하고 새 UI 변경 없이 재시도한다 / A failed save retains dirty state and retries without another UI edit
- `loadingSlot_` 또는 unstable chain이면 완전 preset/slot 저장을 스킵하고 dirty를 유지 / Loading or unstable chains defer full preset/slot writes while retaining dirty state
- 안정된 `partialLoad_`에서는 현재 비플러그인 설정을 마지막 구조적으로 완전한 persisted `plugins` 배열과 병합하고 active quick-slot을 쓰지 않음 / A stable `partialLoad_` merges current non-plugin settings with the last structurally complete persisted `plugins` array without writing the active quick slot
- 완전 chain이 없으면 5→10→20→최대 30초로 재시도하고 동일 경고를 반복하지 않음 / Missing complete chains retry with 5→10→20→30-second bounded backoff without repeating the same warning
- 종료 또는 active load가 없는 오디오 정지·미준비 상태에서 완전 chain과 병합할 수 없으면 `settings.shutdown-recovery.json`에 비플러그인 설정만 atomic 저장. idle 저장은 전체 저장 pending을 유지하고 prepare 후 재개한다. 다음 시작은 plugin chain 재구성 없이 overlay하며 commit 실패 시 sidecar 유지, Factory Reset은 sidecar family 삭제 / Shutdown or stopped/unprepared audio without an active load atomically preserves non-plugin settings in `settings.shutdown-recovery.json` when a complete-chain merge is unsafe. Idle persistence keeps the full save pending until preparation succeeds. Startup overlays it without reconstructing the chain, retains it on commit failure, and Factory Reset deletes the sidecar family
- `plugins` 배열이 아니거나 entry 구조가 잘못된 settings JSON은 active slot, audio state, output state 적용 전에 실패 / Settings JSON with a non-array `plugins` field or malformed plugin entries fails before active slot, audio state, or output state is applied
- Atomic-write family를 먼저 복구하여 primary가 없거나 잠겨도 유효 `.bak`의 명시적 `outputMuted` 값을 보존하며, partial plugin load도 이 안전 상태를 해제하지 않음 / Resolves the atomic-write family first, preserving an explicit `outputMuted` value from a valid `.bak` when the primary is missing or locked; a partial plugin load does not clear that safety state
- Full-backup slot restore는 파일 clear/write 단계 전에 기존 quick-slot file family를 snapshot하고 실패 시 롤백 / Full-backup slot restore snapshots existing quick-slot file families before the clear/write phase and rolls them back on failure
- 저장 위치 / Storage location: Windows `%AppData%/DirectPipe/settings.dppreset`, macOS `~/Library/Application Support/DirectPipe/`, Linux `~/.config/DirectPipe/` (JSON, 버전 / version 4)

The additive app-setting `windowsMicLevelHold` is
`{"version":1,"enabledEndpointIds":[...]}`. Missing legacy fields mean OFF;
settings/full backups and autosaves preserve it, while chain-only quick slots
leave it unchanged. Present malformed fields fail validation before mutation.
Activation waits for successful outer restore/startup completion. / 추가 설정은
장치 ID별 동의를 저장하며, 구형 파일에서 누락되면 OFF이고 chain-only 슬롯은 유지합니다.

Input gain accepts finite values only and clamps absolute/relative results to
0–2. `audio_running` reports an initialized engine plus a playing current device,
not default sample-rate/buffer metadata. / 입력 gain은 유한 값만 0–2로 제한하고
`audio_running`은 실제 장치 stream 상태를 반영합니다.

#### 4.11.2 프리셋 파일 형식 / Preset File Format (JSON, version 4)
```json
{
  "version": 4,
  "activeSlot": 0,
  "sampleRate": 48000,
  "bufferSize": 256,
  "inputGain": 1.0,
  "deviceType": "Windows Audio",
  "inputDevice": "USB Audio Device",
  "outputDevice": "Headphones",
  "outputNone": false,
  "channelMode": 2,
  "monoInputEnabled": false,
  "ipcEnabled": false,
  "outputMuted": false,
  "safetyLimiter": {
    "enabled": true,
    "ceiling_dB": -0.3,
    "headroom_enabled": true,
    "headroom_dB": -0.3
  },
  "plugins": [
    {
      "name": "FabFilter Pro-Q",
      "path": "C:\\Program Files\\...",
      "descXml": "...",
      "bypassed": false,
      "state": "base64-encoded-plugin-state"
    }
  ],
  "outputs": {
    "monitorVolume": 0.8,
    "monitorEnabled": true,
    "monitorDevice": "Headphones",
    "monitorBufferSize": 256
  }
}
```

#### 4.11.3 백업/복원 (2단계) / Backup/Restore (2 Tiers)

Restore diagnostics carry an operation-specific stage, safe reason and next
check through synchronous settings import and asynchronous full restore. The
same report reaches the failure dialog and log; rollback incompleteness is
explicit when observed. File cancellation is silent, but a selected file that
cannot be read or parsed has actionable feedback. Existing bool results,
legacy-format acceptance, warnings and transaction ordering remain unchanged.

**플랫폼 호환성 / Platform Compatibility**: `importAll()` / `importFullBackup()` 함수가 내부적으로 플랫폼 호환성을 검사하여, 다른 OS에서 만든 백업의 복원을 차단한다 (UI 레벨이 아닌 API 레벨에서 보호).

`importAll()` / `importFullBackup()` functions internally check platform compatibility, blocking restoration of backups created on a different OS (protected at API level, not UI level).

**Tier 1: Settings Only (`.dpbackup`, v2)**
| 포함 / Included | 제외 / Excluded |
|------|------|
| 오디오 설정 (드라이버, 장치, SR, BS, 채널) / Audio settings (driver, device, SR, BS, channels) | VST 플러그인 체인 / VST plugin chain (`plugins` 키 제거 / key removed) |
| 출력 설정 (모니터 장치, 볼륨, 버퍼) / Output settings (monitor device, volume, buffer) | 프리셋 슬롯 A-E + Auto / Preset slots A-E + Auto |
| 컨트롤 매핑 (핫키, MIDI, 서버 설정) / Control mappings (hotkeys, MIDI, server settings) | |

```json
{
  "version": 2,
  "platform": "windows",
  "exportDate": "2025-03-06T14:30:00Z",
  "appVersion": "4.5.4",
  "audioSettings": { /* plugins 키 제거됨 */ },
  "controlConfig": {
    "hotkeys": [...],
    "midi": [...],
    "server": {"websocketPort": 8765, "websocketEnabled": true}
  }
}
```

**Tier 2: Full Backup (`.dpfullbackup`, v2)**
| 포함 / Included |
|------|
| Tier 1 전체 내용 / All Tier 1 content |
| VST 플러그인 체인 (전체 상태) / VST plugin chain (full state) |
| 프리셋 슬롯 A-E + Auto (점유된 각 슬롯 JSON) / Preset slots A-E + Auto (JSON for each occupied slot) |

```json
{
  "version": 2,
  "type": "full",
  "platform": "windows",
  "exportDate": "...",
  "appVersion": "4.5.4",
  "audioSettings": {
    "recordingFolder": "C:\\Users\\...\\Documents\\DirectPipe Recordings",
    /* plugins 포함 */
  },
  "controlConfig": { /* ... */ },
  "presetSlots": {
    "A": { /* slot A JSON */ },
    "E": { /* slot E JSON */ },
    "*": { /* Auto slot JSON */ }
  }
}
```

#### 4.11.4 유지보수 / Maintenance (Settings > Maintenance)
| 기능 / Feature | 동작 / Action | 확인 / Confirmation |
|------|------|------|
| Full Backup | `.dpfullbackup`으로 전체 백업 / Full backup to `.dpfullbackup` | 파일 선택 / File chooser |
| Full Restore | `.dpfullbackup`에서 전체 복원. target settings 적용→complete VST prepare→disk/control/slot commit→single graph swap; prepare 실패는 무변경, commit/swap 실패는 recording folder 포함 외부 snapshot과 old runtime chain 롤백 / Full restore with target settings → complete VST prepare → disk/control/slot commit → one graph swap; readiness failure changes nothing, commit/swap failure restores external state (including recording folder) and the old chain | 확인 다이얼로그 / Confirmation dialog |
| Clear Plugin Cache | 스캔 캐시를 삭제하고 검색 폴더 설정은 유지 / Delete `plugin-cache.xml` and keep saved scan folder overrides in `plugin-folders.xml` | 확인 다이얼로그 / Confirmation dialog |
| Clear All Presets | `Slots/`와 `Presets/` 바로 아래 모든 파일을 삭제하고 활성 체인·슬롯 상태·프리로드 캐시를 초기화합니다. / Remove all files directly inside `Slots/` and `Presets/` including Auto, backups and temporary files. Reset the active chain, runtime slot state and preload cache. | 확인 다이얼로그 / Confirmation dialog |
| Factory Reset | 설정·컨트롤·프리셋(A–E와 Auto 포함)·스캔 캐시·검색 폴더 변경 사항·녹음 설정을 삭제하고 슬롯 및 프리로드 캐시를 초기화합니다. / Remove settings, controls, presets (including A–E and Auto), scan cache, scan folder overrides and recording configuration. Reset slot names, occupancy and preload state. WAV files in the default recording folder remain intact. | 확인 다이얼로그 / Confirmation dialog |

---

### 4.12 로깅 시스템 / Logging System

#### DirectPipeLogger
| 항목 / Item | 상세 / Details |
|------|------|
| 링 버퍼 / Ring Buffer | 최대 512개 대기 항목 / Max 512 pending entries |
| 인덱스 / Indices | `writeIdx_`, `readIdx_` (atomic<uint32_t>, 오버플로 안전 / overflow-safe) |
| 뮤텍스 / Mutex | `std::mutex writeMutex_` (MPSC 안전 / MPSC safe) |
| 로그 파일 / Log File | `%AppData%/DirectPipe/directpipe.log` |
| drain | 메시지 스레드에서만 호출. 모든 대기 라인 일괄 읽기 → 단일 TextEditor 삽입 → 단일 trim / Called only from message thread. Batch read all pending lines → single TextEditor insert → single trim |

#### 로그 카테고리 태그 / Log Category Tags
`[APP]`, `[AUDIO]`, `[VST]`, `[PRESET]`, `[ACTION]`, `[HOTKEY]`, `[MIDI]`, `[WS]`, `[HTTP]`, `[MONITOR]`, `[IPC]`, `[REC]`, `[CONTROL]`

#### 로그 레벨 / Log Levels
- `info(cat, msg)` → `"INF [CAT] {msg}"`
- `warn(cat, msg)` → `"WRN [CAT] {msg}"`
- `error(cat, msg)` → `"ERR [CAT] {msg}"`
- `audit(cat, msg)` → `"AUD [CAT] {msg}"` (Audit Mode 활성 시에만)

#### 스코프드 타이머 / Scoped Timer
```cpp
{ Log::Timer t("VST", "Chain swap"); ... }
// 스코프 종료 시 / On scope exit: "INF [VST] Chain swap (15ms)"
```

#### 로깅 제외 (스팸 방지) / Logging Exclusions (Spam Prevention)
- 고빈도 액션 / High-frequency actions: SetVolume, InputGainAdjust, SetPluginParameter
- Continuous MIDI 바인딩 / bindings

---

### 4.13 자동 업데이트 / Auto-Update

| 항목 / Item | 상세 / Details |
|------|------|
| 체크 / Check | 시작 시 백그라운드에서 GitHub `releases/latest`로 최신 정식판을 확인합니다. / A background check reads the latest stable release from GitHub `releases/latest` at startup. |
| 비교 / Comparison | 엄격한 `MAJOR.MINOR.PATCH` 비교. host가 공개 latest와 같거나 높으면 시작 알림 없음·downgrade 없음 / Strict semver; startup stays quiet when host is current/ahead, with no downgrade |
| 표시 / Display | Credit 라벨에 "NEW vX.Y.Z" (주황색) / "NEW vX.Y.Z" (orange) in credit label |
| 다이얼로그 / Dialog | [Update Now] (Windows only) / [View on GitHub] / [Later] |
| 업데이트 / Update | Windows: exact-name SHA-256 항목과 ZIP hash, staged product/version/format 신원을 검증한 뒤 backup·교체·rollback. Receiver VST3는 전체 bundle 교체. 사용 중인 정확한 경로를 재확인하며 다른 앱을 강제 종료하지 않음. host 동반 갱신만 기존 PID 대기·재시작 수행 / Verify exact checksum entry, archive hash and staged identities before backup/replacement/rollback; replace full VST3 bundles and recheck target locks without killing other apps. Combined host updates retain exact-PID wait/restart. macOS/Linux use the release page; manual browser downloads are outside in-app checksum enforcement. |
| 완료 확인 / Completion Verification | host: `_updated.flag`와 재시작 알림. Receiver-only: installer 결과를 현재 창에 표시하며 host 유지. 파일 설치 성공과 실제 OBS/audio 검증은 별도 / Host: `_updated.flag` after restart. Receiver-only: installer result shown without closing the host; file-install success is separate from OBS/audio acceptance. |
| 스레드 안전 / Thread Safety | running/finished atomic과 lifecycle mutex로 download worker 회수/재시도/종료를 직렬화하고, `checkForUpdate` `callAsync`는 `alive_` 플래그로 보호 / Running/finished atomics plus a lifecycle mutex serialize download-worker reap/retry/destruction; `alive_` guards `checkForUpdate` `callAsync` |

#### 4.13.1 Windows Receiver maintenance / Receiver 유지보수

**Settings > Update Receiver...** is an explicit check even when the host is
current. It inspects standard/registered paths and a user-chosen folder without
loading plugin code; the dialog lists exact destinations and versions. Build
outputs and unverified copies are not silently treated as installed targets.
Same/newer Receiver versions are retained. Protected destinations may need UAC.

The installer uses short unique sibling staging and rotated-backup paths. A
path-only preflight validates the verified archive and planned source, target,
backup, temporary and bundle-child paths before host exit; unsupported Windows
file-use inspection paths are rejected. Installation still rechecks identities,
hashes and file use before replacement. / 짧고 고유한 sibling 임시·이전 백업 경로를
사용하고 본체 종료 전에 패키지와 모든 예정 경로를 검사합니다. 지원하지 않는
긴 경로는 먼저 거부하며 실제 교체 시 파일 신원·해시·사용 여부도 재확인합니다.

If OBS or another app uses a target, **Retry / Later** lets the user finish the
session and close that app manually. No automatic app termination occurs.
Receiver-only maintenance leaves DirectPipe running. Routine startup behavior
stays quiet when no newer host exists. The 4.3.0 updater replaces only the host;
after launching the updated host, use **Settings > Update Receiver...** to update Receivers
too. / 4.3.0 최초 자동 갱신은 본체만 교체하므로 업데이트된 본체 실행 후 Settings에서
Receiver도 갱신해야 합니다. See [4.4.0 scope](MULTI_RECEIVER_4_4_0.md).

host가 최신이어도 Settings에서 Receiver만 명시적으로 확인합니다. 사용자 폴더와
정확한 경로·버전을 먼저 검토하고, 사용 중이면 앱을 직접 종료한 뒤 Retry하거나
Later로 미룹니다. 시작 알림·강제 종료·다운그레이드는 추가하지 않습니다.

---

### 4.14 시스템 기능 / System Features

| 기능 / Feature | 상세 / Details |
|------|------|
| **시스템 시작 / System Startup** | Windows: 따옴표로 감싼 실행 파일 command를 레지스트리 `HKCU\...\Run\DirectPipe`에 저장 / quoted executable command in Registry `HKCU\...\Run\DirectPipe`. macOS: LaunchAgent (`~/Library/LaunchAgents/com.directpipe.host.plist`). Linux: `~/.config/autostart/directpipe.desktop`. 트레이 메뉴 + Settings 탭에서 토글 / Toggle in tray menu + Settings tab |
| **단일 인스턴스 / Single Instance** | `moreThanOneInstanceAllowed()` = false. `--scan` 인자 시에만 복수 허용 / Multiple instances only with `--scan` argument. 포터블 모드에서는 true (다중 인스턴스 허용, 폴더별 InterProcessLock으로 같은 폴더 중복만 차단) / true in portable mode (multiple instances allowed, per-folder InterProcessLock blocks same-folder duplicates only) |
| **프로세스 우선순위 / Process Priority** | `HIGH_PRIORITY_CLASS` |
| **포터블 모드 / Portable Mode** | exe 옆 `portable.flag` → 설정을 `./config/`에 저장 / `portable.flag` next to exe → config stored in `./config/`. `ControlMappingStore::getConfigDirectory()` 사용 / used |
| **다중 인스턴스 외부 제어 / Multi-Instance External Control** | Windows: Named Mutex. macOS/Linux: file-based lock. 외부 제어(핫키/MIDI/WS/HTTP) 충돌 방지 / Prevents external control (hotkey/MIDI/WS/HTTP) conflicts. 일반 모드 실행 중 → 포터블 Audio Only / Normal mode running → portable Audio Only. 포터블 제어 중 → 일반 모드 차단 / Portable controlling → normal mode blocked. 포터블 2개+ → 첫 번째만 제어 / 2+ portables → only first gets control. 타이틀 바 / Title bar "(Audio Only)", 상태 바 주황색 / status bar orange "Portable", 트레이 / tray "(Portable/Audio Only)" 표시 / display |
| **콤보박스 새로고침 / ComboBox Refresh** | `addMouseListener(this, true)` → `mouseDown`에서 `scanForDevices()` + 목록 재빌드 / `scanForDevices()` + list rebuild in `mouseDown`. `eventComponent` 체크로 배경 클릭 방지 / `eventComponent` check prevents background click. 소멸자에서 `removeMouseListener` / `removeMouseListener` in destructor |

---

## 5. 기술 스택 / Tech Stack

| 항목 / Item | 기술 / Technology | 버전 / Version |
|------|------|------|
| 언어 / Language | C++17 | — |
| 프레임워크 / Framework | JUCE | 7.0.12 |
| 빌드 / Build | CMake | 3.22+ |
| 오디오 / Audio (Windows) | WASAPI Shared + Low Latency (IAudioClient3) + Exclusive | Windows 내장 / built-in |
| 오디오 / Audio (Windows) | ASIO — Steinberg ASIO SDK | `thirdparty/asiosdk/common` |
| 오디오 / Audio (macOS) | CoreAudio | macOS 내장 / built-in |
| 오디오 / Audio (Linux) | ALSA, JACK | Linux 내장 / built-in |
| VST2 | VST2 SDK | 2.4 |
| VST3 | JUCE 내장 VST3 지원 / JUCE built-in VST3 support | — |
| WebSocket | JUCE StreamingSocket + RFC 6455 | 커스텀 SHA-1 / Custom SHA-1 |
| HTTP | JUCE StreamingSocket 수동 파싱 / manual parsing | — |
| Stream Deck | @elgato/streamdeck SDK | v2.0.1 (SDKVersion 3) |
| Stream Deck WebSocket | ws (npm) | v8.23.4 |
| 번들러 / Bundler | Rollup | v4.59.0 |
| 테스트 / Testing | Google Test | — |
| IPC | SharedMemory + lock-free RingBuffer | Windows: CreateFileMapping, macOS: `shm_open`, Linux: POSIX shm |

---

## 6. 파일 구조 / File Structure

```
DirectPipe/
├── core/                           → IPC 라이브러리 / IPC library
│   └── include/directpipe/
│       ├── Constants.h             → SHM_NAME, DEFAULT_BUFFER_FRAMES 등 / etc.
│       ├── Protocol.h              → DirectPipeHeader (64바이트 정렬 / 64-byte aligned)
│       ├── RingBuffer.h            → SPSC lock-free 링 버퍼 / ring buffer
│       ├── FanOut.h                → 최대 8개 독립 Receiver 큐 / Up to eight independent Receiver queues
│       └── SharedMemory.h          → Windows 공유 메모리 / shared memory + NamedEvent
│
├── host/                           → JUCE 메인 앱 / JUCE main app
│   ├── Resources/                  → 아이콘 / Icons (16~512px PNG + SVG)
│   └── Source/
│       ├── Main.cpp                → 앱 진입점, 트레이, 스캐너 모드 / App entry point, tray, scanner mode
│       ├── MainComponent.h/cpp     → 메인 UI 레이아웃, 헬퍼 클래스에 책임 위임 / Main UI layout, delegates responsibilities to helper classes
│       ├── ActionResult.h          → 성공/실패 반환 타입 / Success/failure return type (ok/fail/bool 변환 / conversion)
│       ├── Audio/
│       │   ├── AudioEngine.h/cpp       → 오디오 콜백, 장치 관리, 재연결, XRun / Audio callback, device management, reconnection, XRun
│       │   ├── VSTChain.h/cpp          → 플러그인 체인, 그래프, 비동기 로딩 / Plugin chain, graph, async loading
│       │   ├── OutputRouter.h/cpp      → 모니터 출력 라우팅 / Monitor output routing
│       │   ├── MonitorOutput.h/cpp     → 별도 shared-mode 모니터 장치 / Separate shared-mode monitor device
│       │   ├── AudioRingBuffer.h       → Lock-free 스테레오 링 버퍼 / Lock-free stereo ring buffer
│       │   ├── AudioRecorder.h/cpp     → WAV 녹음 / WAV recording (ThreadedWriter)
│       │   ├── PluginPreloadCache.h/cpp → 슬롯 백그라운드 프리로드 / Slot background preloading
│       │   ├── LatencyMonitor.h        → 실시간 레이턴시/CPU 측정 / Real-time latency/CPU measurement
│       │   ├── SafetyLimiter.h/cpp     → RT-safe 글로벌 Safety Guard (legacy naming) / RT-safe global Safety Guard (legacy naming)
│       │   ├── DeviceState.h           → 장치 연결 상태 enum 상태 머신 / Device connection state enum state machine
│       │   ├── BuiltinFilter.h/cpp     → HPF+LPF 오디오 프로세서 / HPF+LPF audio processor
│       │   ├── BuiltinNoiseRemoval.h/cpp → RNNoise 기반 노이즈 제거 / RNNoise-based noise removal
│       │   ├── BuiltinAutoGain.h/cpp   → LUFS 기반 자동 게인 제어 / LUFS-based auto gain control
│       │   └── PluginLoadHelper.h      → 크로스 플랫폼 VST 로딩 헬퍼 / Cross-platform VST loading helper
│       ├── Control/
│       │   ├── ActionDispatcher.h      → 19개 Action enum, 메시지 스레드 디스패치 / 19 Action enums, message thread dispatch
│       │   ├── ActionHandler.h/cpp     → 중앙 액션 이벤트 처리 / Central action event handling (MainComponent에서 추출 / extracted from MainComponent)
│       │   ├── SettingsAutosaver.h/cpp → dirty-flag + 디바운스 자동 저장 / dirty-flag + debounce auto-save (MainComponent에서 추출 / extracted from MainComponent)
│       │   ├── ControlManager.h        → 컨트롤 핸들러 소유 / Control handler ownership, configStore_
│       │   ├── ControlMapping.cpp      → 기본 핫키 12개 / 12 default hotkeys
│       │   ├── WebSocketServer.h/cpp   → RFC 6455, UDP 디스커버리 / discovery, 19 명령 / commands
│       │   ├── HttpApiServer.cpp       → REST API, 23 엔드포인트 / endpoints, CORS
│       │   ├── HotkeyHandler.h/cpp     → RegisterHotKey, 글로벌 핫키 / global hotkeys
│       │   ├── MidiHandler.h/cpp       → CC/Note, Learn, 4 바인딩 타입 / 4 binding types
│       │   ├── StateBroadcaster.h/cpp  → `data` 최상위 27필드 상태 JSON / 27 top-level `data` fields, 해시 기반 더티 체크 / hash-based dirty check
│       │   ├── DirectPipeLogger.h/cpp  → 링 버퍼 로깅 / Ring buffer logging, 13 카테고리 / categories
│       │   └── Log.h/cpp              → 로그 유틸리티 / Log utilities, 스코프드 타이머 / scoped timer
│       ├── IPC/
│       │   └── SharedMemWriter.h/cpp   → RT-safe IPC 쓰기, 인터리브 변환 / RT-safe IPC write, interleaved conversion
│       └── UI/
│           ├── AudioSettings.h/cpp     → 5종 드라이버 / 5 driver types, ASIO 채널 / channels, SR/BS
│           ├── OutputPanel.h/cpp       → 모니터 + IPC + 녹음 UI / Monitor + IPC + recording UI
│           ├── ControlSettingsPanel.h/cpp → 3 서브탭 컨테이너 / 3 sub-tab container (탭별 별도 클래스 / separate class per tab)
│           ├── HotkeyTab.h/cpp         → 핫키 설정 탭 / Hotkey settings tab (ControlSettingsPanel에서 추출 / extracted from ControlSettingsPanel)
│           ├── MidiTab.h/cpp           → MIDI 설정 탭 / MIDI settings tab (ControlSettingsPanel에서 추출 / extracted from ControlSettingsPanel)
│           ├── StreamDeckTab.h/cpp     → Stream Deck 설정 탭 / Stream Deck settings tab (ControlSettingsPanel에서 추출 / extracted from ControlSettingsPanel)
│           ├── PresetSlotBar.h/cpp     → 프리셋 슬롯 A-E 버튼 바 / Preset slot A-E button bar (MainComponent에서 추출 / extracted from MainComponent)
│           ├── StatusUpdater.h/cpp     → 상태 바 업데이트 / Status bar updates (MainComponent에서 추출 / extracted from MainComponent)
│           ├── UpdateChecker.h/cpp     → 백그라운드 업데이트 체크 / Background update checker (MainComponent에서 추출 / extracted from MainComponent)
│           ├── PluginChainEditor.h/cpp → 드래그드롭, 바이패스, GUI 편집 / Drag-drop, bypass, GUI editing
│           ├── PluginScanner.h/cpp     → Out-of-process 스캔, 검색/정렬 / Out-of-process scan, search/sort
│           ├── PresetManager.h/cpp     → 슬롯 A-E, 자동 저장 / Slots A-E, auto-save, Copy/Delete
│           ├── LevelMeter.h/cpp        → RMS 미터, 피크 홀드, 스무딩 / RMS meter, peak hold, smoothing
│           ├── LogPanel.h/cpp          → 로그 뷰어, 유지보수, 팩토리 리셋 / Log viewer, maintenance, factory reset
│           ├── NotificationBar.h/cpp   → 컬러코딩 알림, 자동 페이드 / Color-coded notifications, auto-fade
│           ├── DirectPipeLookAndFeel.h/cpp → 다크 테마, CJK 폰트 / Dark theme, CJK fonts
│           ├── SettingsExporter.h/cpp  → 2단계 백업 / 2-tier backup (.dpbackup / .dpfullbackup)
│           ├── FilterEditPanel.h/cpp   → 내장 필터 편집 패널 / Built-in filter edit panel
│           ├── NoiseRemovalEditPanel.h/cpp → 노이즈 제거 편집 패널 / Noise removal edit panel
│           ├── AGCEditPanel.h/cpp      → 자동 게인 제어 편집 패널 / Auto gain control edit panel
│           └── DeviceSelector.h/cpp    → 오디오 장치 선택 위젯 / Audio device selection widget
│
├── plugins/receiver/               → DirectPipe Receiver (VST2/VST3/AU)
│   └── Source/
│       ├── PluginProcessor.h/cpp   → IPC 소비자, 5 버퍼 프리셋, 페이드아웃 / IPC consumer, 5 buffer presets, fade-out
│       └── PluginEditor.h/cpp      → 240×216 UI, 연결·한도·호환/SR 경고 / Connection, limit, compatibility and SR status
│
├── com.directpipe.directpipe.sdPlugin/ → Stream Deck 플러그인 / Stream Deck plugin
│   ├── manifest.json               → SDKVersion 3, 10 액션 / actions, v4.5.4.0
│   ├── package.json                → ws v8.21, @elgato/streamdeck v2.0.1
│   └── src/
│       ├── plugin.js               → 진입점, UDP 디스커버리, 상태 관리 / Entry point, UDP discovery, state management
│       ├── websocket-client.js     → WS 클라이언트, 재연결, 상태 확인 / WS client, reconnect, state check
│       └── actions/                → 10개 SingletonAction 클래스 / 10 SingletonAction classes
│
├── tests/                          → Google Test (core + host + endpoint; current count is generated with `ctest -N`)
├── tools/                          → midi-test.py, pre-release-test.sh, pre-release-dashboard.html
├── docs/                           → USER_GUIDE, CONTROL_API, STREAMDECK_GUIDE 등 / etc.
└── dist/                           → 빌드 산출물 / Build artifacts + .streamDeckPlugin
```

---

## 7. 경쟁 포지셔닝 / Competitive Positioning

### DirectPipe는 이것이다 / DirectPipe IS
- 마이크 전용 경량 VST 호스트 / A lightweight VST host dedicated to microphones
- 방송자를 위한 마이크 리모컨 / A mic remote control for broadcasters
- LightHost의 정통 후계자 / The legitimate successor to LightHost

### DirectPipe는 이것이 아니다 / DirectPipe IS NOT
- 멀티채널 소프트웨어 믹서 / A multi-channel software mixer (Wave Link)
- 가상 오디오 라우터 / A virtual audio router (VoiceMeeter)
- DAW (Reaper, Ableton)
- 하드웨어 번들 소프트웨어 / Hardware-bundled software (GoXLR)

### 핵심 차별점 / Key Differentiators
1. **5종 외부 제어 통합 / 5 External Control Types Unified** — 핫키/MIDI/Stream Deck/HTTP/WebSocket을 한 프로그램에서 / Hotkeys/MIDI/Stream Deck/HTTP/WebSocket all in one program
2. **프리셋 전환 / Preset Switching** — A-E 슬롯과 프리로드, Keep-Old-Until-Ready 유지 및 상태 복원 구간 보호. 시간은 플러그인에 따라 다름 / A-E slots, preloading and Keep-Old-Until-Ready with guarded state restore; timing depends on plugins
3. **DirectPipe Receiver** — 가상 케이블 없이 OBS 직접 연결 / Direct OBS connection without virtual cables (SharedMemory IPC, VST2/VST3/AU)
4. **포터블 / Portable** — 설치 없이, 시스템 변경 없이 단일 exe 실행 / Single exe, no installation, no system changes
5. **오픈소스 / Open Source** — GPL v3, 누구나 기여 가능 / GPL v3, anyone can contribute
