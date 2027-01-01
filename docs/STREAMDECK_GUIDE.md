# DirectPipe Stream Deck Plugin / 스트림 덱 플러그인

> **DirectPipe 4.5.7 · Stream Deck 4.5.7.0** · [로컬 검증 / Local checks](RELEASE_4_5_7.md)

> **4.4.0.0** — Action IDs, saved settings and the control protocol are unchanged. Receiver upkeep is available through the Windows host **Settings > Update Receiver...**, separately from Stream Deck installation. The 4.3.0 host updater replaces only the host; update Receivers after launching 4.4.0. / 액션·설정·프로토콜은 유지합니다. 4.3.0 자동 갱신은 본체만 교체하므로 4.4.0 실행 후 Windows Settings에서 Receiver도 갱신하세요.

## Overview / 개요

The DirectPipe Stream Deck plugin connects to the host via WebSocket and provides 10 actions for controlling the VST host remotely.

DirectPipe Stream Deck 플러그인은 WebSocket으로 호스트에 연결하여 10가지 액션으로 VST 호스트를 원격 제어한다.

| Action / 액션 | Description / 설명 |
|---------------|-------------------|
| **Bypass Toggle** | Toggle VST plugin bypass. Long-press for master bypass. / 플러그인 Bypass 토글. 길게 누르면 마스터 Bypass. |
| **Panic Mute** | Mute all outputs instantly. / 전체 출력 즉시 뮤트. |
| **Volume Control** | Mute toggle, volume up/down, or dial adjust. / 뮤트 토글, 볼륨 +/-, 다이얼 조절. |
| **Preset Switch** | Switch preset slot (A-E) or cycle presets. / 프리셋 슬롯 전환 또는 순환. |
| **Monitor Toggle** | Toggle monitor output (headphones) on/off. / 모니터 출력(헤드폰) 켜기/끄기. |
| **Recording Toggle** | Start/stop audio recording to WAV. Shows elapsed time. / 오디오 녹음 시작/중지. 경과 시간 표시. |
| **IPC Toggle** | Toggle IPC output (DirectPipe Receiver) on/off. / IPC 출력(DirectPipe Receiver) 켜기/끄기. |
| **Performance Monitor** | Display total estimated latency (including active-chain reported PDC), CPU usage, XRun count. Button press resets XRun counter. / 활성 chain 보고 PDC를 포함한 총 추정 레이턴시, CPU 사용률, XRun 카운터 표시 |
| **Plugin Parameter** *(SD+)* | Control individual VST plugin parameters via SD+ dial. / SD+ 다이얼로 개별 VST 플러그인 파라미터 제어. |
| **Preset Bar** *(SD+)* | Show current preset slot name on SD+ touchscreen, cycle presets with dial. / SD+ 터치스크린에 현재 프리셋 슬롯 이름 표시, 다이얼로 프리셋 순환. |

---

## Prerequisites / 요구 사항

- **DirectPipe** running with WebSocket server enabled (port 8765) / DirectPipe 실행 중 (WebSocket 서버 활성화)
- **Elgato Stream Deck** software v7.1+ for the 4.5.7.0 plug-in / 4.5.7.0 플러그인은 Stream Deck 소프트웨어 v7.1+ 필요
- **Node.js** v24 (runtime provided by Stream Deck) / Node.js v24 (Stream Deck이 런타임 제공)

---

## Installation / 설치

### Option A: Packaged Plugin / 패키지 설치

1. Double-click `dist/com.directpipe.directpipe.streamDeckPlugin` / 패키지 파일 더블클릭
2. Stream Deck software installs it automatically / 자동 설치

### Option B: Manual Install / 수동 설치

1. Copy `com.directpipe.directpipe.sdPlugin/` folder to the Stream Deck plugins directory: / 플러그인 디렉토리에 복사:
   ```
   Windows: %APPDATA%\Elgato\StreamDeck\Plugins\com.directpipe.directpipe.sdPlugin
   macOS:   ~/Library/Application Support/com.elgato.StreamDeck/Plugins/com.directpipe.directpipe.sdPlugin
   ```

