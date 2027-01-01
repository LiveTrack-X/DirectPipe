# Platform Guide / 플랫폼별 가이드

DirectPipe는 Windows, macOS, Linux를 지원합니다. 플랫폼에 따라 기능과 설정, 릴리즈 안정도가 다릅니다.

DirectPipe supports Windows, macOS, and Linux. Features, setup, and release maturity vary by platform.

> **DirectPipe 4.5.4** · 플랫폼별 빌드·검사와 실기기 미확인 범위는
> [4.5.4 검증 기록](RELEASE_4_5_4.md)에 구분합니다. 소프트웨어 검사는 실제 장치·
> 드라이버·청취 검증을 대신하지 않습니다. / Exact-source platform builds, tests and
> public-download verification are recorded separately from physical-device and
> listening acceptance. [4.4.0 기록 / Historical record](MULTI_RECEIVER_4_4_0.md).

---

## 지원 상태 / Support Status

| 플랫폼 / Platform | 릴리즈 상태 / Release status | 빌드/배포 상태 / Build & distribution | 검증 메모 / Validation notes |
|---|---|---|---|
| **Windows 10/11 x64** | 안정 / Stable | 로컬 Release 및 CI `windows-latest` ZIP | 정확한 실행 파일·Receiver 버전과 서명 상태, API·업데이트 fixture 결과는 현재 검증 기록 참조. 실기기·제3자 VST crash-containment는 별도 검증 범위입니다. |
| **macOS 10.15+ universal** | 베타 / Beta | CI `macos-15`, arm64 + x86_64 DMG | 전체 CTest, snapshot 25회 반복, 10.15 배포 대상과 native mount/파일 일치를 별도 검증합니다. 실기기 오디오 확인은 별도입니다. |
| **Linux x86_64** | 실험적 / Experimental | CI `ubuntu-24.04` tar.gz | ALSA/JACK 경로는 유지. 배포판/데스크톱/오디오 서버 조합별 편차가 있을 수 있음. |
| **Stream Deck plugin** | 별도 크로스 플랫폼 패키지 / Separate cross-platform package | CI `ubuntu-latest` `.streamDeckPlugin` | Manifest 기준 Windows 10+, macOS 13+, Stream Deck 7.1+. |

> 위 표는 현재 빌드 경로와 플랫폼 성숙도입니다. 해당 릴리즈의 통과 여부와 공개
> 파일 신원은 검증 기록을 확인하세요. / Source/CI availability alone does not prove
> a successful release or hardware acceptance; consult the exact release record.

> **Windows 시작 라우팅**: 선행 장치 손실이 없는 유효한 시작은 v4.2.0과 같이 Windows가 실제 선택한 기본 드라이버·입력·출력을 채택합니다. 실제 장치 손실 뒤에는 저장 target을 유지하고 해당 장치로 복구합니다. 이후의 설정 복원이나 수동 선택은 지연 callback보다 우선하며 `CABLE Input`을 포함한 특정 장치명은 고정하지 않습니다. / **Windows startup routing**: a valid start with no preceding device loss adopts the driver, input, and output actually selected by Windows, matching v4.2.0. After a real loss, saved targets remain authoritative for recovery. A later settings restore or manual selection wins over deferred callbacks, and no device name including `CABLE Input` is hard-coded.

## 플랫폼별 기능 비교 / Feature Comparison

| 기능 / Feature | Windows | macOS | Linux |
|---|---|---|---|
| **상태 / Status** | 안정 / Stable | 베타 / Beta | 실험적 / Experimental |
| **오디오 드라이버** | WASAPI Shared/Low Latency/Exclusive, DirectSound, ASIO | CoreAudio | ALSA, JACK |
| **VST2 호스팅** | O | O | O |
| **VST3 호스팅** | O | O | O |
| **AU 호스팅** | - | O | - |
| **글로벌 핫키** | RegisterHotKey (Win32) | CGEventTap (접근성 권한 필요) | Stub (미지원) |
| **모니터 출력** | WASAPI Shared (별도 디바이스) | CoreAudio (별도 디바이스) | ALSA |
| **자동 시작** | Registry (HKCU\Run) | LaunchAgent (plist) | XDG autostart (.desktop) |
| **다중 인스턴스** | Named Mutex | InterProcessLock | InterProcessLock |
| **시스템 트레이** | O | O (macOS 메뉴바) | O (DE 지원 시) |
| **자동 업데이트** | O (인앱 다운로드+재시작) | 알림만 (GitHub 링크) | 알림만 (GitHub 링크) |
| **개별 입력 하나 → 내부 L/R / Single physical input** | 선택형 / Opt-in | 선택형 / Opt-in | 선택형 / Opt-in |
| **Windows 마이크 레벨 100 유지 / Mic-level hold** | 기본 OFF; WASAPI Shared/Low Latency만 / Default OFF | - | - |
| **Receiver VST2** | .dll | .vst (bundle) | .so |
| **Receiver VST3** | .vst3 | .vst3 (bundle) | .vst3 |
| **Receiver AU** | - | .component | - |

