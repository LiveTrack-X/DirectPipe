# DirectPipe Control API Reference / 제어 API 레퍼런스

DirectPipe exposes two network interfaces for external control: a WebSocket server for real-time bidirectional communication and an HTTP REST API for one-shot commands.

DirectPipe는 두 가지 네트워크 인터페이스를 제공한다: 실시간 양방향 통신용 WebSocket 서버와 원샷 커맨드용 HTTP REST API.

## Connection Details / 연결 정보

| Protocol | Default Port | Address |
|----------|-------------|---------|
| WebSocket | 8765 | ws://127.0.0.1 |
| HTTP | 8766 | http://127.0.0.1 |
| UDP Discovery | 8767 | 127.0.0.1 (broadcast) |

Both WebSocket and HTTP bind to localhost only for security. Ports configurable in Controls > Stream Deck tab (accessible even without Stream Deck installed). DirectPipe sends `DIRECTPIPE_READY:<actualPort>` to UDP port 8767 immediately and every 2 seconds while the WebSocket server runs, so a plugin started later can still discover a fallback port without scanning.

WebSocket과 HTTP는 보안을 위해 localhost만 바인딩. 포트는 Controls > Stream Deck 탭에서 변경 가능 (Stream Deck 미설치 상태에서도 접근 가능). DirectPipe는 WebSocket 서버 시작 즉시, 그리고 실행 중 2초마다 UDP 8767로 `DIRECTPIPE_READY:<actualPort>`를 보내 나중에 시작한 플러그인도 포트 스캔 없이 fallback 포트를 찾을 수 있습니다.

---

## WebSocket API

4.5.7 keeps the existing protocol. Control changes publish on the next
state update, including 1% fader steps. Telemetry alone is limited to one
broadcast per 250 ms. The last input level, including zero, participates
in that check. The Stream Deck client drops presses until the current
connection receives a state packet.

4.5.7은 기존 프로토콜을 사용합니다. 볼륨이 1%만 바뀌어도 다음 상태 갱신에서
전송합니다. 측정값만 바뀌면 250ms당 한 번으로 제한하며 무음으로 돌아온 값도
반영합니다. Stream Deck은 현재 연결의 첫 상태를 받기 전 명령을 버립니다.

During startup recovery, remote slot commands only preview effects. Autosave and slot writes stay paused until the user restores complete settings. / 시작 복구 중에는 외부 슬롯 명령도 효과만 미리 불러옵니다. 사용자가 전체 설정을 복구할 때까지 자동 저장과 슬롯 쓰기를 중지합니다.

### Connecting / 연결

```javascript
const ws = new WebSocket("ws://127.0.0.1:8765");
```

On connection, the server sends the current state as a JSON message. / 연결 시 현재 상태를 JSON으로 전송.

### Message Format / 메시지 형식

All messages are JSON with a `type` field. / 모든 메시지는 `type` 필드가 있는 JSON.

**Client -> Server (action request):**
```json
{ "type": "action", "action": "<action_name>", "params": { ... } }
```

When present, WebSocket action parameters are type- and range-strict. Numeric fields must be finite JSON numbers within the ranges documented below; boolean and string fields are not coerced from other JSON types. A field with an invalid type or range is rejected without dispatching an action. Some omitted fields retain legacy defaults for compatibility, but clients should still send every field marked Required.

WebSocket action parameter는 값이 있을 때 타입과 범위를 엄격히 검사합니다. 숫자 필드는 아래 범위 안의 유한한 JSON number여야 하며, boolean/string 필드는 다른 JSON 타입에서 자동 변환하지 않습니다. 타입이나 범위가 잘못된 필드는 action을 실행하지 않고 거부합니다. 생략된 일부 필드는 호환성을 위해 기존 기본값을 유지하지만, client는 Required로 표시된 필드를 모두 전송해야 합니다.

**Server -> Client (state update):**
```json
{ "type": "state", "data": { ... } }
```

Control changes trigger a state update immediately. For telemetry alone, DirectPipe compares rounded values and waits at least 250 ms between broadcasts. A state frame can contain unrelated changes, so check the field affected by your command.

제어 상태가 바뀌면 즉시 업데이트합니다. 측정값만 바뀐 경우에는 구간별로 반올림한 값을 비교해 최소 250ms 간격으로 전송합니다. 수신한 상태에는 다른 변경도 포함될 수 있으므로 명령과 관련된 필드를 확인하세요.

> **State Broadcast:** The `active_slot` field is 0-5 (A-E + Auto) or -1 (none). The `auto_slot_active` boolean field is deprecated — it is auto-derived from `active_slot == 5` and kept for backward compatibility.
>
> **상태 브로드캐스트:** `active_slot` 필드는 0-5 (A-E + Auto) 또는 -1 (없음)입니다. `auto_slot_active` boolean 필드는 deprecated — `active_slot == 5`에서 자동 파생되며 하위 호환성을 위해 유지됩니다.