2. Install dependencies: / 의존성 설치:
   ```bash
   cd com.directpipe.directpipe.sdPlugin
   npm install
   ```

3. Restart Stream Deck software. / Stream Deck 소프트웨어 재시작.

---

## Connection / 연결

Connects via WebSocket on `ws://localhost:8765`. / WebSocket으로 연결.

### Auto-Reconnect / 자동 재연결

Discovery and user actions trigger immediate retries; ordinary disconnects use exponential backoff rather than fixed-interval availability polling. / discovery와 사용자 조작은 즉시 재시도를 트리거하고, 일반 연결 해제는 고정 주기 availability polling 대신 exponential backoff를 사용합니다.

- **UDP Discovery**: The plugin binds UDP 8767 before its first WebSocket attempt. DirectPipe announces `DIRECTPIPE_READY:<actualPort>` immediately and every 2 seconds while running, so plugin restarts still discover fallback ports 8766-8770. / 플러그인은 첫 WebSocket 연결 전에 UDP 8767을 bind합니다. DirectPipe는 시작 즉시, 그리고 실행 중 2초마다 실제 포트를 알려 플러그인을 나중에 재시작해도 fallback 포트 8766-8770을 찾습니다.
- **Reconnect on input** · When the host is unavailable, a button or dial can request an immediate retry. The plug-in drops the command. / 연결이 끊겼을 때 버튼이나 다이얼을 조작하면 즉시 재연결을 시도할 수 있습니다. 그때 입력한 명령은 저장하지 않습니다.
- Wait for a volume reading before turning its dial. Early turns and parameter resets cannot change a new connection. / 볼륨 값이 표시된 후 다이얼을 돌리세요. 그 전에 돌린 값이나 파라미터 초기화 요청은 새 연결로 전달되지 않습니다.
- **Startup**: Initial `connect()` on plugin load — connects immediately if DirectPipe is already running. / 플러그인 시작 시 1회 연결 시도 — DirectPipe가 이미 실행 중이면 즉시 연결.
- Commands expire while disconnected or awaiting fresh state. Press again when status returns. / 연결이 끊겼거나 새 상태를 받기 전에는 명령을 버립니다. 상태가 표시되면 다시 누르세요.

While disconnected, all buttons show an alert indicator. / 연결 해제 시 모든 버튼에 경고 표시.

### Custom Port / 포트 변경

Edit `DIRECTPIPE_WS_URL` in `src/plugin.js`: / `src/plugin.js`에서 수정:

```javascript
const DIRECTPIPE_WS_URL = "ws://localhost:8770";
```

---

## Actions / 액션

### Bypass Toggle / 바이패스 토글

**UUID:** `com.directpipe.directpipe.bypass-toggle`

- **Short press** — Toggle bypass for configured plugin index / 짧게 누름 -> 설정된 플러그인 Bypass
- **Long press** (>500ms) — Toggle master bypass / 길게 누름 -> 마스터 Bypass

**Display:** Plugin name + "Bypassed" or "Active". Master bypass shows "MASTER Bypassed". / 플러그인 이름 + 상태 표시.

**Settings (Property Inspector):**
- `pluginNumber` — Plugin number (1-based in PI, converted to 0-based internally) / 플러그인 번호 (PI에서 1부터 시작)

---

### Panic Mute / 패닉 뮤트

**UUID:** `com.directpipe.directpipe.panic-mute`

- **Press** — Toggle panic mute on all outputs / 전체 출력 뮤트 토글
- **Action payload** — Sends explicit desired state when current state is known (`{"muted": true/false}`), falls back to legacy toggle when unknown. / 현재 상태를 알 수 있을 때는 명시적 목표 상태(`{"muted": true/false}`)를 전송하고, 미확정 상태에서는 레거시 토글로 폴백

**Display:** State 0 = "MUTE" (normal), State 1 = "MUTED" (red indicator) / 상태 표시

No settings required. / 설정 불필요.

---

### Volume Control / 볼륨 제어

**UUID:** `com.directpipe.directpipe.volume-control`