---

## Windows

### 오디오 드라이버 / Audio Drivers

5가지 드라이버 지원:
- **Windows Audio** (WASAPI Shared) — 추천. 비독점, 다른 앱과 동시 사용 가능
- **Windows Audio (Low Latency)** — IAudioClient3, 하드웨어 의존
- **Windows Audio (Exclusive Mode)** — 독점 모드, 다른 앱 사운드 차단
- **DirectSound** — 레거시, 사용 비추천
- **ASIO** — 오디오 인터페이스의 제조사 드라이버를 사용합니다. 실제 지연은 장치·버퍼·플러그인에 따라 달라집니다.

**Keep Windows mic level at 100**은 정확히 식별한 선택 공유 입력에만 적용하는
장치별 옵션입니다. 다른 앱과 Windows 슬라이더에도 영향을 주며 ASIO·독점 모드·
DirectSound는 지원하지 않습니다. mute·boost·DirectPipe 내부 gain은 바꾸지 않습니다.
/ This per-endpoint option affects the selected supported Windows input system-wide,
including manual slider changes. It leaves mute, boost and internal gain unchanged.
See [usage and limits](USER_GUIDE.md#windows-mic-level-hold).

> **ASIO SR/BS 정책**: ASIO 장치는 SR(샘플레이트)/BS(버퍼 크기)를 전역으로 소유합니다 — 장치를 공유하는 모든 앱에 영향을 줍니다. DirectPipe는 ASIO 시작/복원 시 저장된 BS를 강제하지 않고 실제 BS를 수용하지만, 저장 파일에 명시된 SR(예: 48k)이 있고 드라이버가 다른 SR(예: 44.1k)을 보고하면 그 SR을 다음 복원 대상으로 덮어쓰지 않습니다. ASIO 컨트롤 패널에서 BS를 변경하면 DirectPipe 설정에 자동으로 반영됩니다. WASAPI·CoreAudio·ALSA에서는 저장한 값을 요청하고 장치를 연 뒤 실제 SR과 BS를 확인합니다. 선택 가능한 값은 장치와 드라이버에 따라 다릅니다.
>
> **시작 흐름**: WASAPI로 먼저 시작 (안전한 폴백) → 설정 파일에서 드라이버 타입 로드 → 저장된 ASIO 장치가 있으면 그 장치로만 전환 시도. 저장된 ASIO 장치가 없거나 실패하면 FL Studio ASIO/Realtek ASIO 같은 다른 ASIO로 넘어가지 않고 WASAPI에 남아 저장 target을 기다림.
>
> **ASIO SR/BS Policy**: ASIO devices own SR (sample rate) / BS (buffer size) globally — affects all apps sharing the device. On ASIO startup/restore, DirectPipe accepts the actual buffer size without forcing a driver restart, but if settings explicitly requested a sample rate (for example 48k) and the driver reports a different rate (for example 44.1k), the requested SR is preserved for the next restore. ASIO control-panel BS changes are saved. With WASAPI, CoreAudio and ALSA, DirectPipe requests the saved settings and reads the actual rate and buffer size after opening the device. Supported values depend on the device and driver.
>
> **Startup flow**: Opens WASAPI first (safe fallback) → loads saved driver type from settings → switches only to the saved ASIO device when one is configured. If the saved ASIO device is missing or fails, DirectPipe stays on WASAPI and waits for that target instead of falling through to other ASIO drivers such as FL Studio ASIO or Realtek ASIO.

### 핫키 / Hotkeys

`RegisterHotKey` API로 시스템 전역 단축키 등록. 최소화/트레이 상태에서도 동작.
별도 권한 필요 없음.

### 자동 시작 / Auto Start

레지스트리 `HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Run`에 등록.
실행 파일 경로는 공백이 있는 설치 경로에서도 부팅 실행이 되도록 따옴표로 감싼 command로 저장합니다.
설정 탭 또는 트레이 메뉴에서 토글.

Registers in `HKCU\SOFTWARE\Microsoft\Windows\CurrentVersion\Run`.
The executable path is saved as a quoted command so startup works from install paths containing spaces.
Toggle from the Settings tab or tray menu.

### 자동 업데이트 / Auto Update

새 정식판이 있으면 **Update Now**로 Windows ZIP을 받습니다. `checksums.sha256`과 ZIP의 SHA-256을 대조한 뒤 본체를 교체하고 다시 시작합니다. 직접 받은 ZIP은 설치 전에 직접 대조하세요.

When a newer stable release is available, **Update Now** downloads the Windows ZIP, checks it against `checksums.sha256`, replaces the host and restarts it. Verify browser downloads manually.

Windows **Settings > Update Receiver...**에서 기존 VST2/VST3
설치 경로·버전을 확인하고 `Choose Folder...`로 사용자 폴더를 검색할 수 있습니다.
OBS/DAW가 사용 중이면 직접 종료한 뒤 **Retry**, 또는 **Later**를 선택합니다.
Receiver만 갱신할 때 본체는 계속 실행되며, 보호된 폴더는 UAC가 필요할 수 있습니다.
/ Receiver upkeep previews existing VST2/VST3 copies and optional custom folders.
Close apps manually when prompted; Receiver-only maintenance keeps DirectPipe running.
Protected destinations may require UAC. Current/newer installed copies are preserved.

온라인 갱신은 공개 릴리즈를 사용합니다. **4.3.0 업데이터는 본체만 교체**하므로
업데이트된 본체 실행 후 **Settings > Update Receiver...**에서 Receiver도 갱신하세요.
/ Online updates use published releases. **The 4.3.0 updater replaces only the
host**; after launching the updated host, use **Settings > Update Receiver...** too.

### Receiver 설치 / Receiver Installation

`DirectPipe Receiver.dll`을 VST2 폴더에 복사:
- `C:\Program Files\VSTPlugins\` (추천)
- `C:\Program Files\Common Files\VST2\`

VST3: `DirectPipe Receiver.vst3`를 VST3 폴더에 복사:
- `C:\Program Files\Common Files\VST3\`

본체와 Receiver가 모두 FanOut을 지원하면(4.4.0부터) 같은 처리 음성을 최대 8곳에 독립적으로 보낼 수 있습니다.
기존 방식으로 연결한 Receiver 하나도 함께 사용할 수 있습니다. 새 Receiver가 구형 본체에 연결하면
`Connected (v1)`이 표시되며 Receiver 하나만 사용할 수 있습니다. DirectPipe와 수신 앱의 샘플레이트를 같게 설정하세요.
/ DirectPipe and Receiver support up to eight independent connections when both support FanOut (introduced in 4.4.0).
One legacy Receiver can also connect. With an older DirectPipe host, a newer Receiver shows `Connected (v1)` and only one Receiver can use that connection. Match the sample rates in DirectPipe and the receiving app.

---

## macOS (Beta)

### 오디오 드라이버 / Audio Drivers

- **CoreAudio** — macOS에서 DirectPipe가 사용하는 오디오 드라이버입니다. / DirectPipe uses CoreAudio on macOS.

입력 미터가 움직이지 않으면 **시스템 설정 → 개인정보 보호 및 보안 → 마이크**에서 DirectPipe의 접근을 허용하세요. 인터페이스에 마이크를 하나 연결했다면 **Audio → Input**에서 인터페이스를 고르고 **Input capture → Mono (single channel) → Input Ch**에서 마이크 단자를 선택하세요.

If the input meter stays silent, check DirectPipe under **System Settings → Privacy & Security → Microphone**. For one mic, select the interface under **Audio → Input**. Choose **Mono (single channel)** under **Input capture**, then the microphone socket under **Input Ch**. [Apple의 마이크 권한 안내 / Microphone permissions](https://support.apple.com/en-us/102071)

### 핫키 / Hotkeys (접근성 권한 필요)

`CGEventTap`으로 시스템 전역 키 이벤트 캡처. **접근성 권한**이 필요합니다.

1. DirectPipe 최초 실행 시 접근성 권한 요청 다이얼로그 표시
2. **시스템 설정** → **개인 정보 보호 및 보안** → **접근성** → DirectPipe 허용
3. 권한을 허용하지 않으면 핫키는 작동하지 않음 (MIDI/Stream Deck/HTTP로 대체 가능)

> System Settings → Privacy & Security → Accessibility → Allow DirectPipe.
> Without this permission, hotkeys won't work (use MIDI/Stream Deck/HTTP as alternatives).

### Gatekeeper 보안 경고 / Security Warning

DirectPipe 4.5.4 앱은 임시 서명되었으며 Apple 공증을 받지 않았습니다. 공식 GitHub 릴리스에서 받은 DMG의 SHA-256을 `checksums.sha256`과 대조하세요. 파일의 출처를 신뢰하고 해시가 일치하면 **시스템 설정 → 개인정보 보호 및 보안**에서 실행 허용 여부를 결정하세요.

The 4.5.4 app is ad-hoc signed and has no Apple notarization. Compare the official DMG with `checksums.sha256`. If you trust the source and the hash matches, review the warning in **System Settings → Privacy & Security** before deciding whether to use **Open Anyway**. [Apple 안내 / Apple guidance](https://support.apple.com/en-us/102445)

### 자동 시작 / Auto Start

`~/Library/LaunchAgents/com.directpipe.host.plist` 파일 생성/삭제.
설정 탭 또는 트레이 메뉴에서 토글.

### 자동 업데이트 / Auto Update

새 버전 감지 시 "View on GitHub" 버튼으로 릴리즈 페이지 안내. 수동 다운로드 필요.

> macOS does not support in-app auto-update. Click "View on GitHub" to download manually.

### Receiver 설치 / Receiver Installation

**VST2** (OBS용): `DirectPipe Receiver.vst`를 VST 폴더에 복사:
- `~/Library/Audio/Plug-Ins/VST/`
- `/Library/Audio/Plug-Ins/VST/`

**VST3**: `DirectPipe Receiver.vst3`를 VST3 폴더에 복사:
- `~/Library/Audio/Plug-Ins/VST3/`

**AU**: `DirectPipe Receiver.component`를 AU 폴더에 복사:
- `~/Library/Audio/Plug-Ins/Components/`

> OBS on macOS only supports VST2 filters. Use the .vst bundle for OBS.

### 엔타이틀먼트 / Entitlements

빌드 시 앱에 임시 서명할 때 `host/Resources/Entitlements.plist`의 다음 권한을 적용합니다. / The build applies these entitlements from `host/Resources/Entitlements.plist` when ad-hoc signing the app.

- `com.apple.security.device.audio-input` — 마이크 접근 / Microphone access
- `com.apple.security.cs.allow-unsigned-executable-memory` — VST 플러그인 로딩 (JIT/dynamic code) / VST plugin loading
- `com.apple.security.cs.disable-library-validation` — 서드파티 VST/AU dylib 로딩 / Third-party plugin loading

`Info.plist`에도 아래 권한 설명이 포함됩니다 / Info.plist includes these usage descriptions:
- `NSMicrophoneUsageDescription` — 마이크 권한 다이얼로그 / Microphone permission dialog
- `NSAccessibilityUsageDescription` — 접근성 권한 다이얼로그 (핫키용) / Accessibility dialog (for hotkeys)
- `NSLocalNetworkUsageDescription` — 네트워크 권한 (WebSocket/HTTP 서버) / Network (WebSocket/HTTP server)

### macOS 알려진 제한 / Known Limitations

- ASIO 미지원 (macOS에 ASIO 없음, CoreAudio가 네이티브 저지연 지원)
- 인앱 자동 업데이트 미지원 (GitHub 링크로 수동 다운로드)
- WASAPI 관련 기능 비활성 (Exclusive Mode, Low Latency 등)

---

## Linux (Experimental)

4.5.4의 Linux x86_64 배포본은 Ubuntu 24.04에서 빌드했습니다. 본체와 VST2·VST3 Receiver 모두 `GLIBC_2.38`과 `GLIBCXX_3.4.32` 심볼이 필요합니다. 시작 또는 플러그인 로딩 중 해당 버전을 찾지 못하면 호환되는 환경에서 실행하거나 대상 배포판에서 [직접 빌드](BUILDING.md)하세요.

The Linux x86_64 package was built on Ubuntu 24.04. The host and both Receiver formats require `GLIBC_2.38` and `GLIBCXX_3.4.32` symbols. If either is missing at launch or when loading a plugin, use a compatible runtime or [build from source](BUILDING.md) on the target distribution.

### 오디오 드라이버 / Audio Drivers

- **ALSA** — 기본 Linux 오디오
- **JACK** — 전문 오디오 (낮은 지연, 유연한 라우팅)

> PipeWire를 사용하는 경우 JACK 호환 레이어를 통해 동작합니다.
> If using PipeWire, it works through the JACK compatibility layer.

### 시스템 패키지 / System Packages

```bash
# Ubuntu/Debian
sudo apt-get install libasound2-dev libjack-jackd2-dev \
  libfreetype-dev libx11-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libgl-dev

# Fedora
sudo dnf install alsa-lib-devel jack-audio-connection-kit-devel \
  freetype-devel libX11-devel libXrandr-devel libXinerama-devel \
  libXcursor-devel mesa-libGL-devel
```

> `libwebkit2gtk`와 `libcurl`은 필요 없음 (`JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`).
> `libwebkit2gtk` and `libcurl` are NOT required (`JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`).

### 핫키 / Hotkeys

현재 Linux에서는 글로벌 핫키가 지원되지 않습니다. Hotkeys 탭에는 지원되지 않음을 안내하는 메시지가 표시되며, MIDI, WebSocket, HTTP API를 통한 외부 제어를 안내합니다.

> **Linux Hotkeys:** Global hotkeys are not supported on Linux. The Hotkeys tab shows an informational message directing users to MIDI, WebSocket, or HTTP API for external control.

### 자동 시작 / Auto Start

XDG autostart 표준을 따릅니다. `~/.config/autostart/directpipe.desktop` 파일 생성/삭제.

### Receiver 설치 / Receiver Installation

**VST2**: `libDirectPipe Receiver.so`를 VST 폴더에 복사:
- `~/.vst/`
- `/usr/lib/vst/`
- `/usr/local/lib/vst/`

**VST3**: `DirectPipe Receiver.vst3`를 VST3 폴더에 복사:
- `~/.vst3/`
- `/usr/lib/vst3/`
- `/usr/local/lib/vst3/`

### Linux 알려진 제한 / Known Limitations

- 글로벌 핫키 미지원
- 시스템 트레이: 데스크톱 환경에 따라 다름 (GNOME은 확장 필요)
- 인앱 자동 업데이트 미지원
- 테스트가 제한적 (실험적 지원)

---

## 크로스 플랫폼 데이터 호환성 / Cross-Platform Data Compatibility

### 백업/복원 / Backup & Restore

백업 파일(`.dpbackup`, `.dpfullbackup`)에는 `platform` 필드가 포함됩니다. **같은 OS끼리만 복원 가능**합니다. 다른 OS에서 만든 백업을 복원하려 하면 경고 다이얼로그가 표시되고 차단됩니다.

Backup files (`.dpbackup`, `.dpfullbackup`) include a `platform` field. **Restore is only supported between the same OS.** Attempting to restore a backup from a different OS shows a warning dialog and is blocked.

이유 / Reason:
- 오디오 드라이버 타입이 OS별로 다름 (WASAPI vs CoreAudio vs ALSA)
- VST 플러그인 경로가 OS별로 다름 (`C:\Program Files\...` vs `/Library/Audio/...`)
- 핫키 코드가 OS별로 다름 (Windows VK codes vs macOS key codes)
- 오디오 장치 이름이 OS별로 다름

> `platform` 필드가 없는 레거시 백업(v3.10.0 이전)은 호환성을 위해 허용됩니다.
> Legacy backups without `platform` field (pre-v3.10.0) are accepted for compatibility.

### 프리셋 / Presets

`.dppreset` 파일은 VST 체인만 포함하므로 이론적으로 크로스 플랫폼 호환이 가능하나, 플러그인 경로와 포맷이 OS별로 다르므로 실제로는 같은 OS에서 사용하는 것을 권장합니다.

`.dppreset` files contain only the VST chain, so they're theoretically cross-platform compatible. However, plugin paths and formats differ per OS, so using presets on the same OS is recommended in practice.

### CJK 폰트 / CJK Font Support

플랫폼별로 다른 CJK 폰트를 자동 선택합니다:
- **Windows**: Malgun Gothic, Microsoft YaHei, Yu Gothic
- **macOS**: Apple SD Gothic Neo, PingFang SC, Hiragino Sans
- **Linux**: Noto Sans CJK KR, Noto Sans CJK SC, DejaVu Sans

Platform-specific CJK fonts are auto-selected for correct rendering of Korean, Chinese, and Japanese characters.

---

## 빌드 / Build

각 플랫폼별 빌드 방법은 [Build Guide](BUILDING.md)를 참조하세요.

See [Build Guide](BUILDING.md) for platform-specific build instructions.

## Bundled effects

**+ Add Plugin → Built-in** includes LiveTrack RNNoise on Windows x64, Linux x64 (built on Ubuntu 24.04), and macOS 13+ on Apple Silicon. The original macOS VST3 is arm64-only. Run the host natively on Apple Silicon. Intel Macs retain the existing noise processors and Auto.

DPWIM v0.3.5 is a Windows x64 mixer for app and desktop playback. Process loopback depends on Windows support. An ASIO microphone can remain the main input. [Setup](DPWIM_WINDOWS_SETUP.md).