### Connection Notes / 연결 참고

- Server implements RFC 6455 with custom SHA-1 handshake / RFC 6455 구현 (커스텀 SHA-1)
- A client becomes broadcast-visible only after the HTTP upgrade and initial state frame complete. / HTTP 업그레이드와 초기 상태 프레임이 끝난 뒤에만 브로드캐스트 대상으로 등록
- Finished or failed clients are reclaimed periodically while idle and during broadcasts. / 종료·실패한 클라이언트는 유휴 중 주기적으로, 그리고 브로드캐스트 시 정리
- Numeric and boolean parameters use strict JSON types, finite-value checks, and documented ranges; invalid messages are ignored. / 숫자·불리언 파라미터는 엄격한 JSON 타입·유한값·문서화된 범위를 검사하며 잘못된 메시지는 무시
- Multiple clients can connect simultaneously / 다중 클라이언트 동시 연결 가능

---

### Actions / 액션

#### `plugin_bypass` — Toggle Plugin Bypass / 플러그인 Bypass 토글

```json
{ "type": "action", "action": "plugin_bypass", "params": { "index": 0 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `index` | number | No | Plugin chain index (0-based, default: 0) / 체인 인덱스 |

---

#### `master_bypass` — Toggle Master Bypass / 마스터 Bypass 토글

```json
{ "type": "action", "action": "master_bypass", "params": {} }
```

---

#### `set_volume` — Set Volume / 볼륨 설정

```json
{ "type": "action", "action": "set_volume", "params": { "target": "monitor", "value": 0.75 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `target` | string | No | `"monitor"`, `"output"`, or `"input"` (default: `"monitor"`) |
| `value` | number | Yes | 0.0-1.0 for monitor/output, 0.0-2.0 for input gain multiplier |

---

#### `toggle_mute` — Toggle Mute / 뮤트 토글

```json
{ "type": "action", "action": "toggle_mute", "params": { "target": "monitor" } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `target` | string | No | `"input"`, `"output"`, `"monitor"`, `"all"`, or `""` (all; default) |

---

#### `panic_mute` — Panic Mute / 패닉 뮤트

```json
{ "type": "action", "action": "panic_mute", "params": {} }
```

Optional explicit-set mode:

```json
{ "type": "action", "action": "panic_mute", "params": { "muted": true } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `muted` | boolean | No | Explicit panic state set (`true`=engage, `false`=release). If omitted, legacy toggle behavior is used. / 패닉 상태를 명시적으로 설정 (`true`=켜기, `false`=해제). 생략 시 레거시 토글 동작 사용 |

Immediately mutes all output paths and stops active recording. Send again to unmute (previous monitor/output/IPC state is restored; recording does not auto-restart). During panic mute, most actions (bypass, volume, preset, recording, etc.) are blocked; `input_mute_toggle`, `xrun_reset`, limiter controls, and `auto_processors_add` are allowed for maintenance/prep use. / 패닉 뮤트 (출력 경로 전체 차단) + 녹음 자동 중지. 재전송 시 해제 (이전 모니터/출력/IPC 상태 복원; 녹음은 자동 재시작 안 함). 패닉 뮤트 중 대부분의 액션(바이패스, 볼륨, 프리셋, 녹음 등)은 차단되며, 유지보수/준비 용도로 `input_mute_toggle`, `xrun_reset`, 리미터 제어, `auto_processors_add`는 허용됩니다.

---

#### `input_gain` — Adjust Input Gain / 입력 게인 조절

```json
{ "type": "action", "action": "input_gain", "params": { "delta": 1.0 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `delta` | number | No | Step count from -20 to +20 (±1 = ±0.1 linear gain). Default: 1.0; the resulting input gain is clamped to 0.0-2.0. / -20~+20 스텝 (±1 = ±0.1 선형 게인 변화), 기본값 1.0, 결과 gain은 0.0-2.0으로 제한 |

> **Note**: `delta`는 dB가 아닌 스텝 카운트입니다. 1 스텝 = 선형 게인 0.1 변화. 실제 게인을 직접 설정하려면 `set_volume` 액션에 `target: "input"`, `value: 0.0-2.0`을 사용하세요.
> `delta` is a step count, NOT dB. 1 step = 0.1 linear gain change. To set absolute gain, use `set_volume` with `target: "input"` and `value: 0.0-2.0`.

---

#### `input_mute_toggle` — Toggle Input Mute / 입력 뮤트 토글

```json
{ "type": "action", "action": "input_mute_toggle", "params": {} }
```

Toggles independent input mute. When muted, microphone input is silenced but the VST chain continues processing (reverb tails fade naturally, AGC enters freeze). Different from `panic_mute` which stops all processing.

독립 입력 뮤트를 토글합니다. 뮤트 시 마이크 입력이 무음이 되지만 VST 체인은 계속 처리됩니다 (리버브 테일 자연 감쇠, AGC 프리즈 진입). 전체 처리를 중단하는 `panic_mute`와 다릅니다.

---

#### `monitor_toggle` — Toggle Monitor Output / 모니터 출력 토글

```json
{ "type": "action", "action": "monitor_toggle", "params": {} }
```

Toggles the monitor output (headphones) on/off. / 모니터 출력(헤드폰) 켜기/끄기 토글.

---

#### `switch_preset_slot` — Switch Preset Slot / 프리셋 슬롯 전환

```json
{ "type": "action", "action": "switch_preset_slot", "params": { "slot": 2 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `slot` | number | Yes | 0=A, 1=B, 2=C, 3=D, 4=E. Auto uses `auto_processors_add`. |

> **Auto 슬롯**: Auto 슬롯(index 5)은 A-E 슬롯 바와 별도인 `[Auto]` 버튼 경로입니다. WebSocket에서는 `auto_processors_add`, HTTP에서는 `/api/auto/add`를 사용하세요. `switch_preset_slot`은 A-E(0-4)만 전환합니다.
> **Auto slot**: Auto slot (index 5) is the separate `[Auto]` button path, not part of the A-E slot bar. Use `auto_processors_add` over WebSocket or `/api/auto/add` over HTTP. `switch_preset_slot` switches A-E (0-4) only.

---

#### `load_preset` — Load Preset by Index / 프리셋 로드

```json
{ "type": "action", "action": "load_preset", "params": { "index": 2 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `index` | number | Yes | 0=A, 1=B, 2=C, 3=D, 4=E. Auto uses `auto_processors_add` / `/api/auto/add`. |

> `load_preset`과 `switch_preset_slot`의 차이: 둘 다 외부 슬롯 바 경로에서는 A-E(0-4)를 대상으로 합니다. Auto 슬롯은 `[Auto]` 버튼 경로인 `auto_processors_add` 또는 `/api/auto/add`로 접근합니다.
> Difference from `switch_preset_slot`: both target A-E (0-4) through the external slot-bar path. Auto slot is accessed through the `[Auto]` button path: `auto_processors_add` or `/api/auto/add`.

---

#### `next_preset` — Next Preset / 다음 프리셋

```json
{ "type": "action", "action": "next_preset", "params": {} }
```

Cycles forward to the next occupied preset slot. / 다음 사용 중인 프리셋 슬롯으로 이동.

---

#### `previous_preset` — Previous Preset / 이전 프리셋

```json
{ "type": "action", "action": "previous_preset", "params": {} }
```

Cycles backward to the previous occupied preset slot. / 이전 사용 중인 프리셋 슬롯으로 이동.

> **참고**: `next_preset`과 `previous_preset`은 WebSocket 전용입니다. HTTP API에서는 `/api/preset/:index`로 A-E 슬롯을 직접 지정하고, Auto는 `/api/auto/add`를 사용하세요.
> **Note**: `next_preset` and `previous_preset` are WebSocket-only. For HTTP, use `/api/preset/:index` for A-E slots and `/api/auto/add` for Auto.

---

#### `recording_toggle` — Toggle Recording / 녹음 토글

```json
{ "type": "action", "action": "recording_toggle", "params": {} }
```

Record processed audio to the folder selected in **Output**. The default is `Documents/DirectPipe Recordings`. Panic mute stops recording and blocks a new take until unmuted. A stopped state alone cannot confirm a successful save. In 4.5.4, check DirectPipe for **WAV error** and the partial file path if recording stops unexpectedly.

처리된 오디오를 **Output**에서 선택한 폴더에 저장합니다. 기본 위치는 `문서/DirectPipe Recordings`입니다. 패닉 뮤트를 켜면 녹음이 중지되고 해제할 때까지 시작할 수 없습니다. `recording: false`만으로 저장 성공 여부를 알 수 없습니다. 4.5.4에서 녹음이 예기치 않게 멈추면 DirectPipe의 **WAV error** 표시와 부분 파일 경로를 확인하세요.

---

#### `ipc_toggle` — Toggle IPC Output / IPC 출력 토글

```json
{ "type": "action", "action": "ipc_toggle", "params": {} }
```

Toggles the IPC output (DirectPipe Receiver) on/off. When enabled, processed audio is written to shared memory for the DirectPipe Receiver plugin (e.g., in OBS). / IPC 출력(DirectPipe Receiver) 켜기/끄기 토글. 활성화 시 처리된 오디오가 공유 메모리로 기록되어 DirectPipe Receiver 플러그인(예: OBS)에서 사용 가능.

> **Note**: Receiver VST는 입력 버스가 없는 출력 전용 플러그인으로, OBS 오디오 소스의 마이크 입력은 무시하고 DirectPipe에서 IPC로 전송된 오디오만 출력합니다. `ipc_toggle`은 사실상 **OBS 방송 마이크의 독립 뮤트 스위치** 역할을 합니다 — `toggle_mute`(메인 출력/Discord)와 독립적으로 동작합니다.
>
> **Note**: Receiver VST is an output-only plugin (no input bus) — it ignores OBS source audio and only outputs what DirectPipe sends via IPC. `ipc_toggle` effectively acts as an **independent mute switch for the OBS stream mic** — it works independently from `toggle_mute` (main output/Discord).

> **4.4.0 범위 / Scope**: `ipc_toggle`은 연결된 모든 Receiver의 공통 전송을
> 켜고 끕니다(최대 8개 독립 큐 + legacy 경로). 특정 OBS 필터 하나만 제어하는
> API가 아닙니다. 한 수신처만 끄려면 해당 Receiver의 로컬 Mute를 사용합니다.
> / This action controls the shared feed to every attached Receiver, not one
> selected instance. Use that Receiver's local Mute for per-instance silence.
> API action/state 형식은 그대로입니다. / Action and state schemas are unchanged.

---

#### `set_plugin_parameter` — Set Plugin Parameter / 플러그인 파라미터 설정

```json
{ "type": "action", "action": "set_plugin_parameter", "params": { "pluginIndex": 0, "paramIndex": 3, "value": 0.75 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `pluginIndex` | number | Yes | Plugin chain index (0-based) / 체인 인덱스 |
| `paramIndex` | number | Yes | Parameter index (0-based) / 파라미터 인덱스 |
| `value` | number | Yes | Parameter value (0.0-1.0) / 파라미터 값 |

---

#### `auto_processors_add` — Add Auto Processors / 자동 프로세서 추가

```json
{ "type": "action", "action": "auto_processors_add", "params": {} }
```

Adds built-in Filter + NoiseRemoval + AutoGain processors to the chain. Already-present types are skipped. Not blocked by panic mute. / 내장 Filter + NoiseRemoval + AutoGain 프로세서를 체인에 추가. 이미 있는 타입은 스킵. 패닉 뮤트에 의해 차단되지 않음.

NoiseRemover (DSP) is manual-only and is not inserted by this action or AUTO
defaults/reset. Its mode, Learn/Relearn and reduction controls live in its editor;
4.5.4 exposes no DSP-specific control endpoint or spectrum payload. Existing
plugin bypass, type and latency fields describe it through the unchanged protocol.

---

#### `xrun_reset` — Reset XRun Counter / XRun 카운터 리셋

```json
{ "type": "action", "action": "xrun_reset", "params": {} }
```

Resets the rolling 60-second XRun counter. Not blocked by panic mute. / 60초 롤링 XRun 카운터 리셋. 패닉 뮤트에 의해 차단되지 않음.

---

#### `safety_limiter_toggle` — Toggle Safety Guard (legacy name) / Safety Guard 토글 (레거시 이름)

```json
{ "type": "action", "action": "safety_limiter_toggle", "params": {} }
```

Toggles the global Safety Guard on/off (legacy action name kept for compatibility). Not blocked by panic mute. / 전역 Safety Guard 켜기/끄기 토글 (호환성을 위해 레거시 액션 이름 유지). 패닉 뮤트에 의해 차단되지 않음.

---

#### `set_safety_limiter_ceiling` — Set Safety Guard Ceiling (legacy name) / Safety Guard 실링 설정 (레거시 이름)

```json
{ "type": "action", "action": "set_safety_limiter_ceiling", "params": { "value": -0.5 } }
```

| Param | Type | Required | Description |
|-------|------|----------|-------------|
| `value` | number | Yes | Ceiling in dBFS (-6.0 to 0.0) / 실링 값 (dBFS) |

Not blocked by panic mute. / 패닉 뮤트에 의해 차단되지 않음.

---

### State Object / 상태 객체

```json
{
  "type": "state",
  "data": {
    "plugins": [
      { "name": "ReaComp", "bypass": false, "loaded": true, "latency_samples": 0, "type": "vst" },
      { "name": "ReaEQ", "bypass": true, "loaded": true, "latency_samples": 0, "type": "vst" }
    ],
    "volumes": { "input": 1.0, "monitor": 0.6, "output": 1.0 },
    "master_bypassed": false,
    "muted": false,
    "output_muted": false,
    "input_muted": false,
    "preset": "Streaming Vocal",
    "latency_ms": 5.6,
    "monitor_latency_ms": 8.3,
    "level_db": 0.125,
    "cpu_percent": 3.1,
    "sample_rate": 48000,
    "buffer_size": 128,
    "audio_running": true,
    "channel_mode": 2,
    "monitor_enabled": true,
    "active_slot": 0,
    "auto_slot_active": false,
    "recording": false,
    "recording_seconds": 0.0,
    "ipc_enabled": false,
    "device_lost": false,
    "monitor_lost": false,
    "xrun_count": 0,
    "slot_names": ["게임", "토크", "", "", "", "Auto"],
    "safety_limiter": {
      "enabled": true,
      "ceiling_dB": -0.3,
      "headroom_enabled": true,
      "headroom_dB": -0.3,
      "gain_reduction_dB": 0.0,
      "is_limiting": false
    },
    "chain_pdc_samples": 0,
    "chain_pdc_ms": 0.0
  }
}
```

| Field | Type | Description |
|-------|------|-------------|
| `plugins` | array | Plugin objects in chain / 체인 내 플러그인 |
| `plugins[].name` | string | Plugin name / 플러그인 이름 |
| `plugins[].bypass` | boolean | Bypassed / Bypass 여부 |
| `plugins[].loaded` | boolean | Loaded (slot not empty) / 로드 여부 |
| `plugins[].latency_samples` | number | Plugin-reported latency in samples / 플러그인 보고 레이턴시 (샘플) |
| `plugins[].type` | string | Plugin type: `"vst"`, `"builtin_filter"`, `"builtin_noise_removal"`, `"builtin_noise_removal_dsp"`, `"builtin_auto_gain"`, `"builtin_livetrack_rnnoise"`, `"builtin_dpwim"` / 플러그인 타입 |
| `volumes.input` | number | Input gain multiplier (0.0-2.0) / 입력 게인 배수 |
| `volumes.monitor` | number | Monitor volume (0.0-1.0) / 모니터 볼륨 |
| `volumes.output` | number | Output volume (0.0-1.0) / 출력 볼륨 |
| `master_bypassed` | boolean | Entire chain bypassed / 전체 체인 Bypass |
| `muted` | boolean | Panic mute active / 패닉 뮤트 상태 |
| `output_muted` | boolean | Main output muted / 메인 출력 뮤트 |
| `input_muted` | boolean | 독립 입력 뮤트 상태 (`muted`와 독립) / Independent input mute state (independent from `muted`) |
| `active_slot` | number | Active preset slot (0-5 = A-E + Auto) or -1 (none) / 활성 슬롯 (0-5, -1은 없음) |
| `auto_slot_active` | boolean | **Deprecated** — auto-derived from `active_slot == 5`. Kept for backward compat. / **Deprecated** — `active_slot == 5`에서 자동 파생. 하위 호환용. |
| `slot_names` | array | Slot names (6 strings (A-E + Auto), empty = unnamed) / 슬롯 이름 (6개 (A-E + Auto), 빈 문자열 = 이름 없음) |
| `preset` | string | Current preset name / 현재 프리셋 이름 |
| `latency_ms` | number | Total estimated main-path latency: driver-reported input + output latency (one-buffer fallback per unreported direction) + active-chain reported PDC. Callback time is diagnostic only. Not a hardware loopback measurement; excludes Receiver/OBS buffering. / 메인 경로 총 추정 레이턴시 |
| `monitor_latency_ms` | number | Separate monitor-route estimate: main input-device latency + active-chain PDC + adaptive monitor queue target + monitor output-device latency. Excludes the main output-device latency; 0 when Monitor is disabled or unavailable. / 별도 모니터 경로 추정값 |
| `level_db` | number | Legacy name for linear RMS of internal input channel 0 after routing, gain and input mute, before effects. For positive values use `20 * log10(level_db)` for dBFS. / 입력 라우팅·게인·입력 뮤트를 적용한 이펙트 전 내부 0번 채널의 선형 RMS입니다. 양수는 `20 * log10(level_db)`로 dBFS로 변환합니다. |
| `cpu_percent` | number | Audio CPU usage % / 오디오 CPU 사용률 |
| `sample_rate` | number | Sample rate (Hz) / 샘플레이트 |
| `buffer_size` | number | Buffer size (samples) / 버퍼 크기 |
| `audio_running` | boolean | Audio engine initialized and its current device reports playing. False when startup failed, no current device exists, or the driver is stopped. Configured sample rate/buffer size alone do not prove running audio; this flag does not prove sample progression. / 오디오 엔진 초기화 및 현재 드라이버 재생 상태 |
| `xrun_count` | integer | Driver XRuns in the last 60 seconds. `-1` means unavailable. / 60초간 드라이버가 보고한 XRun 수. 측정 불가는 `-1` |
| `channel_mode` | number | 1=Mono, 2=Stereo (default: 2) |
| `monitor_enabled` | boolean | Monitor output enabled / 모니터 출력 활성화 |
| `recording` | boolean | Audio recording active / 오디오 녹음 중 |
| `recording_seconds` | number | Recorded audio duration in seconds. After a detected write failure, 4.5.4 reports duration through the last confirmed flush. / 녹음된 오디오 길이(초). 4.5.4에서 저장 실패를 감지하면 마지막으로 동기화가 확인된 시점까지 표시합니다. |
| `ipc_enabled` | boolean | IPC output (DirectPipe Receiver) enabled / IPC 출력 (DirectPipe Receiver) 활성화 |
| `safety_limiter` | object | Safety Guard state (legacy field name) / Safety Guard 상태 (레거시 필드 이름) |
| `safety_limiter.enabled` | boolean | Limiter enabled / 리미터 활성화 |
| `safety_limiter.ceiling_dB` | number | Ceiling in dBFS (-6.0 to 0.0) / 실링 (dBFS) |
| `safety_limiter.headroom_enabled` | boolean | Safety Volume final trim enabled / Safety Volume 최종 trim 활성화 |
| `safety_limiter.headroom_dB` | number | Safety Volume final trim in dB (-6.0 to 0.0, default -0.3) / Safety Volume trim (dB) |
| `safety_limiter.gain_reduction_dB` | number | Current gain reduction in dB / 현재 게인 리덕션 (dB) |
| `safety_limiter.is_limiting` | boolean | Currently limiting / 현재 리미팅 중 |
| `chain_pdc_samples` | number | Total plugin chain PDC in samples / 플러그인 체인 총 PDC (샘플) |
| `chain_pdc_ms` | number | Total plugin chain PDC in ms / 플러그인 체인 총 PDC (ms) |
| `device_lost` | boolean | Audio device disconnected / 오디오 장치 연결 끊김 |
| `monitor_lost` | boolean | Monitor device disconnected / 모니터 장치 연결 끊김 |

---

## HTTP REST API

Simple GET endpoints for one-shot commands. All responses return JSON. / 원샷 커맨드용 GET 엔드포인트. 모든 응답은 JSON.

Base URL: `http://127.0.0.1:8766`

| Endpoint | Description |
|----------|-------------|
| `GET /api/status` | Full state (same as WebSocket state object) / 전체 상태 |
| `GET /api/bypass/:index/toggle` | Toggle plugin bypass (0-based index) / 플러그인 Bypass 토글 |
| `GET /api/bypass/master/toggle` | Toggle master bypass / 마스터 Bypass 토글 |
| `GET /api/mute/toggle` | Toggle mute (all outputs) / 뮤트 토글 (전체) |
| `GET /api/mute/panic` | Panic mute / 패닉 뮤트 |
| `GET /api/volume/:target/:value` | Set volume (target: `input` [0.0-2.0], `monitor` [0.0-1.0], `output` [0.0-1.0]; validated) / 볼륨 설정 (범위 검증) |
| `GET /api/monitor/toggle` | Toggle monitor output on/off / 모니터 출력 토글 |
| `GET /api/preset/:index` | Load A-E preset slot (0-4). Use `/api/auto/add` for Auto. / A-E 프리셋 슬롯 로드 (0-4). Auto는 `/api/auto/add` 사용 |
| `GET /api/slot/:index` | Switch A-E preset slot (0-4). Use `/api/auto/add` for Auto. / A-E 슬롯 전환 (0-4). Auto는 `/api/auto/add` 사용 |
| `GET /api/input-mute/toggle` | Toggle input mute / 입력 뮤트 토글 |
| `GET /api/gain/:delta` | Adjust input gain (linear, e.g. 0.1 = +0.1 gain) / 입력 게인 조절 (선형, 예: 0.1 = +0.1 게인) |
| `GET /api/recording/toggle` | Toggle audio recording on/off / 오디오 녹음 토글 |
| `GET /api/ipc/toggle` | Toggle IPC output (DirectPipe Receiver) on/off / IPC 출력 (DirectPipe Receiver) 토글 |
| `GET /api/plugin/:pluginIndex/param/:paramIndex/:value` | Set plugin parameter (0.0-1.0) / 플러그인 파라미터 설정 |
| `GET /api/plugins` | List loaded plugins: `[{index, name, bypassed, loaded, parameterCount, latencySamples}]` / 보고 레이턴시를 포함한 로드 플러그인 목록 |
| `GET /api/plugin/:idx/params` | List plugin parameters: `[{index, name, value, defaultValue}]`; values are normalized 0.0-1.0 / 플러그인 파라미터 목록 및 VST 보고 기본값 |
| `GET /api/xrun/reset` | Reset XRun counter (bypasses ActionDispatcher, direct engine call) / XRun 카운터 리셋 (ActionDispatcher 우회, 엔진 직접 호출) |
| `GET /api/perf` | Performance stats: `{latencyMs, cpuPercent, sampleRate, bufferSize, xrunCount}`. `latencyMs` includes PDC like `latency_ms`. `xrunCount` is `-1` when unavailable. / 지연은 PDC 포함 추정값이며 XRun 측정이 불가능하면 `-1` 반환 |
| `GET /api/limiter/toggle` | Toggle global Safety Guard on/off (legacy endpoint name) / 전역 Safety Guard 토글 (레거시 엔드포인트 이름) |
| `GET /api/limiter/ceiling/:value` | Set Safety Guard ceiling (-6.0 to 0.0 dBFS, legacy endpoint name) / Safety Guard 실링 설정 (레거시 엔드포인트 이름) |
| `GET /api/auto/add` | Add built-in Filter+NoiseRemoval+AutoGain processors / 내장 프로세서 자동 추가 |
| `GET /api/midi/cc/:channel/:number/:value` | Inject MIDI CC for testing (ch 1-16, cc 0-127, val 0-127) / MIDI CC 테스트 주입 |
| `GET /api/midi/note/:channel/:number/:velocity` | Inject MIDI Note for testing (ch 1-16, note 0-127, vel 0-127) / MIDI Note 테스트 주입 |

**Queued mutation response (`202 Accepted`):**
`{ "ok": true, "accepted": true, "action": "..." }`

This response means that DirectPipe validated and queued the action; it does
not claim that the message-thread handler completed successfully. The
backward-compatible `ok: true` means request acceptance, while
`accepted: true` makes the queued semantics explicit. Confirm the result
through `/api/status`, the relevant read-only query, or the next WebSocket
state broadcast. `/api/xrun/reset` remains a synchronous direct engine
operation and returns `200 OK` with `{ "ok": true, ... }`.
즉, `/api/xrun/reset`을 제외한 비동기 변경 요청의 `202`는 실행 성공이
아니라 유효성 검사와 큐 등록 성공만 의미합니다.

**Data query responses (`200 OK`):** `/api/status` returns `{ "type": "state", "data": { ... } }`, `/api/perf` returns `{ "latencyMs": ..., ... }`, `/api/plugins` and `/api/plugin/:idx/params` return JSON arrays. `/api/status` `latency_ms` and `/api/perf` `latencyMs` share the same total-estimate formula.

**Error response:** `{ "error": "..." }`

CORS header `Access-Control-Allow-Origin: *` is included in all responses. CORS preflight (`OPTIONS`) requests are supported for browser-based clients. / 모든 응답에 CORS 헤더 포함. 브라우저 클라이언트를 위한 CORS preflight (`OPTIONS`) 요청 지원.

Read timeout: 3 seconds. Only `GET` method is accepted for API calls (other methods return 405). / 읽기 타임아웃: 3초. API 호출은 `GET` 메서드만 허용 (다른 메서드는 405 반환).

> **Input Validation:** All numeric parameters are strictly validated. Strings like `"abc0.5"` that contain non-numeric characters will be rejected with 400 Bad Request. Only pure numeric strings (e.g., `"0.5"`, `"-0.3"`, `"1.0e-3"`) are accepted.
>
> **입력 검증:** 모든 숫자 파라미터는 엄격하게 검증됩니다. `"abc0.5"`처럼 비숫자 문자가 포함된 문자열은 400 Bad Request로 거부됩니다. 순수 숫자 문자열(예: `"0.5"`, `"-0.3"`, `"1.0e-3"`)만 허용됩니다.

### HTTP 에러 시나리오 / HTTP Error Scenarios

| 시나리오 / Scenario | HTTP 상태 / Status | 응답 / Response |
|---|---|---|
| 존재하지 않는 엔드포인트 / Unknown endpoint | 404 | `{"error": "Not found"}` or `{"error": "Unknown endpoint"}` |
| GET 외 메서드 (OPTIONS 제외) / Non-GET method (except OPTIONS) | 405 | `{"error": "Method not allowed"}` |
| 잘못된 플러그인 인덱스 / Invalid plugin index | 400 | `{"error": "Invalid index"}` |
| 비숫자 값 입력 / Non-numeric value | 400 | `{"error": "value must be a number"}` |
| 볼륨 범위 밖 (0.0~1.0) / Volume out of range | 400 | `{"error": "value out of range"}` |
| 리미터 ceiling 범위 밖 (-6.0~0.0) / Ceiling out of range | 400 | `{"error": "ceiling must be -6.0 to 0.0 dBFS"}` |
| 존재하지 않는 플러그인 / Plugin not found | 404 | `{"error": "Plugin not found"}` |
| 패닉 뮤트 중 차단된 액션 / Action blocked during panic mute | 202 | `{"ok": true, "accepted": true}` (queue acceptance only; ActionHandler may ignore it) |
| CORS preflight | 204 | Empty body + CORS headers |

> **Note**: 패닉 뮤트 중에도 비동기 변경 요청은 HTTP `202 Accepted`를 반환할 수 있지만, 이는 큐 등록만 뜻하며 ActionHandler 내부의 `engine_.isMuted()` 검사로 무시될 수 있습니다. 실제 결과는 `/api/status` 또는 WebSocket 상태 브로드캐스트에서 확인하세요.
>
> During panic mute, an asynchronous mutation can return HTTP `202 Accepted`
> and still be ignored by ActionHandler's `engine_.isMuted()` guard. Verify
> execution through `/api/status` or the next WebSocket state broadcast.

### WebSocket 에러 응답 / WebSocket Error Responses

WebSocket 메시지에 대한 별도 에러 응답은 없습니다 — 잘못된 메시지(알 수 없는 명령, 잘못된 형식)는 무시됩니다. 성공한 액션의 결과는 다음 상태 브로드캐스트에 반영됩니다.

WebSocket messages have no dedicated error response — invalid messages (unknown commands, malformed format) are silently ignored. Successful action results are reflected in the next state broadcast.

---

## Examples / 예제

### curl 예제 / curl Examples

```bash
# Get state / 상태 조회
curl http://127.0.0.1:8766/api/status

# Toggle first plugin bypass / 첫 번째 플러그인 Bypass
curl http://127.0.0.1:8766/api/bypass/0/toggle

# Panic mute / 패닉 뮤트
curl http://127.0.0.1:8766/api/mute/panic

# Set monitor volume to 50% / 모니터 볼륨 50%
curl http://127.0.0.1:8766/api/volume/monitor/0.5

# Switch to slot C / 슬롯 C로 전환
curl http://127.0.0.1:8766/api/slot/2

# Toggle input mute / 입력 뮤트 토글
curl http://127.0.0.1:8766/api/input-mute/toggle

# Toggle recording / 녹음 토글
curl http://127.0.0.1:8766/api/recording/toggle

# Toggle IPC output / IPC 출력 토글
curl http://127.0.0.1:8766/api/ipc/toggle

# Set plugin 0, parameter 3 to 0.75 / 플러그인 0 파라미터 3 설정
curl http://127.0.0.1:8766/api/plugin/0/param/3/0.75

# Set output volume to 80% / 출력 볼륨 80%
curl http://127.0.0.1:8766/api/volume/output/0.8

# List loaded plugins / 로드된 플러그인 목록
curl http://127.0.0.1:8766/api/plugins

# List parameters of plugin 0 / 플러그인 0 파라미터 목록
curl http://127.0.0.1:8766/api/plugin/0/params

# Get performance stats / 성능 통계 조회
curl http://127.0.0.1:8766/api/perf

# Add auto processors (Filter+NoiseRemoval+AutoGain) / 자동 프로세서 추가
curl http://127.0.0.1:8766/api/auto/add

# Inject MIDI CC for testing (Ch1, CC#7, Value=127) / MIDI CC 테스트 주입
curl http://127.0.0.1:8766/api/midi/cc/1/7/127

# Inject MIDI Note for testing (Ch1, Note 60, Vel=127) / MIDI Note 테스트 주입
curl http://127.0.0.1:8766/api/midi/note/1/60/127
```

### Python (WebSocket) 예제 / Python (WebSocket) Example

```python
import asyncio, websockets, json

async def main():
    async with websockets.connect("ws://127.0.0.1:8765") as ws:
        state = json.loads(await ws.recv())
        print("State:", state)

        await ws.send(json.dumps({
            "type": "action",
            "action": "master_bypass",
            "params": {}
        }))

        async for msg in ws:
            print("Update:", json.loads(msg))

asyncio.run(main())
```

### Node.js (WebSocket) 예제 / Node.js (WebSocket) Example

```javascript
const WebSocket = require("ws");
const ws = new WebSocket("ws://127.0.0.1:8765");

ws.on("open", () => {
    ws.send(JSON.stringify({
        type: "action",
        action: "set_volume",
        params: { target: "monitor", value: 0.8 }
    }));
});

ws.on("message", (data) => {
    console.log("State:", JSON.parse(data));
});
```

The bundled LiveTrack RNNoise and DPWIM processors report `builtin_livetrack_rnnoise` and `builtin_dpwim`. Separately installed copies continue to report `vst`. Auto adds Filter, Noise Removal and Auto Gain. Input bars show capture levels with gain and mute before mono conversion. The scalar API input stays post-Mono. [Setup](DPWIM_WINDOWS_SETUP.md).