Supports both Keypad and SD+ Encoder (dial). / 키패드와 SD+ 인코더 (다이얼) 모두 지원.

**Keypad modes:**
- **Mute Toggle mode** — Press to toggle mute for target / 뮤트 토글 모드
- **Volume Up mode** — Press to increase volume by step size / 볼륨 Up 모드
- **Volume Down mode** — Press to decrease volume by step size / 볼륨 Down 모드

**Encoder (Stream Deck+):**
- **Dial rotate** — Adjust volume +/-5% per tick with optimistic local update (instant LCD feedback) / 다이얼 회전 -> 볼륨 +-5% 조절 (즉시 LCD 반영)
- **Dial press** — Mute toggle for target / 다이얼 누름 -> 뮤트 토글
- **LCD display** — Shows target name, volume value, progress indicator. Shows "MUTED" when muted. / LCD에 대상 이름, 볼륨, 프로그레스 바 표시. 뮤트 시 "MUTED".

**Display:** Target name + volume % (or x multiplier for input) or "MUTED". Input gain shows x0.00-x2.00 format. / 대상 이름 + 볼륨 % (입력은 x배수) 또는 "MUTED".

**Settings (Property Inspector):**
- `target` — `"monitor"` (default), `"output"`, or `"input"` / 대상 선택
- `mode` — `"mute"` (default), `"volume_up"`, or `"volume_down"` / 버튼 동작 모드
- `step` — 1-25% (default: 5%) / 볼륨 스텝 크기

**Input mute detection:** When target is `"input"`, checks both `muted` and `input_muted` fields from state. / 입력 대상일 때 `muted`와 `input_muted` 모두 확인.

---

### Monitor Toggle / 모니터 토글

**UUID:** `com.directpipe.directpipe.monitor-toggle`

- **Press** — Toggle monitor output (headphones) on/off / 모니터 출력 토글

**Display:** State 0 = "MON ON", State 1 = "MON OFF" / 상태 표시

No settings required. / 설정 불필요.

---

### Preset Switch / 프리셋 전환

**UUID:** `com.directpipe.directpipe.preset-switch`

- **With slot configured** — Switch to specific slot (A-E) / 슬롯 설정 시 -> 해당 슬롯으로 전환
- **With "cycle" or no config** — Cycle to next preset / 미설정 또는 "cycle" -> 다음 프리셋 순환
- **With preset index** — Load preset by index / 프리셋 인덱스로 로드

**Display:** Slot label (A-E) with "[A] Active" for active slot / 슬롯 라벨 + 활성 표시

**Settings (Property Inspector):**
- `slotIndex` — 0-4 for specific slot (A-E), or `"cycle"` for cycling / 슬롯 번호 또는 "cycle"

---

### Recording Toggle / 녹음 토글

**UUID:** `com.directpipe.directpipe.recording-toggle`

- **Press** — Start or stop recording processed audio to WAV / 녹음 시작/중지

**Display** — The idle button shows `REC`. During recording it shows the elapsed time, for example `REC 01:23`. Returning to idle does not confirm that the WAV was saved. Check DirectPipe for **WAV error** if a take stops unexpectedly in 4.5.4.

대기 중에는 `REC`, 녹음 중에는 `REC 01:23`처럼 경과 시간을 표시합니다. 버튼이 대기로 돌아와도 WAV 저장 성공 여부는 알 수 없습니다. 4.5.4에서 예상보다 일찍 녹음이 끝났다면 DirectPipe의 **WAV error** 표시를 확인하세요.

No settings required. / 설정 불필요.

---

### IPC Toggle / IPC 토글

**UUID:** `com.directpipe.directpipe.ipc-toggle`

- **Press** — Toggle IPC output (DirectPipe Receiver) on/off / IPC 출력(DirectPipe Receiver) 켜기/끄기 토글

**Display:** State 0 = "IPC ON" (enabled), State 1 = "IPC OFF" (disabled) / 상태 표시

No settings required. / 설정 불필요.

> **Receiver VST 동작 원리**: Receiver VST는 입력 버스가 없는 출력 전용 플러그인입니다. OBS 오디오 소스의 마이크 입력이나 앞단 필터는 무시되고, DirectPipe에서 IPC로 전송된 오디오만 출력됩니다. IPC Toggle은 이 전송을 켜고 끄는 역할을 합니다 — OBS 방송 마이크의 독립적인 뮤트 버튼으로 활용할 수 있습니다.
>
> **Receiver VST behavior**: The Receiver VST is an output-only plugin with no input bus. OBS source audio and preceding filters are ignored — only audio sent from DirectPipe via IPC is output. IPC Toggle controls this feed, effectively acting as an independent mute button for your OBS stream mic.

> **4.4.0 다중 수신 / Multiple Receivers**: IPC Toggle은 최대 8개 독립 수신과
> legacy 수신에 대한 **공통 전송 스위치**입니다. 특정 Receiver 하나를 고르는
> Stream Deck 액션은 추가되지 않았습니다. 한 곳만 끄려면 Receiver의 로컬 Mute를
> 사용합니다. / IPC Toggle controls all Receiver destinations together. Existing
> action IDs/settings are unchanged; use local Receiver Mute for one instance.

---

### Performance Monitor / 성능 모니터

**UUID:** `com.directpipe.directpipe.performance-monitor`

Supports both Keypad and SD+ Encoder (dial). / 키패드와 SD+ 인코더 (다이얼) 모두 지원.

- **Keypad press** — Reset XRun counter / XRun 카운터 초기화
- **Encoder dial press** — Reset XRun counter / XRun 카운터 초기화

**Display:** Shows total estimated latency (ms; driver-reported input/output latency with per-direction one-buffer fallback + active-chain reported PDC), CPU usage (%), and XRun count. Callback execution time is a CPU/XRun diagnostic, not an added path-delay term. This is not hardware loopback measurement and excludes Receiver/OBS buffering. / 총 추정 레이턴시, CPU 사용률, XRun 카운터 표시.

**Settings (Property Inspector):**
- `displayMode` — `"all"` (default), `"latency"`, or `"cpu"` / 표시 모드 선택
  - **All** — Latency, CPU and XRuns in the last 60 seconds. `XR:N/A` means the host has no valid XRun reading. / 레이턴시, CPU, 최근 60초간의 XRun 수를 표시합니다. 유효한 측정값이 없으면 `XR:N/A`가 표시됩니다.
  - **Latency** or **CPU** — Show only the selected value on the key. / 키에는 선택한 값만 표시합니다.

The encoder display always includes sample rate, buffer size, latency and CPU. **All** adds the XRun count. / 다이얼 화면에는 샘플레이트, 버퍼 크기, 레이턴시, CPU가 항상 표시됩니다. **All** 모드에서는 XRun 수도 표시됩니다.

---

### Plugin Parameter / 플러그인 파라미터 *(SD+ only / SD+ 전용)*

**UUID:** `com.directpipe.directpipe.plugin-param`

SD+ Encoder only — requires Stream Deck+ hardware. / SD+ 인코더 전용 — Stream Deck+ 하드웨어 필요.

- **Dial rotate** — Adjust selected plugin parameter value (0-100%) / 다이얼 회전 -> 파라미터 값 조절 (0-100%)
- **Dial press** — Reset to the default reported by the VST parameter / 다이얼 누름 -> VST 파라미터가 보고한 기본값으로 초기화

**Display (LCD):** Reads the current normalized value from DirectPipe when the action appears, its settings change, or a preset/chain state changes. If the value cannot be read, rotation is blocked instead of assuming 50%. / 액션 표시·설정 변경·프리셋/체인 상태 변경 시 DirectPipe에서 현재 정규화 값을 다시 읽습니다. 값을 읽지 못하면 50%를 가정하지 않고 회전을 차단합니다.

**Settings (Property Inspector):**
- `pluginIndex` — Plugin to control (dynamic dropdown, populated from DirectPipe) / 제어할 플러그인 (동적 드롭다운, DirectPipe에서 로드)
- `paramIndex` — Parameter to control (dynamic dropdown, populated after plugin selection) / 제어할 파라미터 (동적 드롭다운, 플러그인 선택 후 로드)

> **Note**: Plugin and parameter dropdowns require DirectPipe to be running. The PI fetches the plugin list from `GET /api/plugins` and parameters from `GET /api/plugin/:idx/params`.
>
> **참고**: 플러그인 및 파라미터 드롭다운은 DirectPipe가 실행 중이어야 합니다. PI가 `GET /api/plugins`에서 플러그인 목록을, `GET /api/plugin/:idx/params`에서 파라미터 목록을 가져옵니다.

---

### Preset Bar / 프리셋 바 *(SD+ only / SD+ 전용)*

**UUID:** `com.directpipe.directpipe.preset-bar`

SD+ Encoder only — requires Stream Deck+ hardware. / SD+ 인코더 전용 — Stream Deck+ 하드웨어 필요.

- **Dial rotate** — Cycle through preset slots A-E / 다이얼 회전 -> 프리셋 슬롯 A-E 순환
- **Display (LCD)** — Shows current preset slot name (e.g., "A|게임") / 현재 프리셋 슬롯 이름 표시

No settings required. / 설정 불필요.

---

## 활용 예시 / Usage Scenarios

Stream Deck에 DirectPipe 액션을 배치하면 방송 중 **물리 버튼으로 마이크를 완전 제어**할 수 있습니다.

With DirectPipe actions on your Stream Deck, you get **full physical button control of your microphone** during streams.

### 권장 레이아웃 / Recommended Layout

VB-Cable(Discord) + DirectPipe Receiver(OBS) + Monitor(헤드폰)를 동시 사용하는 듀얼 앱 설정 (macOS/Linux에서는 BlackHole, PipeWire 등 플랫폼 가상 오디오 장치 사용):

Dual-app setup with VB-Cable (Discord) + DirectPipe Receiver (OBS) + Monitor (headphones). On macOS/Linux, use platform virtual audio devices (BlackHole, PipeWire, etc.) instead of VB-Cable:

```
┌───────────────────────────────────────┐
│ [🔴 PANIC]  [🎙 IPC]   [🔇 MUTE]    │
│  Panic Mute  IPC Toggle  Volume(mute) │
│              (OBS 마이크)  (Discord)    │
│                                       │
│ [A|게임]  [B|토크]  [C|노래]          │
│  Preset A   Preset B   Preset C       │
│                                       │
│ [🎧 MON]  [⏺ REC]   [🔄 다이얼]     │
│ Monitor    Recording   Volume(dial)   │
│ Toggle     Toggle      (SD+)          │
└───────────────────────────────────────┘
```

### 시나리오: 방송 중 개별 뮤트 / Independent Mute During Stream

| 상황 | 누르는 버튼 | 결과 |
|------|-----------|------|
| OBS만 뮤트 (Discord 유지) | **IPC Toggle** | OBS 마이크 OFF, Discord 통화 유지 |
| Discord만 뮤트 (OBS 유지) | **Volume (Mute, target: output)** | Discord 마이크 OFF, OBS 방송 유지 |
| 전체 긴급 차단 | **Panic Mute** | 모든 출력 즉시 뮤트 + 컨트롤 잠금 |
| 긴급 차단 해제 | **Panic Mute** (다시) | 이전 ON/OFF 상태 자동 복원 |
| 상황 전환 | **Preset A/B/C** | VST 체인 즉시 전환 (모든 출력에 적용) |

> **Tip**: Volume Control의 target을 `output`으로 설정하면 Discord(VB-Cable 등 가상 오디오) 마이크의 뮤트 버튼이 됩니다. `monitor`로 설정하면 헤드폰 모니터의 뮤트 버튼이 됩니다. 이렇게 하면 IPC Toggle(OBS), Volume-mute-output(Discord), Monitor Toggle(헤드폰)으로 **3개 출력을 각각 독립 제어**할 수 있습니다.
>
> **Tip**: Set Volume Control target to `output` for a Discord (VB-Cable or equivalent virtual audio) mute button. Set to `monitor` for headphone mute. Combined with IPC Toggle (OBS), you get **3 independent mute buttons** — one per output path.

---

## Technical Details / 기술 세부사항

### SDK Version / SDK 버전

Built with `@elgato/streamdeck` v2.0.1 (npm), SDKVersion 3 in manifest, plugin version 4.5.7.0. Uses `SingletonAction` class-based architecture. / `@elgato/streamdeck` v2.0.1 (npm), manifest SDKVersion 3, 플러그인 버전 4.5.7.0. SingletonAction 클래스 기반 아키텍처.

### WebSocket 클라이언트 / WebSocket Client (`websocket-client.js`)

- EventEmitter-based: `connected`, `disconnected`, `state`, `error`, `message` events / 이벤트 기반
- Ping keepalive every 15s / 15초마다 핑 유지
- Commands expire while disconnected or awaiting fresh state. Press again when status returns. / 연결이 끊겼거나 새 상태를 받기 전에는 명령을 버립니다. 상태가 표시되면 다시 누르세요.
- Immediate `reconnectNow()` on UDP discovery or user action, plus 2-10s exponential-backoff retries after ordinary disconnects / UDP discovery 또는 사용자 조작 시 즉시 `reconnectNow()`, 일반 연결 해제 후에는 2-10초 exponential-backoff 재시도

### Settings Cache / 설정 캐시

Actions with configurable displays use settings cached from `onWillAppear` and `onDidReceiveSettings`. The host refreshes its UI at 30 Hz. It pushes control changes immediately and sends telemetry-only updates at most four times per second when rounded values change.

표시 방식을 설정할 수 있는 액션은 `onWillAppear`와 `onDidReceiveSettings`에서 받은 설정을 캐시합니다. 본체의 UI 갱신 주기는 30Hz입니다. 제어 변경은 바로 전송하며 측정값만 바뀌면 구간별 반올림 값이 달라졌을 때 초당 최대 네 번 전송합니다.

---

## File Structure / 파일 구조

```
com.directpipe.directpipe.sdPlugin/
  manifest.json               SDK v3 plugin manifest / 플러그인 매니페스트
  package.json                Node.js package (@elgato/streamdeck, ws)
  .sdignore                   Files excluded from packaging / 패키징 제외 파일
  src/
    plugin.js                 Main entry, streamDeck.connect() + DirectPipeClient / 메인 진입점
    websocket-client.js       WebSocket client with signaled + backoff reconnect / 신호 기반 + backoff 재연결 WS 클라이언트
    actions/
      bypass-toggle.js        Bypass toggle SingletonAction / Bypass 토글 액션
      panic-mute.js           Panic mute SingletonAction / 패닉 뮤트 액션
      volume-control.js       Volume control SingletonAction / 볼륨 제어 액션
      preset-switch.js        Preset switch SingletonAction / 프리셋 전환 액션
      monitor-toggle.js       Monitor toggle SingletonAction / 모니터 토글 액션
      recording-toggle.js     Recording toggle SingletonAction / 녹음 토글 액션
      ipc-toggle.js           IPC toggle SingletonAction / IPC 토글 액션
      performance-monitor.js  Performance monitor SingletonAction / 성능 모니터 액션
      plugin-param.js         Plugin parameter SingletonAction (SD+) / 플러그인 파라미터 액션 (SD+)
      preset-bar.js           Preset bar SingletonAction (SD+) / 프리셋 바 액션 (SD+)
    inspectors/
      bypass-pi.html          Bypass settings (sdpi-components v4) / Bypass 설정 UI
      volume-pi.html          Volume settings (target, mode, step) / 볼륨 설정 UI
      preset-pi.html          Preset settings (slot selector) / 프리셋 설정 UI
      performance-pi.html     Performance monitor settings (display mode) / 성능 모니터 설정 UI
      plugin-param-pi.html      Plugin parameter settings (plugin/param selector) / 플러그인 파라미터 설정 UI
  images/                     Button icons (PNG + @2x) / 버튼 아이콘
  icons-src/                  SVG icon sources / SVG 아이콘 원본
  scripts/
    generate-icons.mjs        SVG -> PNG generation script (sharp) / 아이콘 생성 스크립트
    check-icons.mjs           Action-list PNG color, transparency and size checks / 목록 아이콘 검사
dist/
  com.directpipe.directpipe.streamDeckPlugin   Packaged plugin / 패키지 파일
```

---

## Troubleshooting / 문제 해결

**All buttons show alert? / 모든 버튼에 경고 표시?**
- DirectPipe is not running or WebSocket connection failed. / DirectPipe 미실행 또는 WebSocket 연결 실패.
- Check WebSocket port (default: 8765). / 포트 확인.
- Ensure WebSocket server is enabled in DirectPipe Controls > StreamDeck tab. / Controls > StreamDeck 탭에서 서버 활성화 확인.

**Plugin keeps restarting? / 플러그인이 계속 재시작?**
- Check logs: `%APPDATA%\Elgato\StreamDeck\logs\` (Windows) or `~/Library/Logs/ElgatoStreamDeck/` (macOS) / 로그 확인
- Ensure `node_modules/` exists in the installed plugin folder. / 설치 폴더에 node_modules 확인.
- Use Node.js 24+ to build from source. / 소스 빌드에는 Node.js 24+를 사용하세요.

**Bypass shows wrong plugin? / Bypass가 잘못된 플러그인을 표시?**
- Plugin number in Property Inspector is 1-based (Plugin #1 = first). / PI에서 플러그인 번호는 1부터 시작.
- Internally converted to 0-based index. / 내부적으로 0-based 인덱스로 변환.

---

## Packaging / 패키징

### Build Icons / 아이콘 빌드

```bash
cd com.directpipe.directpipe.sdPlugin
npm run icons    # SVG -> PNG generation (requires sharp)
npm run check:icons # White/transparent action-list PNGs and standard/@2x dimensions
```

Action-list icons use white (`#FFFFFF`) artwork on transparent backgrounds:
20/40px for actions and 28/56px for the category. Performance Monitor uses the
dedicated `images/performance` pair, generated from the white microphone source.
The colored plugin logo and key/state artwork serve separate roles and stay
unchanged. `npm run validate` and `npm run package` check the actual PNGs before
the official CLI runs, including in CI validation. / 액션 목록 아이콘은 흰색·투명
배경으로 검사하며, 제품 로고와 실제 키의 상태 이미지는 별도로 유지합니다.

See [Elgato action-list icon requirements](https://docs.elgato.com/guidelines/stream-deck/plugins/#icons).

### Package Plugin / 플러그인 패키징

**Important:** Must use official `streamdeck pack` CLI. Custom ZIP will be rejected by Maker Console (SDKVersion 3 requires CLI packaging).

**중요:** 반드시 공식 `streamdeck pack` CLI로 패키징해야 함. 커스텀 ZIP은 Maker Console에서 거부됨 (SDKVersion 3은 CLI 패키징 필수).

```bash
npm install -g @elgato/cli@1.10.7
cd com.directpipe.directpipe.sdPlugin
npm run build                  # Rollup bundle src/ -> bin/plugin.js
npm run validate              # Check action-list PNGs, manifest and structure
npm run package               # Check icons and create .streamDeckPlugin
```

Output: `dist/com.directpipe.directpipe.streamDeckPlugin`

### Maker Console Submission / Maker Console 제출

The `dist/` folder contains marketplace assets: / `dist/` 폴더에 마켓플레이스 에셋 포함:
- `directpipe-marketplace-288x288.png` — Marketplace icon / 마켓플레이스 아이콘
- `directpipe-thumbnail-1920x960.png` — Thumbnail / 썸네일
- `gallery-1-bypass.png`, `gallery-2-volume.png`, `gallery-3-presets.png` — Gallery images / 갤러리 이미지

---

## API Reference / API 레퍼런스

See [CONTROL_API.md](./CONTROL_API.md) for the complete WebSocket and HTTP API. / 전체 API는 CONTROL_API.md 참조.
