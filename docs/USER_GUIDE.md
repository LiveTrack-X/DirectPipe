# DirectPipe User Guide / 사용자 가이드

> **Guide Version 4.5.7 / 4.5.7 사용 가이드** · [4.5.7 checks / 검증 기록](RELEASE_4_5_7.md) · [Releases / 릴리스](https://github.com/LiveTrack-X/DirectPipe/releases)
> [업데이트 방법 / Update instructions](#인앱-업데이트--in-app-update) · [플랫폼 가이드 / Platform guide](PLATFORM_GUIDE.md)

## 시작하기 / Getting Started

처음 사용하신다면 [Quick Start 가이드](QUICKSTART.md)를 먼저 읽어보세요. 3단계면 됩니다:

1. **DirectPipe 실행** → Audio 탭에서 마이크 선택
2. **[Auto] 버튼 클릭** → 노이즈 제거 + 자동 볼륨 + 필터 즉시 적용
3. **Discord/OBS에서 사용하려면** 출력 경로 설정 (가상 케이블 또는 Receiver)

If you're new, start with the [Quick Start guide](QUICKSTART.md). 3 steps:

1. **Launch DirectPipe** → Select your mic in Audio tab
2. **Click [Auto]** → Noise removal + auto volume + filter applied instantly
3. **To use in Discord/OBS**, set up output routing (virtual cable or Receiver)

> VST 플러그인(음향 효과 소프트웨어)을 몰라도 괜찮습니다 — [Auto] 버튼 하나로 기본적인 마이크 보정이 완료됩니다. 더 세밀한 조정은 VST 플러그인으로.
>
> Don't know what VST plugins (audio effect software) are? No worries — the [Auto] button handles essential mic correction. Fine-tune further with VST plugins.

---

## DirectPipe란? / What is DirectPipe?

DirectPipe는 실시간 VST2/VST3 호스트입니다. USB 마이크 입력에 노이즈 제거, EQ, 컴프레서 등 VST 플러그인을 걸어 실시간으로 처리한 뒤, Discord·Zoom·OBS 등 다른 앱에서 사용할 수 있도록 출력합니다. 시스템 트레이(macOS: 메뉴 바)에 상주하며, 키보드 단축키·MIDI·Stream Deck·HTTP API로 원격 제어할 수 있습니다.

> **플랫폼 지원** — Windows 10/11 x64는 안정판, macOS 10.15 이상 범용 빌드는 베타, Linux x86_64는 실험 단계입니다. 플랫폼별 설치 조건은 [플랫폼 가이드](PLATFORM_GUIDE.md)를 확인하세요.

DirectPipe is a real-time VST2/VST3 host. It processes your USB microphone input through VST plugins (noise removal, EQ, compressor, etc.) and routes the output to other apps like Discord, Zoom, or OBS. It runs in the system tray (macOS: menu bar) and can be remotely controlled via hotkeys, MIDI, Stream Deck, or HTTP API.

> **Platform support** — Windows 10/11 x64 is stable, macOS 10.15+ universal is in beta, and Linux x86_64 is experimental. See the [platform guide](PLATFORM_GUIDE.md) for installation requirements.

```
USB 마이크 → DirectPipe (VST 플러그인 체인) → Main Output (가상 케이블 → Discord/Zoom)
                                                 ├→ Monitor Output (헤드폰)
                                                 ├→ IPC Output (OBS DirectPipe Receiver)
                                                 └→ WAV Recording
```

---

## 빠른 시작 / Quick Start

> 더 자세한 단계별 가이드는 [Quick Start 가이드](QUICKSTART.md)를 참조하세요. / For a detailed step-by-step walkthrough, see the [Quick Start guide](QUICKSTART.md).

### 1단계: 기본 설정 / Step 1: Basic Setup

1. **DirectPipe 실행** — 현재 신뢰된 Windows 코드 서명 인증서가 없어 Windows 패키지는 미서명입니다. 공식 GitHub Release에서만 내려받고 ZIP을 `checksums.sha256`과 대조하세요. 서명이 있는 빌드는 서명 상태도 `Valid`여야 합니다:
   - **Windows**: 공식 해시가 일치하고, 존재하는 서명이 유효한데도 SmartScreen 평판 경고가 남으면 "추가 정보" → "실행"을 선택할 수 있습니다
   - **macOS** — 앱은 임시 서명되었으며 Apple 공증을 받지 않았습니다. 공식 DMG의 해시를 확인하고 [Gatekeeper 안내](PLATFORM_GUIDE.md#gatekeeper-보안-경고--security-warning)를 참조하세요.
   - **Linux**: `chmod +x DirectPipe` 후 실행
2. **Audio 탭**에서 드라이버 선택 (대부분 기본값으로 자동 선택됨):
   - **Windows Audio (WASAPI)** — 대부분의 Windows 사용자에게 권장 (기본값)
   - **ASIO** — 저지연이 필요한 경우 (오디오 인터페이스 필요, Windows 전용)
   - **CoreAudio** — macOS 기본 드라이버
   - **ALSA / JACK** — Linux 드라이버
3. **Input** — USB 마이크 선택
4. **[Auto] 클릭** — 노이즈 제거 + 자동 볼륨 + 필터 즉시 적용 (VST 플러그인을 몰라도 OK)
5. **Output** — Discord/OBS에 보내려면 가상 오디오 케이블 선택 (예: Windows `VB-Cable`, macOS `BlackHole`, Linux `PipeWire`)

---

1. **Launch DirectPipe** — DirectPipe currently has no trusted Windows code-signing certificate, so Windows packages are unsigned. Verify the official Release ZIP against `checksums.sha256`; if a signature is present, require it to be `Valid`:
   - **Windows**: If the official hash matches and any present signature is valid but a SmartScreen reputation warning remains, you can choose "More info" → "Run anyway"
   - **macOS** — The app is ad-hoc signed and has no Apple notarization. Verify the official DMG hash and review the [Gatekeeper guidance](PLATFORM_GUIDE.md#gatekeeper-보안-경고--security-warning).
   - **Linux**: `chmod +x DirectPipe` then run
2. **Audio tab** — Select driver (usually auto-selected by default):
   - **Windows Audio (WASAPI)** — Recommended for most Windows users (default)
   - **ASIO** — For lowest latency (requires audio interface, Windows only)
   - **CoreAudio** — Default macOS driver
   - **ALSA / JACK** — Linux drivers
3. **Input** — Select your USB microphone
4. **Click [Auto]** — Noise removal + auto volume + filter applied instantly (no VST knowledge needed)
5. **Output** — To send to Discord/OBS, select a virtual audio cable (e.g., Windows `VB-Cable`, macOS `BlackHole`, Linux `PipeWire`)

### 2단계: 플러그인 추가 (고급) / Step 2: Add Plugins (Advanced)

> [Auto] 버튼만으로 충분하다면 이 단계를 건너뛰어도 됩니다. / If [Auto] is enough for your needs, you can skip this step.

1. **Scan... → Scan for Plugins**에서 플러그인을 검색하세요. 새로 설치하거나 변경한 플러그인이 있으면 다시 실행하세요.
2. **"+ Add Plugin"** 클릭 → 목록에서 원하는 플러그인 선택
3. 플러그인이 체인에 추가됨 — **Edit** 버튼으로 플러그인 GUI 열기

**추천 무료 플러그인 / Recommended free plugins:**
- [ReaPlugs](https://www.reaper.fm/reaplugs/) — EQ, 컴프레서, 게이트 (무료) / EQ, compressor, gate (free)
- [RNNoise](https://github.com/werman/noise-suppression-for-voice) — AI 노이즈 제거 (무료) / AI noise removal (free)
- [TDR Nova](https://www.tokyodawn.net/tdr-nova/) — 다이나믹 EQ (무료) / Dynamic EQ (free)

---

1. Choose **Scan... → Scan for Plugins**. Scan again after installing or updating plugins.
2. Click **"+ Add Plugin"** → Select a plugin from the list
3. Plugin is added to the chain — Click **Edit** to open the plugin GUI

### 3단계: 다른 앱에서 사용 / Step 3: Use in Other Apps

**Discord / Zoom / Google Meet:**

가상 오디오 케이블을 설치하면 DirectPipe의 출력을 다른 앱에서 마이크로 인식하게 할 수 있습니다. / Install a virtual audio cable so other apps see DirectPipe's output as a microphone.

| 플랫폼 / Platform | 가상 케이블 / Virtual Cable | 설치 / Install |
|---|---|---|
| **Windows** | [VB-Audio Virtual Cable](https://vb-audio.com/Cable/) | 설치 후 PC 재부팅 / Install + reboot |
| **macOS** | [BlackHole](https://existential.audio/blackhole/) | Homebrew: `brew install blackhole-2ch` |
| **Linux** | PipeWire (내장 / built-in) | `pw-loopback`으로 가상 장치 생성 / Create virtual device with `pw-loopback` |

1. [VB-Audio Virtual Cable](https://vb-audio.com/Cable/) (Windows), [BlackHole](https://existential.audio/blackhole/) (macOS), 또는 PipeWire (Linux) 설치 / Install for your platform
2. DirectPipe Audio 탭: Output → 가상 케이블 입력 선택 (Windows: `CABLE Input`, macOS: `BlackHole 2ch`, Linux: PipeWire loopback) / Audio tab: Output → select virtual cable input
3. Discord/Zoom 음성 설정: 마이크 → 가상 케이블 출력 선택 / Voice settings: mic → select virtual cable output

```
USB 마이크 → DirectPipe → 가상 케이블 (VB-Cable / BlackHole / PipeWire)
USB Mic   → DirectPipe → Virtual Cable Input
                                ↓
              Discord/Zoom ← 가상 케이블 출력 (마이크로 인식 / recognized as mic)
```

**OBS (Receiver VST2 — 가상 케이블 불필요 / no virtual cable needed):**
1. Receiver 플러그인을 VST2 폴더에 복사 / Copy the Receiver plugin to a VST2 folder:
   - **Windows**: `DirectPipe Receiver.dll` → `C:\Program Files\VSTPlugins\` (권장 / recommended), `C:\Program Files\Common Files\VST2\`, 또는 / or `C:\Program Files\Steinberg\VstPlugins\`
   - **macOS**: `DirectPipe Receiver.vst` → `~/Library/Audio/Plug-Ins/VST/`
   - **Linux**: `libDirectPipe Receiver.so` → `~/.vst/` 또는 / or `/usr/lib/vst/`
2. DirectPipe에서 **VST** 버튼 클릭 (IPC 출력 켜기) / Click **VST** button in DirectPipe (enable IPC output)
3. OBS → 오디오 소스 → 필터 → VST 2.x 플러그인 → **DirectPipe Receiver** 선택 / OBS → audio source → Filters → VST 2.x Plugin → select **DirectPipe Receiver**

```
USB 마이크 → DirectPipe (VST 이펙트)
USB Mic   → DirectPipe (VST effects)
      ↓ IPC (공유 메모리 / shared memory)
OBS [DirectPipe Receiver 필터 / filter] → 방송/녹화 / stream/record
```

> **Tip**: 가상 케이블과 DirectPipe Receiver를 **동시에** 사용할 수 있습니다. Discord는 가상 케이블로, OBS는 DirectPipe Receiver로 각각 보내면 됩니다.
> You can use a virtual cable and DirectPipe Receiver **simultaneously**. Send Discord via virtual cable and OBS via DirectPipe Receiver.

### 가상 케이블 vs DirectPipe Receiver 선택 가이드 / Virtual Cable vs DirectPipe Receiver: Which to Use

| | 가상 케이블 / Virtual Cable | DirectPipe Receiver (IPC) |
|---|---|---|
| **대상 앱 / Target apps** | Discord, Zoom, Teams 등 **마이크 입력을 선택하는 앱** / Apps that **select mic input** | OBS 등 **VST 필터를 지원하는 앱** / Apps that **support VST filters** |
| **설치 / Setup** | 가상 케이블 드라이버 설치 필요 (Windows: VB-Cable, macOS: BlackHole, Linux: PipeWire) / Install virtual cable driver | 플러그인 파일 복사만 하면 됨 (Windows: .dll, macOS: .vst/.component, Linux: .so). OBS는 VST2만 지원 / Just copy the plugin file. OBS only supports VST2 |
| **원리 / How it works** | DirectPipe → 가상 케이블 → 앱이 "마이크"로 인식 / App recognizes as "mic" | DirectPipe → 공유 메모리 IPC → 앱 내 Receiver 플러그인이 수신 / Receiver plugin receives via shared memory |
| **지연 / Latency** | 가상 케이블 버퍼 + 오디오 버퍼에 따라 다름 / Depends on virtual cable + audio buffers | Receiver 보고 버퍼 분량은 48kHz에서 약 5~85ms. 전체 경로의 실측값은 아님 / Reported Receiver buffering is about 5–85ms at 48kHz, not measured end-to-end latency |
| **장점 / Pros** | 어떤 앱이든 "마이크"로 인식 가능 / Any app can use it as "mic" | 가상 케이블 설치 불필요, 시스템 깔끔 / No virtual cable needed, clean system |
| **제한 / Cons** | 가상 오디오 드라이버 설치 필요 / Requires virtual audio driver | VST 필터 지원 앱에서만 사용 가능. OBS는 모든 플랫폼에서 VST2만 지원 / Only in apps supporting VST filters. OBS supports VST2 only on all platforms |

**동시 사용 (권장)**: Discord는 가상 케이블로, OBS는 DirectPipe Receiver로 보내면 **각 앱의 마이크를 OUT/VST 버튼으로 독립 제어** 가능.

**Dual use (recommended)**: Send Discord via virtual cable, OBS via DirectPipe Receiver — independently control each app's mic with OUT/VST buttons.

### Receiver VST2 설치 및 OBS 설정 상세 가이드 / Receiver VST2 Installation & OBS Setup

#### 1단계: DLL 설치 / Step 1: Install DLL

Receiver 플러그인 파일을 아래 VST2 폴더 **중 하나**에 복사합니다.

Copy the Receiver plugin file to **one** of these VST2 folders:

기존 파일을 교체할 때는 먼저 Receiver를 불러온 앱을 종료하세요. Windows 기존 설치본은 **Settings > Update Receiver...**에서 경로를 확인하고 갱신할 수도 있습니다. / Before replacing an existing file, close apps that have loaded it. On Windows, **Settings > Update Receiver...** can locate and update an existing installation.

**Windows** (`DirectPipe Receiver.dll`):

| 경로 / Path | 비고 / Note |
|---|---|
| `C:\Program Files\VSTPlugins\` | **권장** / Recommended |
| `C:\Program Files\Common Files\VST2\` | 대체 경로 / Alternative |
| `C:\Program Files\Steinberg\VstPlugins\` | Steinberg 기본 / Steinberg default |

**macOS** (`DirectPipe Receiver.vst`):

| 경로 / Path | 비고 / Note |
|---|---|
| `~/Library/Audio/Plug-Ins/VST/` | **권장** / Recommended |

**Linux** (`libDirectPipe Receiver.so`):

| 경로 / Path | 비고 / Note |
|---|---|
| `~/.vst/` | 사용자 디렉토리 / User directory |
| `/usr/lib/vst/` | 시스템 전체 / System-wide |

> Receiver 플러그인은 GitHub 릴리즈에 DirectPipe와 함께 포함되어 있습니다. / The Receiver plugin is included in the GitHub release alongside DirectPipe.

OBS의 **기본 VST 2.x 필터**에는 VST2 파일을 사용하며 VST3 bundle이나 AU를 선택하지 않습니다. Linux에서 `VST_PATH`를 설정했다면 그 경로가 기본 검색 경로를 대신합니다. / Use the VST2 file for OBS's **built-in VST 2.x filter**, not the VST3 bundle or AU. On Linux, an explicit `VST_PATH` overrides the default search folders. [OBS 공식 설치 경로 / Official OBS search paths](https://obsproject.com/kb/vst-2-x-plugin-filter).

#### 2단계: OBS 설정 / Step 2: Configure OBS

1. OBS에서 실제로 오디오 처리가 실행되는 **활성 오디오 소스**를 추가하거나 선택합니다 (예: 오디오 입력 캡처)
2. 해당 소스 → **필터** 클릭
3. **"+"** → **"VST 2.x 플러그인"** 선택
4. 플러그인 목록에서 **"DirectPipe Receiver"** 선택
5. **"플러그인 인터페이스 열기"** 클릭

1. Add or select an **active audio source** in OBS that receives audio processing callbacks (for example, Audio Input Capture)
2. Click **Filters** on that source
3. Click **"+"** → **"VST 2.x Plugin"**
4. Select **"DirectPipe Receiver"** from the dropdown
5. Click **"Open Plugin Interface"**

> **중요**: DirectPipe Receiver는 **입력 버스가 없는 출력 전용 플러그인**으로 소스의 샘플을 DirectPipe 음성으로 대체합니다. 다만 OBS가 해당 소스의 처리를 멈추면 Receiver도 호출되지 않으므로, 존재하지 않거나 작동하지 않는 입력 장치를 사용해도 된다는 뜻은 아닙니다.
>
> **Important**: DirectPipe Receiver is an **output-only plugin with no input bus**: it replaces the source's samples with DirectPipe audio. It still needs the host to call its processor, so a missing or inactive source/device is not interchangeable with a working one. [OBS audio-filter behavior](https://github.com/obsproject/obs-studio/blob/master/plugins/obs-vst/obs-vst.cpp).

#### 3단계: DirectPipe에서 IPC 켜기 / Step 3: Enable IPC in DirectPipe

DirectPipe 하단의 **VST** 버튼 클릭 → 초록색으로 바뀌면 IPC 출력 활성화.

Click the **VST** button at the bottom of DirectPipe → green = IPC output enabled.

#### 4단계: 연결 확인 / Step 4: Verify Connection

Receiver 플러그인 GUI에서 다음을 확인합니다:

Check the Receiver plugin GUI for:

| 표시 / Indicator | 의미 / Meaning |
|---|---|
| 🟢 **Connected** | 독립 큐에 연결 / Connected to an independent queue |
| 🟢 **Connected (v1)** | 구형 단일 수신 경로. 해당 경로에는 Receiver 하나만 사용 / Legacy path; use one Receiver on that path |
| 🔴 **Connecting...** | 독립 슬롯을 확보하고 본체의 첫 오디오 처리를 기다림 / Slot claimed; waiting for the producer's first processing call |
| 🔴 **Receiver limit** | 독립 슬롯 8개 사용 중. 사용하지 않는 필터를 언로드하거나 해당 호스트 종료 / All eight slots are in use; unload an unused filter or close its host |
| 🔴 **Update needed** | 지원하지 않거나 유효하지 않은 연결 형식. 본체·Receiver 버전 확인 / Unsupported or invalid transport; check host and Receiver versions |
| 🔴 **Disconnected** | DirectPipe 미실행 또는 IPC 꺼짐 / DirectPipe not running or IPC disabled |
| **48000Hz 2ch** | 수신 중인 오디오 포맷 / Receiving audio format |
| **SR mismatch: 48000 vs 44100** | 샘플레이트 불일치 경고 (아래 참조) / Sample rate mismatch warning (see below) |

**4.4.0 연결 범위:** 새 Receiver 최대 8개와 별도 호환 경로의 구형 Receiver 1개가 같은 처리 음성을 받을 수 있습니다. 각 Receiver의 Mute·Buffer는 독립이며 본체 **VST** 버튼은 전체 송신을 켜고 끕니다. 슬롯은 플러그인 인스턴스가 보유하므로 편집 창만 닫아서는 해제되지 않습니다. 여러 Receiver 출력을 같은 OBS 믹스에 합치면 같은 음성이 중복될 수 있습니다.

**4.4.0 connection scope:** Up to eight new Receivers plus one legacy Receiver on the separate compatibility path can receive the same processed audio. Local Mute/Buffer are independent; the host **VST** button controls all transmission. Slots belong to plugin instances, not editor windows. Mixing multiple Receiver outputs into the same OBS mix can duplicate the audio.

#### 5단계: 버퍼 크기 선택 / Step 5: Choose Buffer Size

Receiver 플러그인 GUI의 **Buffer** 드롭다운에서 지연과 안정성의 균형을 선택합니다.

Select the balance between latency and stability in the Receiver plugin GUI **Buffer** dropdown.

아래는 48kHz 기준 **보고 버퍼 지연**입니다. 마이크·드라이버·플러그인·OBS의 추가 지연은 포함하지 않습니다. / These are **reported buffering values at 48kHz**; microphone, driver, plugin and OBS delays are additional.

| 프리셋 / Preset | 샘플 / Samples | @48kHz | 권장 용도 / Recommended Use |
|---|---|---|---|
| **Ultra Low** | 256 | ~5ms | 최소 지연, 고사양 PC / Minimum latency, high-end PC |
| **Low** | 512 | ~10ms | **대부분의 사용자 / Most users** |
| **Medium** (기본 / default) | 1024 | ~21ms | 안정적 / Stable |
| **High** | 2048 | ~42ms | CPU 부하 높을 때 / High CPU load |
| **Safe** | 4096 | ~85ms | 끊김 자주 발생 시 / Frequent crackling |

4.5.2부터 새 Receiver만 Medium을 기본값으로 사용합니다. 기존 OBS/DAW 프로젝트에
저장된 Ultra Low/Low/Medium/High/Safe 선택은 그대로 복원됩니다. / Since 4.5.2, new
Receivers default to Medium. Existing OBS/DAW projects retain their saved choice
from all five presets.

#### 6단계: 샘플레이트 맞추기 / Step 6: Match Sample Rates

DirectPipe와 OBS의 샘플레이트가 다르면 **피치/속도 변동**이 발생합니다. 반드시 동일하게 맞추세요.

If DirectPipe and OBS sample rates differ, **pitch/speed artifacts** occur. They must match.

| 확인 위치 / Where | 설정 경로 / Setting Path |
|---|---|
| **DirectPipe** | Audio 탭 → Sample Rate / Audio tab → Sample Rate |
| **OBS** | 설정 → 오디오 → 샘플 레이트 / Settings → Audio → Sample Rate |

> 권장: **48000Hz** (대부분의 스트리밍 표준). / Recommended: **48000Hz** (standard for most streaming).

#### 완성된 신호 흐름 / Complete Signal Flow

```
USB 마이크
    ↓
DirectPipe (VST 이펙트 체인: 노이즈 제거, EQ, 컴프 ...)
    ↓ IPC (공유 메모리, 가상 케이블 불필요)
OBS [오디오 소스 → 필터: DirectPipe Receiver]
    ↓
방송 / 녹화
```

---

## UI 구성 / UI Layout

DirectPipe는 2컬럼 레이아웃입니다. / DirectPipe uses a two-column layout.

**왼쪽 컬럼 / Left Column:**
- INPUT 레벨 미터 (dB 로그 스케일, 좌측 가장자리) / INPUT level meter (dB log scale, left edge)
- 입력 게인 슬라이더 (0.0x ~ 2.0x) + [Auto] 버튼 / Input gain slider (0.0x ~ 2.0x) + [Auto] button
- Save Preset / Load Preset 버튼 / Save Preset / Load Preset buttons
- Quick Preset Slots (A ~ E)
- VST 플러그인 체인 (드래그 앤 드롭 순서 변경, 하단에 Add Plugin / Scan / Remove 버튼) / VST plugin chain (drag-and-drop reorder, Add Plugin / Scan / Remove buttons at bottom)
- 뮤트 인디케이터 (OUT / MON / VST) / Mute indicators (OUT / MON / VST)
- PANIC MUTE 버튼 / PANIC MUTE button

**오른쪽 컬럼 / Right Column:**
- 4개 탭: **Audio** / **Output** / **Controls** / **Settings** / 4 tabs
- OUTPUT 레벨 미터 / OUTPUT level meter

**하단 상태 바 / Status Bar:**
- 총 추정 레이턴시 (드라이버 보고 입력·출력 지연, 미보고 방향은 1버퍼 대체 + 활성 플러그인 체인 보고 PDC), CPU 사용률 (%) + XRun 카운터 (60초간), 오디오 포맷, 포터블 모드 표시 (Audio Only 시 주황색). 콜백 처리시간은 CPU/XRun 진단용이며 총 지연에 합산하지 않음 / Total estimated latency (driver-reported input/output latency with per-direction one-buffer fallback + active plugin-chain reported PDC), CPU usage (%) + XRun counter (60s window), audio format, portable mode indicator (orange in Audio Only). Callback time is diagnostic only
- 상태바 값은 하드웨어 루프백 실측값이 아니며 Receiver/OBS 버퍼 지연은 포함하지 않음 / The status-bar value is not a hardware loopback measurement and excludes Receiver/OBS buffering
- XRun은 최근 60초간 드라이버가 보고한 횟수입니다. `0`은 측정 결과가 0건, `N/A`는 장치가 없거나 측정값을 제공하지 않는 상태입니다. / XRun shows the driver's count over the last 60 seconds. `0` means zero events and `N/A` means no device or no measurement. A positive count appears in red.
- 오류/경고/정보 알림 (자동 페이드) / Error/warning/info notifications (auto-fade)
- 버전 정보 + 업데이트 알림 / Version info + update notification

---

## 오디오 설정 (Audio 탭) / Audio Settings

### 드라이버 타입 / Driver Type

Audio 탭의 **Driver** 드롭다운에서 드라이버를 선택할 수 있습니다. 사용 가능한 드라이버는 플랫폼에 따라 다릅니다. / Select a driver from the Audio tab Driver dropdown. Available drivers depend on your platform.

#### Windows 드라이버 / Windows Drivers

| | Windows Audio | Low Latency | Exclusive Mode | ASIO |
|---|---|---|---|---|
| **지연** / Latency | 장치·설정 의존 / Device/settings-dependent | 드라이버 주기 의존 / Driver-period-dependent | 장치·설정 의존 / Device/settings-dependent | 장치·설정 의존 / Device/settings-dependent |
| **설치** / Setup | 없음 / None | 없음 / None | 없음 / None | 드라이버 필요 / Driver required |
| **마이크 공유** / Shared | O | O | X | 장치에 따라 다름 / Depends on device |
| **추천** / Best for | **대부분의 사용자 / Most users** | 제한적 / Limited | 녹음 전용 / Recording only | 전문가 / Professionals |

- **DirectSound** — 레거시 호환용. 일반 사용은 Windows Audio부터 시작 / Legacy compatibility; start with Windows Audio for normal use.
- **Windows Audio** (추천) — WASAPI 공유 모드. 대부분의 사용자에게 가장 안정적 / WASAPI Shared mode, most reliable for most users
- **Windows Audio (Low Latency)** — IAudioClient3 기반. 지원 주기가 드라이버에 따라 달라 이름만으로 더 작은 버퍼를 보장하지 않음 / IAudioClient3-based; driver-reported periods determine the available buffer sizes, so the name alone does not guarantee a smaller buffer
- **Windows Audio (Exclusive Mode)** — 독점 모드. 다른 앱이 해당 장치를 사용할 수 없음 / Exclusive mode, no other apps can use the device
- **ASIO** — 오디오 인터페이스의 네이티브 드라이버 필요. 적용 버퍼와 입출력 지연을 확인 / Requires the interface's native driver; check the applied buffer and reported I/O latency

#### macOS 드라이버 / macOS Drivers (Beta)

- **CoreAudio** — macOS 기본 오디오 시스템. 별도 드라이버 없이 저지연 지원 / Default macOS audio system. Low latency without extra drivers

#### Linux 드라이버 / Linux Drivers (Experimental)

- **ALSA** — Linux 기본 오디오 레이어 / Default Linux audio layer
- **JACK** — 전문 오디오용 저지연 서버 (PipeWire JACK 호환 포함) / Low-latency audio server for professional use (including PipeWire JACK compatibility)

### 드라이버 선택 가이드 / Driver Selection Guide

**Windows:**

| 상황 / Situation | 권장 드라이버 / Recommended | 이유 / Why |
|---|---|---|
| USB 마이크만 사용 / USB mic only | **Windows Audio** | 별도 드라이버 불필요, 안정적 / No extra driver needed, stable |
| 오디오 인터페이스 보유 (Focusrite, MOTU 등) / Audio interface (Focusrite, MOTU, etc.) | **ASIO** | 제조사 드라이버로 버퍼·채널 제어. 전체 지연은 장치·플러그인에 따라 다름 / Native-driver buffer/channel control; total latency depends on the device and plugins |
| 자기 목소리 모니터링 필요 (최소 지연) / Self-monitoring with minimum latency | **ASIO** | 입출력이 하나의 장치에서 처리되어 별도 모니터 장치 불필요 / I/O on one device, no separate monitor needed |
| 다른 앱과 마이크 공유 필요 / Need to share mic with other apps | **Windows Audio** | WASAPI Shared = 비독점 접근 / WASAPI Shared = non-exclusive access |
| USB 마이크 + 최소 지연 원함 / USB mic + want lowest latency | **Windows Audio** | Low Latency 모드는 USB 마이크에서 제대로 지원 안 되는 경우 많음 / Low Latency mode often unsupported by USB mics |

**macOS:** CoreAudio가 유일한 드라이버이며 대부분의 상황에서 충분한 저지연 성능을 제공합니다. / CoreAudio is the only driver and provides sufficient low-latency performance for most situations.

**Linux:** USB 마이크는 ALSA, 오디오 인터페이스는 JACK (또는 PipeWire JACK) 권장. / ALSA for USB mics, JACK (or PipeWire JACK) for audio interfaces.

> **ASIO 모니터링 (Windows)**: 같은 ASIO 장치의 헤드폰 채널을 메인 출력으로 선택하면 별도 Monitor 경로 없이 처리된 목소리를 들을 수 있습니다. 실제 지연은 장치, 적용된 버퍼 크기, 플러그인에 따라 달라집니다. 다른 장치로도 듣고 싶을 때 Output 탭의 Monitor를 설정하세요.
>
> **ASIO monitoring (Windows)**: Select the headphone channels of the same ASIO device as the main output to hear your processed voice without the separate Monitor path. Actual latency depends on the device, applied buffer size, and plugins. Configure Monitor in the Output tab when you also want to listen through another device.

> **ASIO 복원 동작 (Windows)**: ASIO 입력/출력은 하나의 duplex ASIO 장치로 복원됩니다. 저장된 ASIO 장치가 시작 시 보이지 않으면 DirectPipe는 FL Studio ASIO, Realtek ASIO 같은 다른 ASIO 드라이버를 대신 열지 않고 저장된 장치가 다시 보일 때까지 대기합니다.
>
> **ASIO restore behavior (Windows)**: ASIO input/output restore as one duplex ASIO device. If the saved ASIO device is not visible at startup, DirectPipe waits for the saved device instead of opening another ASIO driver such as FL Studio ASIO or Realtek ASIO.

<a id="windows-mic-level-hold"></a>

### Windows 마이크 레벨 유지 / Windows Mic Level Hold

Audio 탭에서 입력을 선택한 뒤 **Keep Windows mic level at 100**을 켜면 해당
마이크의 Windows 입력 레벨 변경을 감지해 100으로 보정합니다. **기본 꺼짐**이며,
실제로 열린 장치의 ID를 확인할 수 있는 **Windows Audio 공유 모드와 Low Latency
Mode**에서만 사용할 수 있습니다. ASIO·독점 모드·DirectSound·다른 플랫폼이나
장치 식별 실패 시에는 비활성화 이유가 표시됩니다.

Select an input in Audio, then enable **Keep Windows mic level at 100** to
correct changes to that microphone's Windows input level. It is **off by
default** and supports **Windows Audio shared mode and Low Latency Mode** only
when the opened endpoint is exactly identified. ASIO, exclusive mode,
DirectSound, other platforms and unidentified inputs show a disabled reason.

- 같은 마이크를 사용하는 **다른 앱에도 적용**됩니다. 켜져 있으면 Windows에서
  직접 조절한 값도 100으로 돌아갑니다. 음소거·마이크 부스트·DirectPipe의 입력
  게인은 바꾸지 않습니다. / This affects **every app using that microphone**.
  Manual Windows slider changes are also corrected; mute, boost and DirectPipe
  input gain are unchanged.
- 끄거나 DirectPipe를 종료하면 보정을 중지하며 과거 볼륨을 복원하지 않습니다.
  장치 연결 해제·전환 시에는 기존 연결을 중지하고, 별도로 선택하지 않은 다른
  마이크에는 적용하지 않습니다. / Turning it off or closing DirectPipe stops
  corrections without restoring an old level. Disconnecting or switching stops
  the old binding; a different microphone requires its own opt-in.
- 장치별 선택은 설정·전체 백업에 저장합니다. 기존 설정에는 자동으로 켜지지
  않으며, 체인 전용 A–E/Auto 슬롯은 선택을 유지합니다. / Per-device choices are
  saved in settings/full backups. Old settings remain off; chain-only A–E/Auto
  slots preserve the current choices.

100은 드라이버의 최대 레벨이며 반드시 0 dB·무증폭을 뜻하지 않습니다. 입력이
과하면 이 옵션을 끄고 마이크의 게인·부스트를 확인하세요. / 100 is the driver's
maximum, not guaranteed 0 dB or unity gain. If the input clips, disable the
option and check the microphone's gain/boost.

### 샘플레이트 & 버퍼 크기 / Sample Rate & Buffer Size

> **Audio 탭의 샘플레이트가 전체 시스템에 적용됩니다**: VST 체인, 모니터 출력, IPC(DirectPipe Receiver) 모두 이 값을 따릅니다. 모니터 출력은 메인 SR에 맞지 않으면 `SampleRateMismatch` 상태로 표시되고, 메인 샘플레이트를 바꾸거나 모니터 장치를 다시 선택할 때까지 중지 상태를 유지합니다.
>
> **Audio tab sample rate applies globally**: VST chain, monitor output, and IPC (DirectPipe Receiver) all follow this value. Monitor output shows `SampleRateMismatch` if its device cannot match the main SR, and stays paused until you change the main sample rate or reselect the monitor device.

- **WASAPI** (Windows): 장치가 지원하는 크기만 표시. 지원하지 않는 크기 선택 시 가장 가까운 값으로 자동 전환 + 알림 표시 / Shows device-supported sizes only. Auto-fallback to closest supported size with notification
- **ASIO** (Windows): 장치가 지원하는 값만 표시. ASIO Control Panel에서 설정 가능 / Shows device-supported values only. Configurable via ASIO Control Panel
- **CoreAudio** (macOS): 장치가 지원하는 범위 내에서 선택 / Select within device-supported range
- **ALSA/JACK** (Linux): 장치 및 서버 설정에 따라 다름 / Depends on device and server configuration

**버퍼 크기 가이드 / Buffer size guide:**

| 버퍼 / Buffer | 한 버퍼 주기 (@48kHz) / One buffer period | 권장 / Recommended |
|---|---|---|
| 128 samples | ~2.7ms | 고사양 PC, 최소 지연 / High-end PC, minimum latency |
| 256 samples | ~5.3ms | 일반적인 시작점 / Common starting point |
| 512 samples | ~10.7ms | 안정적, 저사양 PC / Stable, low-end PC |
| 1024 samples | ~21.3ms | CPU 부하 높을 때 / High CPU load |

> Audio 탭의 `Estimated I/O Latency`는 드라이버가 보고한 입력+출력 지연을 사용하고, 어느 한 방향이 지연을 보고하지 않을 때만 그 방향을 1버퍼로 대체합니다. 최하단 `Latency`는 여기에 활성 플러그인 체인의 보고 PDC를 더합니다. 콜백 처리시간은 CPU/XRun 진단용이며 신호 경로 지연에 중복 합산하지 않습니다. / The Audio tab uses driver-reported I/O latency with a one-buffer fallback per unreported direction. The bottom `Latency` adds active-chain PDC; callback time remains diagnostic only.

### 샘플레이트 맞추기 체크리스트 / Sample Rate Matching Checklist

DirectPipe, OBS, Discord의 샘플레이트가 서로 다르면 **피치 변동, 끊김, 속도 변화**가 발생할 수 있습니다. 아래 3곳을 모두 동일하게 맞추세요 (권장: **48000Hz**).

Mismatched sample rates between DirectPipe, OBS, and Discord can cause **pitch shifts, crackling, or speed changes**. Match all 3 locations below (recommended: **48000Hz**).

| # | 확인 위치 / Where | 설정 경로 / Setting Path |
|---|---|---|
| 1 | **DirectPipe** | Audio 탭 → Sample Rate 드롭다운 / Audio tab → Sample Rate dropdown |
| 2 | **OBS** | 설정 → 오디오 → 샘플 레이트 (General) / Settings → Audio → Sample Rate (General) |
| 3 | **Discord** | 설정 → 음성 및 비디오 → 고급 → (Discord는 48kHz 고정, 별도 설정 없음) / Settings → Voice & Video → Advanced → (Discord fixed at 48kHz, no setting) |
| 4 | **OS 사운드 설정 / OS Sound Settings** | **Windows**: 설정 → 시스템 → 사운드 → 장치 속성 → 고급 → 기본 형식 / Settings → System → Sound → Device Properties → Advanced → Default Format |
| | | **macOS**: 시스템 설정 → 사운드 (또는 Audio MIDI Setup 앱) / System Settings → Sound (or Audio MIDI Setup app) |
| | | **Linux**: PipeWire/PulseAudio 설정 또는 `pavucontrol` / PipeWire/PulseAudio settings or `pavucontrol` |

> **DirectPipe Receiver SR 경고**: DirectPipe의 SR과 OBS의 SR이 다르면 Receiver 플러그인 GUI에 주황색 `"SR mismatch"` 경고가 표시됩니다. 이 경고가 보이면 위 체크리스트를 확인하세요. / If DirectPipe Receiver shows an orange `"SR mismatch"` warning, check the list above.

### 채널 모드 / Channel Mode

#### 하나의 아날로그 입력만 받기 / Capture one physical input

**Input capture**는 기본값 **Stereo pair (existing)**을 유지합니다. 한 입력만
받으려면 **Mono (single channel)**을 선택한 뒤 **Input Ch**에서 실제 장치의
`Analog 1`, `Analog 2` 등 원하는 채널을 고릅니다. 선택한 신호를 감쇠 없이
내부 L/R에 복제하여 효과 체인으로 보내며, 이후 효과가 만든 스테레오는 유지합니다.
기존 **Channel Mode**의 Mono/Stereo 설정은 바뀌지 않습니다.

**Input capture** defaults to **Stereo pair (existing)**. Select **Mono (single
channel)**, then choose the actual driver channel under **Input Ch**, such as
Analog 1 or Analog 2. That channel feeds internal L/R at unity before effects;
later stereo effects stay stereo. The existing **Channel Mode** setting is
independent and retains its saved value.

**헤드셋 마이크에서 오디오 인터페이스로 전환할 때**

1. **Audio → Input**에서 인터페이스를 선택하세요. 기본 입력 쌍 모드에서 1채널 마이크를 다채널 장치로 바꾸면 입력 1·2번을 요청합니다.
2. 마이크 한 개만 연결했다면 **Input capture → Mono (single channel)**을 선택하고 **Input Ch**에서 실제 단자를 고르세요. 물리 입력 2를 선택해도 입력 미터에서는 L에만 표시됩니다. 효과 체인에는 양쪽으로 전달됩니다.
3. macOS에서 미터가 움직이지 않으면 **시스템 설정 → 개인정보 보호 및 보안 → 마이크**에서 DirectPipe 접근 권한을 확인하세요.

**Switching from a headset microphone to an audio interface**

1. Select the interface under **Audio → Input**. In pair mode, switching from a single-input microphone to a multichannel device requests inputs 1 and 2.
2. For one mic, select **Input capture → Mono (single channel)**, then choose the physical socket under **Input Ch**. Even if you select input 2, the input meter shows the signal on L alone. Both channels receive it before effects.
3. On macOS, if the input meter stays silent, check DirectPipe under **System Settings → Privacy & Security → Microphone**.

예전 설정/백업에는 새 항목이 없어도 기존 입력 쌍과 Mono 혼합 방식으로 복원합니다.
모노 입력 선택을 끄면 해당 채널이 속한 완전한 스테레오 쌍으로 돌아갑니다.
짝이 없는 마지막 채널에서는 다른 채널을 고르거나 모노 입력을 유지하도록
안내하며, 변경 실패 시 이전 선택을 유지합니다. 실제 1채널 장치는 예외로 지원합니다.
/ Old settings/backups keep legacy capture when the new option is absent.
Disabling mono capture returns to its containing complete pair. An unpaired
last channel gives an error and keeps the old selection; genuine one-channel
devices retain their existing exception. Unsupported driver changes fail with
feedback. Physical-device behavior still requires verification on that device.

#### 입력 쌍의 처리 방식 / Processing an input pair

- **Stereo** (기본값 / default) — 두 입력을 각각 L과 R로 보냅니다. / Send the inputs to L and R separately.
- **Mono** — 이펙트 전단에서 두 입력의 평균을 내부 L/R에 복제합니다. 입력이 하나뿐인 장치는 그 신호를 그대로 복제합니다. / Before effects, feed the average of both inputs to internal L/R. A single-input device feeds its signal to both sides at unity.

> 채널 모드는 신호 처리 방식입니다. 저장한 인터페이스가 늦게 연결돼도 해당 장치의 입력 채널과 모노 설정을 유지합니다. 출력 장치를 다시 연결해도 선택한 마이크 채널은 유지됩니다. 모노 채널을 복원할 수 없다는 경고가 뜨면 **Input Ch**에서 연결한 단자를 확인하세요.
>
> Channel Mode controls signal processing. DirectPipe keeps the saved input channel and capture mode for an interface that connects later. Reconnecting a speaker also preserves the selected microphone channel. If a warning says the mono channel could not be restored, check the microphone socket under **Input Ch**.

Mono는 **효과 처리 전 입력**에 적용합니다. 모노 출력 플러그인은 다음 스테레오
단계와 최종 L/R에 같은 신호를 보내며, 이후 효과가 만든 스테레오는 유지합니다.
Stereo 모드에서 모노 입력 플러그인은 L을 받습니다. 먼저 L/R을 합치려면 Mono를
선택하세요. 이는 Analog 1과 2를 독립 소스로 분리하는 기능과는 다릅니다.
/ Mono applies **before effects**. A mono-output plug-in feeds both channels of
the next stereo stage or final output, while later stereo effects remain stereo.
In Stereo mode a mono-input plug-in receives L; select Mono to average L/R first.
The separate Input capture selector chooses one of those physical channels;
it does not create simultaneous independent processing chains.

---

## VST 플러그인 체인 / VST Plugin Chain

VST2·VST3 플러그인을 순서대로 연결합니다. macOS에서는 AU도 지원합니다. / The chain processes VST2 and VST3 plugins in order. macOS also supports Audio Units.

> **플러그인 파일 형식 / Plugin file formats**: Windows: `.dll` (VST2) / `.vst3`, macOS: `.vst` (VST2) / `.vst3` (Component), Linux: `.so` (VST2) / `.vst3`

| 동작 / Action | 방법 / How |
|---|---|
| **추가** / Add | "+ Add Plugin" 클릭 → 목록에서 선택 / Click "+ Add Plugin" → select from list |
| **제거** / Remove | 행의 X 또는 하단 Remove를 누릅니다. 확인 전에 순서가 바뀌어도 선택한 항목만 제거합니다. 이미 사라진 항목이면 아무것도 지우지 않습니다. / Click X on the row or Remove at the bottom. Confirmation follows the selected instance across reordering. If it is already gone, nothing is removed. |
| **순서 변경** / Reorder | 드래그 앤 드롭 / Drag and drop |
| **Bypass** | 플러그인 행의 Bypass 토글 클릭 / Click Bypass toggle on plugin row |
| **편집** / Edit | "Edit" 클릭 → 플러그인 네이티브 GUI 열기 / Click "Edit" → open plugin native GUI |

### 자동 저장 / Auto-Save

플러그인 파라미터(EQ, 컴프레서 설정 등)는 자동으로 저장/복원됩니다:
- 설정 변경 후 1초 뒤 자동 저장 / Auto-saves 1 second after change
- 프리셋 슬롯 전환 시 / On preset slot switch
- 앱 종료 시 / On app exit

Plugin parameters are auto-saved/restored on setting change (1-second debounce), preset slot switch, and app exit.

VST가 아직 loading 중이거나 일부 플러그인만 복원된 상태에서는 불완전한
chain으로 기존 plugin/slot 파일을 덮지 않습니다. 비플러그인 설정은 마지막
완전 chain과 병합하고, 앱 종료 시 완전 chain이 없으면 별도 recovery
sidecar에 저장해 다음 실행에서 복원합니다. Factory Reset은 이 sidecar도
삭제합니다.

While a VST chain is loading or only partially restored, DirectPipe does not
replace complete plugin/slot files with the incomplete chain. Non-plugin
settings are merged with the last complete chain; if none is available at
shutdown, an independent recovery sidecar restores those settings on the next
start. Factory Reset removes that sidecar too.

### 플러그인 체인 순서 가이드 / Plugin Chain Order Guide

플러그인 순서는 음질에 큰 영향을 줍니다. 일반적인 오디오 엔지니어링 권장 순서:

Plugin order significantly affects sound quality. General audio engineering recommended order:

```
마이크 입력 → [1. 게이트] → [2. 디에서] → [3. EQ] → [4. 컴프레서] → [5. 리미터] → 출력
Mic Input  → [1. Gate]  → [2. De-esser] → [3. EQ] → [4. Compressor] → [5. Limiter] → Output
```

| 순서 / Order | 플러그인 / Plugin | 역할 / Role | 왜 이 순서인가 / Why this order |
|---|---|---|---|
| **1** | **노이즈 게이트 / Noise Gate** | 일정 볼륨 이하의 소음 차단 (키보드, 팬 소리) / Blocks noise below threshold (keyboard, fan) | 다른 플러그인이 소음을 증폭하기 전에 먼저 차단 / Block noise before other plugins amplify it |
| **2** | **디에서 / De-esser** | 치찰음(ㅅ, ㅆ) 억제 / Reduces sibilance | EQ/컴프가 치찰음을 강조하기 전에 제거 / Remove before EQ/comp emphasize it |
| **3** | **EQ** | 주파수 밸런스 조정 (저음 컷, 중고음 부스트 등) / Frequency balance (low cut, mid-high boost, etc.) | 깨끗한 소스에서 EQ해야 자연스러움 / EQ on clean source sounds natural |
| **4** | **컴프레서 / Compressor** | 음량 편차 줄임 (큰 소리 억제, 작은 소리 부스트) / Reduces volume variation (tames loud, boosts quiet) | EQ로 정돈된 소리를 일정 볼륨으로 통일 / Unify EQ'd sound to consistent volume |
| **5** | **리미터 / Limiter** | 최대 볼륨 제한 (클리핑 방지) / Caps maximum volume (prevents clipping) | 마지막 안전장치 — 출력이 0dB를 넘지 않도록 / Final safety net — keeps output below 0dB |

**간단 버전 (3개만) / Simple setup (3 plugins):**
```
[노이즈 제거 / Noise Removal] → [EQ] → [컴프레서 / Compressor]
```

**방송용 풀 체인 / Broadcast full chain:**
```
[AI 노이즈 제거 / AI Noise Removal (RNNoise)] → [게이트 / Gate] → [디에서 / De-esser] → [EQ] → [컴프레서 / Compressor] → [리미터 / Limiter]
```

> **Tip**: 같은 종류를 여러 개 쓰면 세밀한 조정이 가능합니다 (예: EQ 2개 = 서지컬 EQ + 톤 셰이핑 EQ). 하지만 CPU 사용량이 늘어나므로 하단 상태 바의 CPU %를 확인하세요.
>
> **Tip**: Using multiple instances of the same type enables finer control (e.g., 2 EQs = surgical + tone shaping). Watch CPU % in the status bar.

> **체인 순서 변경**: 플러그인을 **드래그 앤 드롭**으로 순서를 바꿀 수 있습니다. Ctrl+Shift+0 (마스터 Bypass)으로 체인 전체 ON/OFF를 비교하면서 순서를 조정하세요. / Reorder plugins by **drag and drop**. Use Ctrl+Shift+0 (master bypass) to A/B compare the entire chain while adjusting order.

### VST 스캐너 / Plugin Scanner

- **+ Add Directory**와 **- Remove**로 편집한 검색 폴더는 재시작 후에도 유지됩니다. 연결이 끊긴 폴더의 기존 항목은 `offline`으로 집계합니다. 읽을 수 있는 폴더에서 삭제된 플러그인이나 검색 대상에서 직접 제외한 폴더의 항목은 다음 검사 때 목록에서 빠집니다. / Added and removed folders persist across restarts. The scanner retains entries from unavailable folders and counts them as `offline`. It removes entries for deleted plugins in readable folders and folders you explicitly removed.
- **Scan for Plugins**는 새 파일과 변경된 파일을 검사합니다. 충돌 없이 실패한 파일도 다시 시도합니다. `probed`는 직접 검사한 수, `reused`는 이전 결과를 사용한 수입니다. 구버전 캐시는 첫 스캔에서 갱신합니다. / Check new and changed files and retry files that failed without crashing. The summary counts files probed and results reused. The first scan refreshes older caches.
- **Cancel Scan**으로 검사를 취소하면 마지막 완료 목록을 유지합니다. 전체 검사 중에는 완료된 검사 수와 전체 대상 수를 표시합니다. / Cancel to keep the last completed list. A full scan shows how many checks are complete and how many are planned.
- **Clear Cache & Rescan**은 플러그인 모듈을 전부 다시 검사합니다. 전체 검사 대상이 32개 이상이면 스캐너 두 개가 나누어 검사합니다. 한 모듈에서 충돌하면 해당 스캐너만 그 모듈을 건너뛰고 다시 시작합니다. 모든 검사가 끝나면 기존 목록을 교체합니다. / Probes all modules again. Full scans use two scanner processes for 32 or more candidate modules. If a module crashes, its scanner restarts and skips that module. The previous library is replaced after all workers finish.
- **Skipped files**에서 경로를 선택하면 해당 파일만 다시 검사합니다. 업데이트하거나 누락된 의존성을 설치한 뒤 사용할 수 있습니다. / Select a path to retry just that module after updating it or installing a missing dependency.
- 프리셋은 저장된 경로의 플러그인을 우선합니다. 옮겼다면 새 폴더를 스캔한 뒤 프리셋을 다시 불러오세요. 원래 플러그인을 찾을 수 없고 저장된 포맷·클래스 ID에 맞는 다른 설치본이 여러 개면 현재 체인을 유지합니다. / Presets prefer the plugin at its saved location. If you move it, scan the new folder and reload the preset. If the original is unavailable and multiple installed copies match the saved format and class ID, the current chain stays active.
- 클래스 ID가 없는 구형 프리셋은 원래 경로가 필요합니다. 스캔 목록에 없으면 해당 파일만 확인합니다. 일치하는 플러그인이 하나일 때만 복원하며 다른 폴더의 동명 플러그인으로 대체하지 않습니다. / Older presets without a class ID require the original path. If a path-only entry is missing from the scan list, DirectPipe checks just that file and restores a single matching plugin. It never substitutes a same-named copy from another folder.
- 검색 결과는 **Add Plugin → Scanned Plugins**에서 제조사별로 선택할 수 있습니다. / Open **Add Plugin → Scanned Plugins** to add a discovered plugin by vendor.
- **검색/정렬**: 이름·벤더·포맷으로 실시간 필터링 및 컬럼 정렬 / **Search/sort**: real-time filter and column sort by name, vendor, format
- 스캔 로그 / Scan log:
  - Windows: `%AppData%/DirectPipe/scanner-log.txt`
  - macOS: `~/Library/Application Support/DirectPipe/scanner-log.txt`
  - Linux: `~/.config/DirectPipe/scanner-log.txt`

스캐너가 검사 중이던 플러그인을 식별할 수 없거나 재시도 한도에 도달하면 기존 목록을 유지합니다. / If the scanner cannot identify the plugin it was probing or reaches its retry limit, the last completed library stays available.

---

## 퀵 프리셋 슬롯 (A~E) / Quick Preset Slots

**Load Preset**으로 연 파일은 이 PC의 슬롯에 연결되지 않습니다. 파일에 저장된 슬롯 번호도 무시합니다. 기존 슬롯에 넣으려면 원하는 슬롯의 Import를 사용하세요. 빈 체인의 자동 저장은 기존 슬롯을 지우지 않습니다. 슬롯을 비울 때는 슬롯 메뉴에서 직접 삭제하세요.

**Load Preset** opens a file without selecting a local slot, even when the file contains a slot number. Use Import on a specific slot to replace it. Autosaving an empty chain preserves an occupied slot. Use the slot menu to delete it explicitly.

5개의 VST 체인 구성을 저장하고 전환할 수 있습니다. / Save and switch between five VST chain configurations.

- **슬롯 클릭** → 비어있으면 현재 체인 저장, 차있으면 해당 슬롯 로드 / **Click slot** → saves current chain if empty, loads slot if occupied
- **같은 플러그인** → 기존 인스턴스의 상태를 복원하며 재생성은 생략. 복원 중 무음 구간은 생길 수 있음 / **Same plugins** → restore existing instances without reconstruction; state restore can still create a silence interval
- **다른 플러그인** → 백그라운드 **비동기 로딩** 중 기존 처리를 유지하고 준비 후 교체. 실제 교체 시간은 플러그인·시스템에 따라 다름 / **Different plugins** → Keep-Old-Until-Ready retains the old chain during background loading; commit duration depends on the plugins and system
- **Settings → 로그 / Log**의 `[PRESET]` 항목은 상태 복원이나 체인 교체 중 그래프가 무음으로 출력한 프레임 수와 그 시간을 표시합니다. / The `[PRESET]` log reports frames silenced by the graph during a state restore or chain change, with their duration.
- **활성 슬롯**: 보라색 / Active slot: purple — **사용 중**: 밝은색 / In use: bright — **빈 슬롯**: 어두운색 / Empty slot: dark
- **Save Preset / Load Preset** → `.dppreset` 파일로 내보내기/불러오기 / Export/import as `.dppreset` file
- **슬롯 우클릭 → 이름 변경** — "Rename" 메뉴로 슬롯에 이름 부여 (예: "게임", "토크"). 버튼에 `A|게임` 형식으로 표시. 최대 8자, 초과 시 ".." 생략. Clear로 이름 제거 — Right-click slot → "Rename" to set a custom name (e.g., "Game", "Talk"). Displayed as `A|Game` on the button. Max 8 chars, truncated with "..". Clear to remove name
- **슬롯 우클릭 → 복제** — "Copy A → B/C/D/E" 메뉴로 슬롯 간 플러그인 체인 복제 (활성 슬롯은 라이브 상태 캡처 후 복제, 이름도 함께 복사) — Right-click slot → "Copy" submenu to duplicate chain to another slot (active slot captures live state before copy, name is also copied)
- **슬롯 우클릭 → 삭제** — "Delete" 메뉴로 슬롯 데이터 삭제. 활성 슬롯 삭제 시 로드된 체인도 자동 클리어. 이름도 초기화 — Right-click slot → "Delete" to clear slot data and name. Deleting the active slot also clears the loaded chain
- **슬롯 우클릭 → 내보내기** — "Export" 메뉴로 개별 슬롯을 `.dppreset` 파일로 저장. 다른 사람에게 프리셋 전달 가능 — Right-click slot → "Export" to save individual slot as `.dppreset` file. Share presets with others
- **슬롯 우클릭 → 가져오기** — "Import" 메뉴로 `.dppreset` 파일을 선택한 슬롯에 로드. 빈 슬롯에서도 사용 가능 — Right-click slot → "Import" to load a `.dppreset` file into the selected slot. Works on empty slots too

슬롯은 **체인 데이터 + 이름**을 저장합니다 (플러그인, 순서, Bypass, 파라미터, 슬롯 이름). 오디오/출력 설정은 영향 없음.

Slots store **chain data + name** (plugins, order, bypass, parameters, slot name). Audio/output settings are not affected.

**활용 예시 / Example setup:**
- **A|게임**: 노이즈 제거만 — Noise removal only
- **B|노래방**: 리버브 + 컴프레서 — Reverb + compressor
- **C|회의**: 노이즈 제거 + EQ — Noise removal + EQ
- **D|방송**: 풀 체인 (게이트 + 디에서 + EQ + 컴프) — Full chain (gate + de-esser + EQ + comp)

---

## Auto 모드 (내장 프로세서) / Auto Mode (Built-in Processors)

VST 플러그인 없이 마이크 처리를 제공하는 내장 프로세서 4종 중 Auto는 기존 3종을 구성합니다. NoiseRemover (DSP)는 수동 추가 전용입니다. / Four built-in processors are available; AUTO configures Filter, LiveTrack RNNoise V1 and Auto Gain. NoiseRemover (DSP) is added manually.

Auto chain order: Filter -> Noise Removal -> Auto Gain -> Post Limiter -> Global Safety Guard -> Safety Volume -> Output.

### [Auto] 버튼 / Auto Button

입력 게인 슬라이더 옆의 **[Auto]** 버튼은 A-E와 별도인 **특수 프리셋 슬롯**(인덱스 5)입니다. / The **[Auto]** button next to input gain is a **special preset slot** (index 5), separate from A-E.

- **첫 클릭**: Filter + Noise Removal + Auto Gain(내부 Post Limiter 포함) 기본 체인 생성 / First click: creates default chain with Auto Gain (including internal post limiter)
- **이후 클릭**: 마지막 저장된 Auto 슬롯 상태 로드 / Subsequent: loads saved Auto preset
- **우클릭 → Reset to Defaults**: 기본 3개 프로세서로 초기화 / Right-click to reset
- **활성 시 녹색** 표시, A-E 슬롯은 비선택 상태로 전환 / Green when active, A-E deselected
- Next/Previous 프리셋 순환에서 **제외** (A→B→C→D→E→A만 순환) / Excluded from preset cycling

### 내장 프로세서 / Built-in Processors

일반 VST 플러그인과 동일하게 체인에 추가/제거/바이패스/순서 변경 가능. "Add Plugin" → Built-in 메뉴에서 개별 추가도 가능. / Work like regular VST plugins. Also addable individually via "Add Plugin" → Built-in submenu.

| 프로세서 | 기능 | 기본 설정 |
|---------|------|----------|
| **Filter** | HPF (하이패스) + LPF (로우패스) | HPF ON 60Hz, LPF OFF |
| **Noise Removal** | LiveTrack RNNoise V1 노이즈 제거 + VAD 게이팅 | Standard (VAD 0.70), Hold 300ms |
| **NoiseRemover (DSP)** | 수동 추가, 자동 추적 또는 직접 학습 / Add manually, then choose Auto or Learn | Auto, Reduction 12 dB |
| **Auto Gain** | LUFS 기반 자동 볼륨 레벨러 + 고정 Post Limiter | Target -15 LUFS, Max Gain 22 dB, Limiter Ceiling -1.0 dBTP |

### DPWIM 설치·업데이트 (Windows 전용)

**+ Add Plugin → Install DPWIM / Check for Updates...**를 선택하세요. 4.5.2의 메뉴 이름은 **Install DPWIM...**입니다. [공식 최신 릴리스](https://github.com/LiveTrack-X/DPWIM/releases/latest)의 Windows x64 VST3를 설치하거나 업데이트합니다. **Open Plugin List**에서 새 설치 폴더를 검사한 뒤 원하는 위치에 추가하세요. 기존 체인과 Auto 구성은 그대로 유지됩니다. 새 버전으로 교체한 뒤 프리셋을 저장하세요. [설치 위치와 버전별 조절 범위](DPWIM_WINDOWS_SETUP.md).

Choose **+ Add Plugin → Install DPWIM / Check for Updates...** (**Install DPWIM...** in 4.5.2) to install or update the separate Windows x64 VST3 from the latest published release. Select **Open Plugin List** to scan its folder. Installation leaves Auto and the active chain unchanged. To switch versions, replace the old instance and save the preset.

### Noise Removal 강도 프리셋 / Strength Presets

| 프리셋 | VAD 임계값 | 특징 |
|--------|-----------|------|
| 약 (Light) | 0.50 | 최소 게이팅. 잔여 노이즈 약간 남지만 음성 손실 최소 |
| **중 (Standard)** | **0.70** | **기본값**. 대부분의 환경에 적합 |
| 강 (Aggressive) | 0.90 | 강한 게이팅. 매우 깨끗하지만 작은 소리 잘릴 수 있음 |

고급 설정에서 VAD Threshold를 직접 조절 가능. / Advanced: adjust VAD threshold directly.

### Auto Gain 설정 / Auto Gain Settings

- **Target LUFS**: 목표 라우드니스 (-24 ~ -6 LUFS, 기본 -15)
- **Freeze Level**: 이 레벨 이하의 블록은 게인 유지 (현재 게인을 그대로 유지, 숨소리/키보드 증폭 방지, 기본 -45 dBFS)
- **Low/High Correct**: hold↔full correction 블렌드 비율 (기본 50%/90%). 0=현재 게인 유지, 1=완전 보정
- **Max Gain**: 최대 증폭 한도 (기본 22 dB)
- **Limiter Ceiling**: Post limiter ceiling (고급에서 노출되는 유일한 limiter 항목, -2.0~0.0 dBTP, 기본 -1.0)
- **고정 내부값 / Fixed internal**: post limiter lookahead 1ms, release 50ms (UI 미노출)

> **Noise Removal (LiveTrack RNNoise V1)**은 8–192 kHz 입력을 지원합니다. 48 kHz에서는 그대로 처리하고 다른 샘플레이트에서는 48 kHz로 변환해 처리한 뒤 원래 샘플레이트로 되돌립니다.
> **Noise Removal (LiveTrack RNNoise V1)** accepts 8–192 kHz input. It runs natively at 48 kHz and converts other rates to 48 kHz and back.

### 내장 프로세서 상세 가이드 / Built-in Processor Details

플러그인 체인에서 각 내장 프로세서를 클릭하면 편집 패널이 열립니다. / Click any built-in processor in the chain to open its edit panel.

#### Filter (하이패스 + 로우패스 필터 / HPF + LPF)

- **HPF (High-Pass Filter)**: 저음역 잡음 제거 (에어컨 소음, 저주파 험 등). 기본값 60Hz ON / Removes low-frequency noise. Default: 60Hz ON
  - 프리셋 / Presets: Off, 40Hz, 60Hz, 80Hz, 100Hz, 120Hz, Custom
  - Custom 선택 시 슬라이더로 20-500Hz 범위 조절 / Custom: slider for 20-500Hz range
- **LPF (Low-Pass Filter)**: 고음역 잡음 제거 (치찰음, 고주파 잡음 등). 기본값 16kHz OFF / Removes high-frequency noise. Default: 16kHz OFF
  - 프리셋 / Presets: Off, 8kHz, 12kHz, 16kHz, 20kHz, Custom
  - 대부분 OFF 또는 16kHz 권장. 음성 위주라면 12kHz도 적합 / OFF or 16kHz recommended. 12kHz fine for voice-only

#### Noise Removal (LiveTrack RNNoise V1)

4.5.7부터 **+ Add Plugin → Built-in → Noise Removal (LiveTrack RNNoise V1)** 또는 **Auto**에서 사용합니다. 예전에 저장한 내장 Noise Removal도 V1으로 열립니다. 플러그인 설치나 재검색은 필요 없습니다. 기존 강도, 사용자 지정 VAD 임계값과 우회 상태가 유지됩니다. 목소리나 끝음이 잘리면 먼저 Light로 바꿔서 확인하세요. **Credits**에서 모델 출처와 라이선스를 볼 수 있습니다.

Use **+ Add Plugin → Built-in → Noise Removal (LiveTrack RNNoise V1)** or **Auto** in 4.5.7. Existing built-in slots also use V1 without installing or scanning a VST. Strength, custom VAD threshold and bypass settings carry over. Try Light if soft words or endings drop out. **Credits** shows model and license information. External plug-ins and the separate **NoiseRemover (DSP)** are unchanged.

- **Strength (강도)**: 3단계 프리셋 / 3 presets
  - **Light (가벼움)**: VAD 0.50. 약한 배경 소음 제거. 음성 왜곡 최소 / Mild noise. Minimal voice distortion
  - **Standard (표준)**: VAD 0.70. 일반적인 사용에 권장 (**기본값**) / Typical use (**default**)
  - **Aggressive (강력)**: VAD 0.90. 시끄러운 환경. 작은 목소리가 잘릴 수 있음 / Noisy environments. May clip quiet speech
- **샘플레이트 / Sample rate**: 8-192 kHz 지원. 48 kHz는 직접 처리하고, 다른 주파수는 내부 리샘플링을 사용합니다. 변환 지연은 전체 Latency에 반영됩니다 / 48 kHz runs natively. Reported latency at other supported rates includes internal conversion.
- **동작 상태 / Status**: 체인과 편집창에서 `Active: LiveTrack RNNoise V1 | native 48 kHz`, `Active: LiveTrack RNNoise V1 | 44.1 -> 48 -> 44.1 kHz` 또는 비활성 이유를 표시합니다. 오디오 설정 변경 시 갱신됩니다 / The chain and editor show native/converted activity or the inactive reason and refresh after audio changes.
- **입출력 L/R 미터 / Input/output L/R meters**: 기존 양쪽 미터 영역에서 L/R을 따로 표시합니다. 입력은 Mono 혼합·복제 전의 선택된 캡처 채널에 게인·입력 뮤트를 반영한 값, 출력은 최종 보호 후 / 목적지별 볼륨·뮤트 전의 처리 신호입니다. 입력이 한쪽뿐이면 다른 입력 막대는 0이며, Mono 출력의 두 막대는 같을 수 있습니다 / Input shows selected capture channels before Mono mixing/duplication, with gain/mute applied; output is post final protection, pre destination volume/mute. Only the Mono output copies may display equal channels.

#### NoiseRemover (DSP) — 4.5.6

**Add Plugin → Built-in → NoiseRemover (DSP)**에서 추가하세요. 처음에는 간단한 화면으로 열립니다.
기존 프리셋은 저장한 모드를 유지합니다. 이 플러그인의 Auto와 기존 AUTO 프리셋은 별개입니다.

- **Auto**는 새로 추가할 때의 기본값입니다. 배경 소음 변화를 자동으로 추적합니다.
- **Learn**은 선풍기처럼 일정한 소음에 적합합니다. 배경음만 들릴 때 **Start Learning**을 누르고, 말하지 않은 채 원하는 만큼 기다렸다가 **Finish Learning**을 누르세요. 시간제한은 없습니다. **Waiting for audio**가 보이면 입력 장치와 바이패스를 확인하세요. 이미 수집한 소리가 있으면 기다리지 않고 종료해 바로 저장할 수 있습니다.
- **Relearn**으로 다시 학습할 수 있습니다. 완료 전에 Auto로 전환하거나 창을 닫으면 이전 결과가 유지됩니다. 입력이 없거나 너무 짧아 분석하지 못해도 기존 결과는 바뀌지 않습니다.
- **Advanced**에서 감쇠량, 민감도, 자동 추적 속도, 음성과 순간음 보호, 주파수 범위를 조절합니다. **Simple**로 접어도 설정과 진행 중인 학습은 유지됩니다.
- **Hold: Noise Only** 위에서 마우스 왼쪽 버튼을 누르고 있는 동안 제거된 소리가 방송과 녹음을 포함한 출력으로 전달됩니다. 방송 전에 확인하세요. 버튼을 놓으면 원래 출력으로 돌아갑니다. Enter와 오른쪽 클릭으로는 전환되지 않습니다.

Add the processor manually. New instances open in **Auto**. Existing presets
retain their mode. For steady noise, select **Learn → Start Learning**, keep
quiet, then choose **Finish Learning** whenever ready. Closing the window or
switching to Auto before Finish preserves the last completed result.
**Waiting for audio** means no new samples are arriving. Check input and
bypass, or finish now to save a usable result from the audio captured so far.

Open **Advanced** to tune suppression, protection and frequency limits. Test
**Noise Only** off air. Hold the left mouse button to send the removed audio to
all outputs, including live feeds. Release to return to normal audio. Enter
and right-click leave the audio unchanged.
Select **Simple** to collapse the controls without changing the sound.

48 kHz에서 DSP 지연은 256샘플(5.333 ms)입니다. 장치 지연은 별도입니다. / DSP delay
at 48 kHz is 256 samples (5.333 ms), plus device latency. See the
[DSP guide](DSP_NOISE_REMOVAL.md) for settings, graphs and limits.

#### Auto Gain (자동 게인 / LUFS AGC)

LUFS 기반 자동 볼륨 조절. 작은 목소리를 올리고 큰 소리를 줄여 일정한 출력 레벨을 유지합니다. / LUFS-based automatic volume leveling.

| 파라미터 / Parameter | 기본값 / Default | 범위 / Range | 설명 / Description |
|---|---|---|---|
| **Target LUFS** | -15.0 | -24 ~ -6 | 목표 라우드니스. 방송용 -14~-16 권장 / Target loudness. -14~-16 for streaming |
| **Freeze Level** | -45 dBFS | — | 이 레벨 이하 입력 시 현재 게인을 유지 (무음 증폭 방지) / Holds current gain below this level (prevents silence amplification) |
| **Low Correct** | 0.50 | 0.0 ~ 1.0 | 부스트 블렌드: 0=현재 게인 유지, 1=완전 보정 / Boost blend: 0=hold current gain, 1=full correction |
| **High Correct** | 0.90 | 0.0 ~ 1.0 | 컷 블렌드: 0=현재 게인 유지, 1=완전 보정 / Cut blend: 0=hold current gain, 1=full correction |
| **Max Gain** | 22 dB | — | 최대 부스트 한계. 과도한 증폭 방지 / Maximum boost limit |

**권장 설정 / Recommended Settings:**
- 일반 방송 / General streaming: Target -15, Low 0.50, High 0.90, Max Gain 22 dB
- 조용한 환경 / Quiet room: Target -14, Low 0.60, High 0.80, Max Gain 18 dB
- 게임 + 음성 / Gaming + voice: Target -16, Low 0.40, High 0.80, Max Gain 22 dB

---

## Output 탭 / Output Tab

Output 탭은 3개 섹션으로 구성됩니다. / The Output tab has 3 sections.

### 세이프티 가드 / Safety Guard

세이프티 가드는 **Safety Volume 직전 전역 보호 stage** 로 적용되는 보호 장치입니다. (legacy API/action name: SafetyLimiter)
Safety Guard is a **global protection stage before Safety Volume/final output delivery**. (legacy API/action name: SafetyLimiter)

- 적용 경로 / Applied paths: OUT, MON, VST(IPC), REC (WAV)
- 동작 방식 / Behavior: zero-latency sample-peak guard + instant attack + smooth release + hard sample clamp
- 설정 항목 / Controls: Enabled, Ceiling(dB), Safety Volume On/Off, Safety Volume(dB)
- Headroom 기본값 / Default headroom: `-0.3 dB` (Safety Guard 바로 아래 UI)
- 권장값 / Recommended ceiling: `-1.0 dB ~ -0.3 dB` (스트리밍/OBS 헤드룸 확보 / safe streaming headroom)

> OBS 등에서 순간 피크가 튀는 환경에서는 세이프티 리미터를 켜고 ceiling을 여유 있게 두는 것을 권장합니다.  
> For transient-heavy chains (e.g., OBS/streaming), keep Safety Guard enabled with conservative ceiling headroom.

### 모니터 출력 / Monitor Output

자기 목소리를 헤드폰으로 실시간 확인하는 기능입니다. VST 이펙트가 적용된 소리를 들을 수 있습니다.

Monitor lets you hear your own processed voice through headphones in real-time.

- **Device** — 모니터링용 출력 장치 선택 (헤드폰) / Select headphone device
- **Volume** — 모니터 볼륨 0~100% / Monitor volume
- **Enable** — 모니터 켜기/끄기 / Toggle on/off
- **Status** — 상태 표시 / Status indicator:
  - 🟢 **Active** — 정상 동작 / Working
  - 🔴 **Error** — 장치 오류 / Device error
  - ⚫ **No device** — 장치 미선택 / Not configured

> 모니터는 메인 드라이버와 **독립된 별도 shared-mode 출력 장치**를 사용합니다. Windows에서는 WASAPI, macOS에서는 CoreAudio, Linux에서는 ALSA 장치를 사용합니다. ASIO 모드(Windows)에서도 정상 동작합니다.
>
> Monitor uses a **separate shared-mode output device**, independent from the main driver. On Windows it uses WASAPI; on macOS, CoreAudio; on Linux, ALSA. Works even with ASIO (Windows).
>
> 독점 모드(ASIO 또는 Windows Audio Exclusive Mode)에서 모니터 장치는 메인 출력과 **다른 장치**를 선택해야 합니다. 같은 장치 구성은 거부하며, 드라이버 또는 출력 변경으로 충돌이 생기면 DirectPipe가 모니터를 비활성화합니다. / With an exclusive main driver (ASIO or Windows Audio Exclusive Mode), select a **different device** for Monitor. The same-device configuration is rejected; if a driver or output change creates the conflict, DirectPipe disables Monitor.

> **⚠️ 모니터 지연(레이턴시) 안내**: 모니터 출력은 별도 오디오 장치를 경유하기 때문에 장치·드라이버·버퍼 설정에 따라 메인 출력과 다른 지연이 생깁니다. 하단 `Mon`은 메인 입력 장치 지연 + 활성 PDC + adaptive monitor queue 목표량 + 모니터 출력 장치 지연이며 메인 출력 장치 지연은 포함하지 않습니다. Output 탭의 보조 값은 이 중 monitor queue+output 구간만 표시합니다. Monitor가 열리지 않으면 허위 숫자 대신 `unavailable`을 표시합니다. adaptive PLL fractional playback으로 작은 독립 장치 clock drift를 흡수하고, 부분 underrun 후에는 다시 prime합니다. 기본 장치/버퍼 지연이 거슬린다면 다음을 권장합니다:
> - **ASIO 드라이버 사용 (Windows)** — 입력과 출력이 하나의 ASIO 디바이스에서 처리되어 별도 모니터 장치 없이 최소 지연으로 자기 목소리를 들을 수 있습니다
> - **하드웨어 다이렉트 모니터링** — 오디오 인터페이스 자체의 Direct Monitor 기능을 사용하면 DirectPipe의 소프트웨어 경로 지연을 피할 수 있습니다(하드웨어 변환 지연은 남을 수 있음)
>
> **⚠️ Monitor latency note**: The bottom `Mon` estimate is main input-device latency + active PDC + adaptive monitor queue target + monitor output-device latency; it does not include the unrelated main output-device latency. The Output tab's secondary value shows only the monitor queue+output leg, and unavailable Monitor state is not shown as a numeric estimate. DirectPipe uses adaptive PLL fractional playback for small independent-device clock drift, keeps the monitor callback below the main OUT callback priority, and re-primes after partial underruns. If monitoring latency is noticeable, consider:
> - **ASIO driver (Windows)** — Input and output share a single ASIO device, so you can hear yourself with minimal latency without a separate monitor device
> - **Hardware direct monitoring** — Use your audio interface's built-in Direct Monitor feature to avoid DirectPipe's software-path latency (hardware conversion latency may remain)

### VST Receiver (IPC) / VST 리시버

- **Enable VST Receiver Output** — IPC 출력 켜기/끄기 (공유 메모리로 DirectPipe Receiver에 오디오 전송) / Toggle IPC output on/off (sends audio to DirectPipe Receiver via shared memory)
- 기본값은 **꺼짐(OFF)**. DirectPipe Receiver를 사용하는 앱(예: OBS)이 있을 때만 켜면 됩니다 / Default is **OFF**. Only enable when an app (e.g., OBS) is using DirectPipe Receiver
- 메인 화면 **VST** 버튼, MIDI, Stream Deck, HTTP API, 사용자 정의 단축키로도 제어 가능 / Also controllable via main **VST** button, MIDI, Stream Deck, HTTP API, or user-defined hotkey
- **샘플레이트 불일치 경고**: DirectPipe의 SR과 호스트 앱(OBS 등)의 SR이 다르면 Receiver 플러그인 GUI에 경고 메시지가 표시됩니다. SR이 다르면 피치/속도가 변합니다. 호스트 앱의 샘플레이트를 DirectPipe Audio 탭과 동일하게 맞춰주세요.
- **SR mismatch warning**: If DirectPipe SR differs from the host app (e.g., OBS) SR, a warning is shown in the Receiver plugin GUI. Mismatched SR causes pitch/speed artifacts. Match the host app's audio sample rate to the DirectPipe Audio tab setting.

### 녹음 / Recording

오디오 장치가 준비되었을 때만 녹음을 시작합니다. 첫 프레임 전에는 **Waiting**이 표시됩니다. 한 프레임도 받지 못하고 중지하면 경고하고 **Play**는 이전 녹음을 가리킵니다. 무음도 프레임이 들어왔다면 정상 녹음입니다.

REC requires a ready stream. **Waiting** appears until the first frame arrives. Stopping with zero frames shows a warning and keeps the previous playable take. Recorded silence counts as audio.

최종 처리된 오디오(VST 체인, Safety Guard, Safety Volume 이후)를 WAV 파일로 녹음합니다. / Record final processed audio after VST chain, Safety Guard, and Safety Volume to WAV.

| 기능 / Feature | 설명 / Description |
|---|---|
| **REC / STOP** | 녹음 시작/중지 / Start/stop recording |
| **경과 시간 / Elapsed** | mm:ss 형식으로 표시 / Displayed in mm:ss format |
| **Play** | 현재 선택한 폴더의 최근 녹음을 기본 플레이어로 재생 / Open the most recent recording from the selected folder in the default player |
| **Open Folder** | 녹음 폴더를 파일 관리자에서 열기 / Open recording folder in file manager |
| **... (폴더 변경 / Change folder)** | 녹음 폴더 변경 (자동 저장) / Change recording folder (auto-saved) |

- **기본 폴더 / Default folder**: `Documents/DirectPipe Recordings`
- **파일명 / Filename**: `DirectPipe_YYYYMMDD_HHMMSS.wav` (같은 초에 다시 시작하면 충돌 방지 suffix 추가 / a collision-avoiding suffix is added for restarts in the same second)
- 앱 시작이나 폴더 변경 시 선택한 폴더에서 수정 시각이 가장 최근인 `DirectPipe_*.wav`를 Play 대상으로 선택합니다. 이전 폴더의 완료 알림은 무시합니다. 새 폴더 설정을 저장할 수 없으면 이전 폴더를 유지하고 경고를 표시합니다. / On startup or folder change, Play selects the most recently modified `DirectPipe_*.wav` in that folder. It ignores completion notifications from other folders. If DirectPipe cannot save a folder change, it keeps the previous folder and shows a warning.
- **외부 제어 / External control**: Stream Deck (경과 시간 표시 / elapsed time display), HTTP API (`/api/recording/toggle`), WebSocket (`recording_toggle`)
- **WAV error**가 표시되면 저장 오류로 녹음이 중지된 것입니다. 경고에 나온 경로의 부분 파일을 확인하고 남은 공간과 폴더 쓰기 권한을 확인하세요. 파일 끝이나 헤더가 온전하지 않을 수 있습니다. / **WAV error** means that recording stopped after a storage failure. Check the partial file at the reported path, free space and folder permissions. The end of the audio or its header may be incomplete.
- 녹음 큐가 가득 차거나 녹음기에 즉시 접근할 수 없으면 오디오 처리는 계속되고 해당 블록은 WAV에서 누락될 수 있습니다. / Audio processing continues if the recording queue is full or the recorder is busy. The affected block may be missing from the WAV.

---

## IPC 출력 & DirectPipe Receiver / IPC Output & DirectPipe Receiver

### OBS에서 Receiver VST2 사용하기 / Using Receiver VST2 in OBS

OBS에서는 DirectPipe Receiver (VST2)를 사용하면 **가상 케이블 없이** DirectPipe 오디오를 직접 받을 수 있습니다.

> **중요**: DirectPipe Receiver는 **입력 버스가 없는 출력 전용 플러그인**입니다. OBS 필터 체인에서 Receiver 앞에 있는 오디오 소스나 다른 필터의 오디오는 **모두 무시됩니다**. Receiver는 DirectPipe에서 IPC(공유 메모리)로 전송된 오디오만 출력합니다. 따라서 OBS의 마이크 입력이나 다른 오디오 필터는 Receiver에 영향을 주지 않습니다 — DirectPipe에서 VST 체인을 거쳐 처리된 최종 오디오만 받게 됩니다.
>
> **Important**: DirectPipe Receiver is an **output-only plugin with no input bus**. Any audio from the OBS audio source or filters before the Receiver in the filter chain is **completely ignored**. The Receiver only outputs audio sent from DirectPipe via IPC (shared memory). This means OBS microphone input or other audio filters have no effect on the Receiver — you only get the final processed audio from DirectPipe's VST chain.

설치 및 설정 방법은 위의 [Receiver VST2 설치 및 OBS 설정 상세 가이드](#receiver-vst2-설치-및-obs-설정-상세-가이드--receiver-vst2-installation--obs-setup) 참조.

For installation and setup, see the [detailed Receiver VST2 guide](#receiver-vst2-설치-및-obs-설정-상세-가이드--receiver-vst2-installation--obs-setup) above.

### IPC 켜기/끄기 (5가지 방법) / Toggle IPC (5 ways)

1. 메인 화면 하단 **VST** 버튼 / **VST** button at the bottom of main screen
2. Output 탭 → **Enable VST Receiver Output** 체크 / Output tab → **Enable VST Receiver Output** checkbox
3. 사용자 정의 단축키 (Controls > Hotkeys에서 IPC Toggle 액션에 단축키 할당) / User-defined hotkey (assign a key combo to IPC Toggle action in Controls > Hotkeys)
4. Stream Deck **IPC Toggle** 버튼 / Stream Deck **IPC Toggle** button
5. HTTP API: `curl http://localhost:8766/api/ipc/toggle`

### Receiver 버퍼 크기 설정 / Receiver Buffer Size

Receiver 플러그인 GUI에서 Buffer 드롭다운으로 선택합니다. / Select in Receiver plugin GUI.

| 프리셋 / Preset | 보고 버퍼 지연 @48kHz / Reported buffering @48kHz | 권장 / Recommended |
|---|---|---|
| **Ultra Low** | ~5ms | 최소 지연 (끊김 가능성) / Minimum latency (may crackle) |
| **Low** | ~10ms | 대부분의 상황 / Most situations |
| **Medium** (기본 / default) | ~21ms | 안정적 / Stable |
| **High** | ~42ms | CPU 부하 높을 때 / High CPU load |
| **Safe** | ~85ms | 끊김 자주 발생 시 / Frequent crackling |

> DirectPipe와 OBS의 **샘플레이트를 동일하게** 맞추세요 (예: 둘 다 48000Hz).
> Match the **sample rates** of DirectPipe and OBS (e.g., both 48000Hz).

자동 리샘플링은 없으며 이 값은 전체 경로의 실측 지연이 아닙니다. / There is no automatic resampling; these values are not measured end-to-end latency.

---

## 시스템 트레이 / 메뉴 바 / System Tray / Menu Bar

DirectPipe는 시스템 트레이(Windows/Linux) 또는 메뉴 바(macOS)에 상주합니다. X 버튼은 종료가 아닌 **트레이/메뉴 바 최소화**입니다.

DirectPipe is a tray-resident app (Windows/Linux: system tray, macOS: menu bar). The X button **minimizes to tray/menu bar**, not quit.

패닉 뮤트가 활성화되면 트레이/메뉴 바 아이콘에 빨간 사선 표시가 추가되어, 메인 창이 숨겨져 있어도 전체 출력 차단 상태를 바로 확인할 수 있습니다.

When Panic Mute is active, the tray/menu bar icon shows a red slash overlay so the emergency muted state remains visible while the main window is hidden.

The tray/menu bar right-click menu includes **Panic Mute** directly under **Show Window**. The item is checked while Panic Mute is active and toggles the same restore-safe Panic Mute path as the main window button.

| 동작 / Action | 방법 / How |
|---|---|
| **창 복원** / Restore | 트레이/메뉴 바 아이콘 클릭 / Click tray/menu bar icon (Windows: double-click) |
| **메뉴** / Menu | 아이콘 우클릭 → Show / Panic Mute / Auto Start / Quit / Right-click icon (macOS: click) |
| **완전 종료** / Quit | 메뉴 → "Quit DirectPipe" / Menu → "Quit DirectPipe" |

**트레이 아이콘 고정하기 / Pin tray icon:**

- **Windows 11**: 설정 → 개인 설정 → 작업 표시줄 → 기타 시스템 트레이 아이콘 → DirectPipe **켬** / Settings → Personalization → Taskbar → Other system tray icons → DirectPipe **On**
- **macOS**: 메뉴 바에 자동 표시 / Automatically shown in menu bar
- **Linux**: 데스크탑 환경에 따라 다름 (GNOME은 AppIndicator 확장 필요) / Depends on desktop environment (GNOME needs AppIndicator extension)

### 자동 시작 / Auto Start

트레이 메뉴 또는 Settings 탭에서 설정. 시스템 시작 시 트레이/메뉴 바에서 자동 실행됩니다. / Toggle via tray menu or Settings tab. Auto-starts in tray/menu bar on system startup.

- **Windows**: 레지스트리 (`HKCU\...\Run`)를 통한 시작 프로그램 등록. 실행 파일 경로는 공백이 있는 설치 경로에서도 동작하도록 따옴표로 저장됩니다. / Registry-based startup entry. The executable path is quoted so startup works from install paths with spaces.
- **macOS**: Launch Agent를 통한 로그인 항목 / Login item via Launch Agent
- **Linux**: `~/.config/autostart/` XDG 자동 시작 / XDG autostart entry

### 포터블 모드 / Portable Mode

DirectPipe 실행 파일 옆에 빈 `portable.flag` 파일을 만들면 포터블 모드가 활성화됩니다. 설정이 시스템 기본 경로 대신 실행 파일 옆 `./config/` 폴더에 저장되어 USB 메모리 등에서 휴대 사용이 가능합니다.

Place an empty `portable.flag` file next to the DirectPipe executable to activate portable mode. Config is stored in `./config/` next to the executable instead of the system default location, making it suitable for USB drives.

> **기본 설정 경로 / Default config paths**: Windows: `%AppData%/DirectPipe/`, macOS: `~/Library/Application Support/DirectPipe/`, Linux: `~/.config/DirectPipe/`

**설정 방법 / Setup:**

1. [`portable.flag` 다운로드](../tools/portable.flag)하여 DirectPipe 실행 파일이 있는 폴더에 넣습니다 / [Download `portable.flag`](../tools/portable.flag) and place it next to the DirectPipe executable

   또는 직접 빈 파일을 만들어도 됩니다 (내용 없어도 됨) / Or create an empty file manually (contents don't matter):
   ```bash
   # Windows
   echo. > portable.flag
   # macOS / Linux
   touch portable.flag
   ```

2. DirectPipe를 실행하면 자동으로 `./config/` 폴더가 생성됩니다 / Launch DirectPipe and the `./config/` folder is created automatically

3. 상태 바 좌측 하단에 보라색 **"Portable"** 표시가 나타나면 정상 / A purple **"Portable"** indicator appears in the bottom status bar

**폴더 구조 / Folder Structure:**
```
DirectPipe/
├── DirectPipe(.exe/.app)     ← 실행 파일 / executable
├── portable.flag              ← 이 파일이 포터블 모드를 활성화 / activates portable mode
└── config/                    ← 자동 생성 / auto-created
    ├── settings.dppreset      ← 오디오/출력 설정 / audio & output settings
    ├── directpipe-controls.json  ← 핫키/MIDI/서버 설정 / hotkey, MIDI, server config
    ├── plugin-cache.xml       ← 플러그인 스캔 캐시 / plugin scan cache
    ├── plugin-folders.xml     ← 검색 폴더 추가·제외 설정 / scan folder overrides (4.5.4)
    ├── scanner-log.txt        ← 스캐너 로그 / scanner log
    └── Slots/                 ← 프리셋 슬롯 A-E + Auto / preset slots A-E + Auto
        ├── slot_A.dppreset
        ├── slot_B.dppreset
        ├── ...
        ├── slot_E.dppreset
        └── slot_Auto.dppreset
```

**포터블 모드에 포함되지 않는 항목 / Not included in portable mode:**

| 항목 / Item | 경로 / Path | 비고 / Note |
|---|---|---|
| 녹음 파일 / Recording files | `Documents/DirectPipe Recordings/` | 별도 관리 / Managed separately |

> **참고 / Note:** 포터블 모드를 해제하려면 `portable.flag` 파일을 삭제하면 됩니다. 기존 `./config/` 폴더는 그대로 남지만, 앱은 시스템 기본 경로의 설정을 사용합니다. / To disable portable mode, simply delete the `portable.flag` file. The `./config/` folder remains but the app will use the system default config location instead.

#### 다중 인스턴스 / Multi-Instance

포터블 모드에서는 여러 DirectPipe를 동시에 실행할 수 있습니다. 단축키·MIDI·WebSocket·HTTP 등 외부 제어는 하나의 인스턴스만 사용하며, 나머지는 오디오만 처리합니다.

In portable mode, multiple DirectPipe instances can run simultaneously. External controls (hotkeys, MIDI, WebSocket, HTTP) are owned by one instance only — others run in audio-only mode.

| 먼저 실행 / Running First | 나중 실행 / Launched Second | 나중 실행 상태 / Second Instance State |
|---|---|---|
| 일반 설치 / Normal | 일반 설치 / Normal | ❌ 차단 (실행 불가) / Blocked (cannot run) |
| 일반 설치 / Normal | 포터블 / Portable | 🔊 Audio Only (외부 제어 없음) / Audio Only (no external control) |
| 포터블 (제어 중) / Portable (controlling) | 일반 설치 / Normal | ❌ 차단 (다이얼로그 → 종료) / Blocked (dialog → quit) |
| 포터블 (제어 중) / Portable (controlling) | 포터블 / Portable | 🔊 Audio Only / Audio Only |
| 일반 설치 / Normal | 일반 설치 (동일 폴더) / Normal (same folder) | ❌ 차단 (중복 감지) / Blocked (duplicate detected) |

> **Audio Only 모드**: 오디오 처리만 가능. WebSocket/HTTP/Hotkey 서버가 시작되지 않으므로 Stream Deck, 핫키, API 제어 불가.
> **Audio Only mode**: Audio processing works but WebSocket/HTTP/Hotkey servers don't start. No Stream Deck, hotkey, or API control.

**UI 표시 / UI Indicators:**

- **타이틀 바 / Title bar**: Audio Only 모드일 때 "DirectPipe (Audio Only)" 표시 / Shows "DirectPipe (Audio Only)" in audio-only mode
- **상태 바 / Status bar**: 포터블 모드 표시 — 보라색 "Portable" (제어 활성) 또는 주황색 "Portable" (Audio Only) / Purple "Portable" (controls active) or orange "Portable" (Audio Only)
- **트레이 툴팁 / Tray tooltip**: "DirectPipe (Portable)" 또는 "DirectPipe (Portable/Audio Only)" 표시 / Shows mode in tooltip
- **Settings 탭 / Settings tab**: **Quit** 버튼으로 개별 인스턴스 종료 가능 / **Quit** button to close individual instance

> **참고 / Note:** 같은 폴더에서 두 번 실행하면 기존처럼 중복 실행이 차단됩니다. 다중 인스턴스는 서로 다른 폴더의 포터블 복사본에서만 가능합니다. / Running twice from the same folder is still blocked. Multi-instance only works with portable copies in different folders.

---

## 뮤트 컨트롤 / Mute Controls

메인 화면 하단에 3개의 뮤트 인디케이터와 PANIC MUTE 버튼이 있습니다.

3 mute indicators and PANIC MUTE button at the bottom of the main screen.

| 버튼 / Button | 기능 / Function | 초록색 / Green | 빨간색 / Red |
|---|---|---|---|
| **OUT** | 메인 출력 뮤트 / Main output mute | 출력 정상 / Output normal | 뮤트됨 / Muted |
| **MON** | 모니터 출력 / Monitor output | 모니터 켜짐 / Monitor on | 모니터 꺼짐 / Monitor off |
| **VST** | IPC 출력 (Receiver) / IPC output (Receiver) | IPC 켜짐 / IPC on | IPC 꺼짐 / IPC off |

### PANIC MUTE / 패닉 뮤트

패닉은 직접 해제할 때까지 유지됩니다. 프리셋을 불러오는 동안 모든 출력이 일시 차단됩니다. 패닉이 저장된 프리셋을 열어도 녹음은 중지되며, 해제해도 수동 OUT 음소거는 유지됩니다. 입력만 음소거한 상태는 이 PC에서 다시 시작할 때 복원합니다. 다른 PC에서 가져온 프리셋은 이 선택을 바꾸지 않습니다.

Panic stays active until explicitly released. All outputs stay silent as the preset changes. A preset can engage panic and stop recording. Releasing panic preserves a manual OUT mute. Input mute persists across local restarts. Imported presets leave the local input mute setting alone.

**전체 출력을 즉시 뮤트**합니다. 갑자기 큰 소리가 나거나 피드백이 발생했을 때 사용하세요.

- 패닉 뮤트 중에는 OUT/MON/VST 버튼이 잠기고 대부분 외부 제어 액션이 차단됩니다. 단, Input Mute/XRun Reset/Safety Guard(legacy SafetyLimiter actions)/Auto Processors Add는 예외적으로 허용됩니다 / During panic mute, OUT/MON/VST buttons are locked and most external-control actions are blocked. Input Mute/XRun Reset/Safety Guard (legacy SafetyLimiter actions)/Auto Processors Add are intentional exceptions
- **녹음 중이면 자동 중지**됩니다 (해제 시 자동 재시작 안 함) / **Active recording is automatically stopped** (does not auto-restart on unmute)
- 해제하면 이전 상태(모니터 켜짐/꺼짐, 출력 뮤트 등)가 **자동 복원**됩니다 / Previous state (monitor on/off, output mute, etc.) is **auto-restored** on unmute
- 패닉 뮤트 중에는 트레이/메뉴 바 아이콘에도 빨간 사선 표시가 나타납니다 / Tray/menu bar icon shows a red slash overlay during Panic Mute
- 단축키 / Shortcut: **Ctrl+Shift+M**

Immediately kills all output paths and stops active recording. During panic mute, OUT/MON/VST controls are locked and most actions are blocked; Input Mute/XRun Reset/Safety Guard (legacy SafetyLimiter actions)/Auto Processors Add remain available. Previous state is restored on unmute (recording does not auto-restart).

### 활용 가이드 / Usage Guide

DirectPipe의 3개 출력(OUT/VST/MON)은 각각 **독립적으로 제어**됩니다. 뮤트, 볼륨, 프리셋을 조합하면 다양한 워크플로우를 구성할 수 있습니다.

DirectPipe's 3 outputs (OUT/VST/MON) are each **independently controlled**. Combine mute, volume, and presets for flexible workflows.

```
USB 마이크 → DirectPipe (VST 이펙트 체인)
    ├─ OUT → 가상 케이블 → Discord/Zoom (음성 통화)
    ├─ VST → IPC 공유 메모리 → OBS Receiver (방송/녹화)
    ├─ MON → 헤드폰 (셀프 모니터링)
    └─ REC → WAV 파일 (녹음)
```

---

#### 시나리오 1: 듀얼 앱 설정 (Discord + OBS 동시 사용) / Dual App Setup

하나의 마이크로 **Discord 통화와 OBS 방송을 동시에** 운영할 수 있습니다. 각 앱으로 가는 오디오를 개별적으로 켜고 끌 수 있다는 것이 핵심입니다.

Run **Discord voice chat and OBS streaming simultaneously** from a single mic. The key advantage is independent on/off control for each app's audio feed.

| 출력 / Output | 경로 / Path | 용도 / Purpose |
|---|---|---|
| **OUT** | DirectPipe → 가상 케이블 / Virtual Cable → Discord | 음성 통화 마이크 / Voice chat mic |
| **VST** | DirectPipe → IPC → OBS Receiver | 방송/녹화 마이크 / Stream/recording mic |
| **MON** | DirectPipe → 헤드폰 / Headphones | 자기 목소리 확인 / Self-monitoring |

> **DirectPipe Receiver는 입력 버스가 없는 출력 전용 플러그인**입니다. OBS 오디오 소스의 마이크 입력이나 앞단 필터는 무시되고, DirectPipe에서 IPC로 전송된 오디오만 출력됩니다. / DirectPipe Receiver is an output-only plugin with no input bus — it ignores the OBS source's own mic input and only outputs audio sent from DirectPipe via IPC.

---

#### 시나리오 2: 출력별 개별 뮤트 / Independent Mute per Output

**OBS만 뮤트 (Discord 유지)** — 방송 중 잠시 마이크를 끄고 싶지만 통화는 계속할 때

Mute OBS only (keep Discord) — mute stream mic while keeping voice chat active

| 버튼 / Button | 상태 / State | 결과 / Result |
|---|---|---|
| **OUT** | 🟢 ON | Discord 통화 유지 / Discord chat active |
| **VST** | 🔴 OFF | OBS 방송 마이크 뮤트 / OBS stream mic muted |
| **MON** | 🟢 ON | 헤드폰 모니터 유지 / Headphone monitor active |

**Discord만 뮤트 (OBS 유지)** — 통화 음소거하면서 방송에서는 계속 말할 때

Mute Discord only (keep OBS) — mute voice chat while keeping stream mic active

| 버튼 / Button | 상태 / State | 결과 / Result |
|---|---|---|
| **OUT** | 🔴 OFF | Discord 마이크 뮤트 / Discord mic muted |
| **VST** | 🟢 ON | OBS 방송 마이크 유지 / OBS stream mic active |
| **MON** | 🟢 ON | 헤드폰 모니터 유지 / Headphone monitor active |

**모니터만 끄기** — 스피커에서 하울링(피드백)이 발생할 때 모니터만 끄고 출력은 유지

Monitor off only — disable self-monitoring to stop feedback while keeping all outputs active

| 버튼 / Button | 상태 / State | 결과 / Result |
|---|---|---|
| **OUT** | 🟢 ON | Discord 유지 / Discord active |
| **VST** | 🟢 ON | OBS 유지 / OBS active |
| **MON** | 🔴 OFF | 셀프 모니터 끔 / Self-monitor off |

---

#### 시나리오 3: 패닉 뮤트 — 긴급 전체 차단 / Panic Mute — Emergency Kill All

갑작스런 소음, 피드백, 또는 사생활 보호가 필요할 때 **Ctrl+Shift+M 한 번**으로 모든 출력을 즉시 차단합니다.

Press **Ctrl+Shift+M** once to instantly kill all outputs when unexpected noise, feedback, or privacy protection is needed.

| 버튼 / Button | 상태 / State | 결과 / Result |
|---|---|---|
| **PANIC** | 🟢 활성 / Active (`UNMUTE`) | OUT + VST + MON **전부 즉시 뮤트 / all instantly muted** |

- 패닉 뮤트 중에는 OUT/MON/VST 버튼이 잠기고 대부분 외부 제어 액션이 차단됨 (예외: Input Mute/XRun Reset/Safety Guard(legacy SafetyLimiter actions)/Auto Processors Add)
- **녹음 중이면 자동 중지** — 마이크 관련 출력이 전부 차단되므로 녹음도 함께 중지
- 해제하면 이전 ON/OFF 상태가 **자동 복원** (예: VST만 OFF였다면 그 상태로 돌아감. 단, 녹음은 자동 재시작 안 함)
- During panic mute, OUT/MON/VST buttons are locked and most external-control actions are blocked (exceptions: Input Mute/XRun Reset/Safety Guard (legacy SafetyLimiter actions)/Auto Processors Add)
- **Active recording is automatically stopped** — all mic-related output is killed, so recording stops too
- On unmute, previous ON/OFF states are **automatically restored** (recording does not auto-restart)

> **사용 예**: 방송 중 갑자기 집 초인종이 울리거나, 피드백 소음이 터졌을 때. 하나씩 끌 필요 없이 한 번에 차단하고, 돌아오면 한 번에 복원. / Example: Doorbell rings during stream, or feedback loop occurs. Kill everything at once, restore everything when you're back.

---

#### 시나리오 4: 볼륨 개별 조절 / Independent Volume Control

OUT과 MON의 볼륨은 각각 조절할 수 있습니다. VST 출력은 Safety Guard와 Safety Volume을 거친 최종 신호를 전달하며 DirectPipe에 별도 Receiver 볼륨은 없습니다. 방송별 음량은 OBS 등 수신 앱에서 조절하세요.

OUT and MON have separate volume controls. VST output carries the final signal after Safety Guard and Safety Volume; DirectPipe has no separate Receiver volume control. Adjust each stream's level in the receiving app, such as OBS.

| 출력 / Output | 조절 위치 / Where | 예시 / Example |
|---|---|---|
| **OUT** (Discord) | Audio 탭 (AudioSettings) → Output Volume | 70% — 통화 상대에게 적당한 볼륨 / Comfortable volume for chat partner |
| **VST** (OBS) | IPC는 최종 신호 전달, 수신 앱에서 볼륨 조절 / IPC carries the final signal; adjust volume in the receiving app | OBS 믹서로 방송 음량 조절 / Use the OBS mixer for stream level |
| **MON** (헤드폰 / Headphones) | Output 탭 → Monitor Volume | 30% — 자기 목소리는 작게 / Keep self-monitoring quiet |
| **INPUT** (입력 게인 / Input gain) | 왼쪽 게인 슬라이더 / Left gain slider | 1.2x — 마이크가 작을 때 부스트 / Boost when mic is too quiet |

> **Tip**: Stream Deck+ 다이얼이 있으면 **Volume Control** 액션으로 OUT/MON/INPUT 볼륨을 물리적 노브로 실시간 조절할 수 있습니다. MIDI CC 매핑도 가능합니다. / With a Stream Deck+ dial, use the **Volume Control** action to adjust volumes with a physical knob in real-time. MIDI CC mapping also works.

---

#### 시나리오 5: 상황별 프리셋 전환 / Preset Switching by Activity

퀵 슬롯(A~E)에 상황별 VST 체인을 저장해두면 **원클릭으로 이펙트 설정을 전환**할 수 있습니다. 프리셋 전환은 모든 출력(OUT/VST/MON)에 동시에 적용됩니다.

Save activity-specific VST chains in Quick Slots (A-E) and **switch effects with one click**. Preset changes apply to all outputs (OUT/VST/MON) simultaneously.

| 슬롯 / Slot | 이름 / Name | VST 체인 구성 / VST Chain | 용도 / Use |
|---|---|---|---|
| **A\|게임** | 게임 / Game | 노이즈 게이트 + 노이즈 제거 / Noise gate + noise removal | 게임 중 키보드/마우스 소음 차단 / Block keyboard/mouse noise during gaming |
| **B\|노래** | 노래방 / Karaoke | 리버브 + 컴프레서 + EQ / Reverb + compressor + EQ | 노래 방송 / Singing stream |
| **C\|회의** | 회의 / Meeting | 노이즈 제거 + EQ (보이스 부스트) / Noise removal + EQ (voice boost) | 업무 미팅 / Work meetings |
| **D\|방송** | 풀 체인 / Full chain | 게이트 + 디에서 + EQ + 컴프 + 리미터 / Gate + de-esser + EQ + comp + limiter | 전문 방송 / Professional streaming |
| **E\|ASMR** | ASMR | 게이트(약) + EQ(저음 부스트) + 컴프(부드럽게) / Gate(light) + EQ(bass boost) + comp(gentle) | ASMR 콘텐츠 / ASMR content |

**전환 방법 (5가지) / Switching methods (5 ways):**
- 메인 화면 슬롯 버튼 클릭 / Click slot button on main screen
- 단축키 / Shortcut **Ctrl+Shift+F1~F5**
- Stream Deck **Preset Switch** 버튼 / button
- MIDI 매핑 / MIDI mapping
- HTTP API: `curl http://localhost:8766/api/preset/0` (슬롯 A / Slot A)

> **전환 동작**: 같은 플러그인은 인스턴스를 재사용하고 다른 체인은 **Keep-Old-Until-Ready**로 준비합니다. 상태 복원·실제 교체 중에는 callback 처리를 잠시 중지하므로 무음 구간이 생길 수 있습니다. / **Switching behavior**: Matching plugins reuse instances; other chains use **Keep-Old-Until-Ready** during preparation. Processing pauses for state restore/commit, so a silence interval remains possible.

---

#### 시나리오 6: 방송 중 녹음 / Recording While Streaming

OBS 방송 + Discord 통화를 하면서 **동시에 WAV 녹음**을 할 수 있습니다. 녹음은 VST 체인, Safety Guard, Safety Volume 이후 최종 처리된 오디오를 캡처합니다.

Record to WAV **while streaming on OBS and chatting on Discord**. Recording captures final processed audio after VST chain, Safety Guard, and Safety Volume.

```
USB 마이크 → DirectPipe (VST 이펙트)
    ├─ OUT → 가상 케이블 → Discord  ✅ 동시
    ├─ VST → IPC → OBS Receiver    ✅ 동시
    ├─ MON → 헤드폰                ✅ 동시
    └─ REC → WAV 파일              ✅ 동시
```

- Output 탭 → Recording → **Record** 버튼 또는 단축키/Stream Deck/HTTP API / Output tab → Recording → **Record** button or shortcut/Stream Deck/HTTP API
- 녹음 파일은 지정된 폴더에 타임스탬프 이름으로 자동 저장 / Recording files auto-saved with timestamp name in designated folder
- 녹음 중 프리셋 전환, 뮤트 제어 모두 독립적으로 가능 / Preset switching and mute controls work independently during recording

> **활용**: 방송 사고 시 증거 보존, 노래 녹음 저장, 팟캐스트 소스 파일 확보 등. / Use cases: preserving stream highlights, saving vocal recordings, podcast source files, etc.

---

#### 시나리오 7: Stream Deck / MIDI로 핸즈프리 제어 / Hands-Free Control

방송 중에는 키보드에서 손을 떼기 어렵습니다. Stream Deck이나 MIDI 컨트롤러를 사용하면 **물리 버튼 하나로** 모든 기능을 제어할 수 있습니다.

During streams, taking hands off the keyboard is difficult. Use Stream Deck or MIDI controllers to control **everything with physical buttons**.

**Stream Deck 레이아웃 예시 / Stream Deck layout example:**

| 버튼 / Button | 액션 / Action | 용도 / Purpose |
|---|---|---|
| 🔴 큰 버튼 / Big button | Panic Mute | 긴급 패닉 뮤트 (전체 출력 차단) / Emergency kill all |
| 🎙️ | IPC Toggle | OBS 마이크 ON/OFF / OBS mic ON/OFF |
| 🔇 | Toggle Mute | Discord 마이크 ON/OFF / Discord mic ON/OFF |
| 🎧 | Monitor Toggle | 헤드폰 모니터 ON/OFF / Headphone monitor ON/OFF |
| A ~ E | Preset Switch | 상황별 프리셋 전환 / Activity-based preset switch |
| 🔄 다이얼 / Dial | Volume Control | 볼륨 실시간 조절 / Real-time volume control |
| ⏺️ | Recording Toggle | 녹음 시작/정지 / Start/stop recording |

**MIDI 컨트롤러 예시 / MIDI controller example:**

| 컨트롤 / Control | 매핑 / Mapping | 용도 / Purpose |
|---|---|---|
| 페이더 / Fader 1 | Output Volume | 메인 출력 볼륨 / Main output volume |
| 페이더 / Fader 2 | Monitor Volume | 모니터 볼륨 / Monitor volume |
| 페이더 / Fader 3 | Input Gain | 입력 게인 / Input gain |
| 노브 / Knob 1 | VST 파라미터 / VST Parameter (EQ Freq) | EQ 주파수 실시간 조절 / Real-time EQ frequency |
| 패드 / Pad 1~5 | Preset Slot A~E | 프리셋 전환 / Preset switch |
| 패드 / Pad 6 | Panic Mute | 긴급 뮤트 / Emergency mute |

> **Tip**: MIDI 탭에서 **[+ Add Param]**으로 VST 플러그인의 개별 파라미터(EQ 주파수, 컴프 쓰레숄드 등)도 MIDI CC에 매핑할 수 있습니다. / Use **[+ Add Param]** in the MIDI tab to map individual VST parameters (EQ frequency, compressor threshold, etc.) to MIDI CC.

---

#### 시나리오 8: 플러그인 Bypass로 빠른 A/B 비교 / Quick A/B with Plugin Bypass

이펙트 적용 전/후를 **즉시 비교**할 수 있습니다. 방송 중에도 실시간으로 가능합니다.

**Instantly compare** before/after effects. Works in real-time, even during streams.

- **개별 Bypass / Individual Bypass**: 플러그인 행의 Bypass 토글 또는 기본 단축키 **Ctrl+Shift+1~3**(Controls 탭에서 추가 가능) / Bypass toggle on plugin row or default hotkeys **Ctrl+Shift+1~3** (more can be added in Controls)
- **마스터 Bypass / Master Bypass**: **Ctrl+Shift+0** — 전체 VST 체인 한 번에 우회 (원본 마이크 소리) / Bypass entire VST chain at once (raw mic sound)
- 모니터(헤드폰)로 실시간 확인하면서 OUT/VST 출력은 계속 유지 / Monitor in real-time via headphones while OUT/VST outputs remain active

> **알려진 제한 / Known limitation**: 개별 플러그인 Bypass는 그래프에서 해당 노드를 우회하므로 리버브·딜레이 잔향이 즉시 끊깁니다. 자연스러운 tail 처리 방식은 `DP-VST-BYPASS-TAIL-0001`로 보류되어 있습니다. / Individual plugin bypass routes around the graph node, so reverb and delay tails stop immediately. Natural tail handling is deferred under `DP-VST-BYPASS-TAIL-0001`.

> **활용**: EQ 세팅 조정 중 원본과 비교, 노이즈 제거 효과 확인, 컴프레서 세기 미세 조정 시. / Use cases: comparing with original during EQ tweaking, verifying noise removal effect, fine-tuning compressor settings.

---

> **Tip**: 위의 모든 제어(뮤트, 볼륨, 프리셋, Bypass, 녹음)는 **단축키, MIDI, Stream Deck, HTTP API** 4가지 방법으로 조작 가능합니다. 방송 환경에 맞는 방법을 선택하세요. / All controls above (mute, volume, preset, bypass, recording) work via **hotkeys, MIDI, Stream Deck, and HTTP API**. Choose what fits your setup.

---

## 외부 제어 / External Control

DirectPipe는 최소화 상태에서도 다양한 방법으로 제어할 수 있습니다.

DirectPipe can be controlled in multiple ways, even when minimized.

### 키보드 단축키 / Keyboard Shortcuts

**4.5.7 개발판**에서 **Controls > Hotkeys**를 엽니다.

1. 새로 만들려면 **+ Add Shortcut**에서 동작을 선택하세요. 기존 동작을 바꾸려면 해당 행의 **Set**을 누르세요.
2. `Ctrl+Shift+F9` 같은 조합은 바로 저장됩니다. `F8`이나 문자 하나를 눌렀다면 **Use key**로 확인하세요. 단독 키는 다른 앱에서 글을 쓸 때도 실행되고 해당 앱으로 입력되지 않을 수 있습니다.
3. **Saved**와 목록의 키 이름을 확인하세요. 취소하려면 **Esc** 또는 **Cancel**을 누르세요. 다른 창으로 이동하면 입력 대기가 끝납니다. 행을 끌어 순서를 바꿀 수 있습니다.

목록에 **!**가 붙으면 저장된 키가 현재 작동하지 않는 상태입니다. 다른 앱의 단축키를 해제한 뒤 **Set**으로 다시 등록하거나 다른 키를 고르세요. Windows의 [F12는 디버거 예약 키](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey)입니다. 저장 실패 시 기존 키가 유지됩니다. **Audio Only** 창에서는 목록만 볼 수 있습니다. macOS에서는 손쉬운 사용 권한이 필요하며 Linux에서는 전역 단축키를 지원하지 않습니다.

In the **4.5.7 preview**, open **Controls > Hotkeys**.

1. Choose **+ Add Shortcut** and select an action, or click **Set** on an existing row.
2. A combination such as `Ctrl+Shift+F9` saves immediately. For a single key such as `F8` or a letter, choose **Use key**. This can intercept typing in other applications.
3. Check **Saved** and the key shown in the list. Press **Esc**, click **Cancel**, or leave the window to stop capture. Drag a row to reorder it.

A **!** marks a saved shortcut that is inactive. Free it in the other app, then use **Set** to retry or pick another key. [Windows reserves F12 for debugging](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey). If saving fails, the old shortcut stays active. **Audio Only** shows a read-only list. macOS requires Accessibility permission. Linux does not support global shortcuts.

| 단축키 / Shortcut | 동작 / Action |
|---|---|
| Ctrl+Shift+M | 패닉 뮤트 / Panic mute |
| Ctrl+Shift+0 | 마스터 Bypass (전체 체인) / Master bypass (entire chain) |
| Ctrl+Shift+1~3 | 플러그인 1-3 Bypass 토글 / Plugin 1-3 bypass toggle |
| Ctrl+Shift+F6 | 입력만 뮤트 (체인/출력 유지) / Input-only mute (chain/output kept running) |
| Ctrl+Shift+H | 모니터 토글 / Monitor toggle |
| Ctrl+Shift+F1~F5 | 프리셋 슬롯 A~E / Preset slots A~E |

> 위 표는 기본값입니다. 기존에 저장한 단축키는 유지됩니다. / The table lists defaults. Your saved mappings are retained.

### MIDI 제어 / MIDI Control

1. **Controls > MIDI** 탭에서 MIDI 장치 선택 / Select MIDI device in **Controls > MIDI** tab
2. 매핑할 동작 옆의 **[Learn]** 클릭 (진행 중 **[Cancel]**로 취소 가능) / Click **[Learn]** next to the action to map (**[Cancel]** to abort)
3. MIDI 컨트롤러의 노브/버튼/슬라이더 조작 / Move knob/button/slider on your MIDI controller
4. 매핑 자동 저장 / Mapping auto-saved

**매핑 타입 / Mapping types**: Toggle, Momentary, Continuous, NoteOnOff
**핫플러그 / Hot-plug**: MIDI 장치 연결 후 **[Rescan]** 클릭 / Click **[Rescan]** after connecting MIDI device
**HTTP 테스트 / HTTP test**: MIDI 하드웨어 없이 `tools/midi-test.py`로 HTTP API 통해 테스트 가능 / Test via HTTP API with `tools/midi-test.py` without MIDI hardware

#### MIDI 플러그인 파라미터 매핑 / Plugin Parameter Mapping

MIDI CC로 VST 플러그인의 개별 파라미터를 직접 제어할 수 있습니다.

Control individual VST plugin parameters directly via MIDI CC.

1. MIDI 탭에서 **[+ Add Param]** 클릭 / Click **[+ Add Param]** in MIDI tab
2. 팝업에서 **플러그인** 선택 / Select **plugin** from popup
3. 제어할 **파라미터** 선택 / Select **parameter** to control
4. MIDI 컨트롤러 **노브/슬라이더** 조작으로 할당 / Assign by moving MIDI controller **knob/slider**

### Stream Deck

Elgato Marketplace에서 무료 설치 / Free install from Elgato Marketplace: **[DirectPipe Stream Deck Plugin](https://marketplace.elgato.com/product/directpipe-29f7cbb8-cb90-425d-9dbc-b2158e7ea8b3)**

10가지 액션 / 10 actions: Bypass Toggle, Volume Control (SD+ 다이얼 / dial), Preset Switch, Monitor Toggle, Panic Mute, Recording Toggle, IPC Toggle, Performance Monitor, Plugin Parameter (SD+), Preset Bar (SD+)

자세한 내용 / Details: [Stream Deck Guide](STREAMDECK_GUIDE.md)

### HTTP REST API

포트 8766에서 GET 요청으로 제어합니다. / Control via GET requests on port 8766.

```bash
# Bypass 토글
curl http://localhost:8766/api/bypass/0/toggle

# 패닉 뮤트
curl http://localhost:8766/api/mute/panic

# 모니터 볼륨 50%
curl http://localhost:8766/api/volume/monitor/0.5

# 녹음 토글
curl http://localhost:8766/api/recording/toggle

# IPC 토글
curl http://localhost:8766/api/ipc/toggle

# 프리셋 슬롯 A 로드
curl http://localhost:8766/api/preset/0

# 현재 상태 조회
curl http://localhost:8766/api/status
```

전체 엔드포인트 / Full endpoint reference: [Control API Reference](CONTROL_API.md)

### WebSocket

포트 8765에서 양방향 실시간 통신. 상태 변경 시 자동 푸시. / Bidirectional real-time on port 8765 with auto state push.

---

## Settings 탭 / Settings Tab

우측 패널의 4번째 탭. / The 4th tab in the right panel.

### 앱 설정 / Application

- **Auto Start** — 시스템 시작 시 트레이/메뉴 바에서 자동 실행 / Auto-start in system tray/menu bar on system startup (Windows: quoted registry Run command, macOS: Launch Agent, Linux: XDG autostart)

### 설정 저장/불러오기 / Settings Export/Import

오디오, 출력, 컨트롤 매핑(핫키, MIDI) 설정을 `.dpbackup` 파일로 저장/복원합니다. VST 체인과 프리셋 슬롯은 포함되지 않습니다 (슬롯 A-E에서 별도 관리).

Save/load audio, output, and control settings as `.dpbackup` files. VST chain and preset slots are NOT included (managed separately via slots A-E + Auto).

- **Save Settings** → `.dpbackup` 파일로 저장 (설정만, 플랫폼 정보 포함) / Save to `.dpbackup` file (settings only, includes platform info)
- **Load Settings** → `.dpbackup` 파일에서 복원 (설정만). **같은 OS끼리만 가능** — 다른 OS에서 만든 백업은 차단됨 / Restore from `.dpbackup` file (settings only). **Same OS only** — backups from a different OS are blocked

**Load Settings**는 적용할 설정이 없거나 오디오 설정에 버전만 있는 파일을 거부합니다. 이 경우 단축키, MIDI, 서버 설정도 바뀌지 않습니다. 슬롯만 복원하려면 **Full Restore**에서 적용 대상을 먼저 확인하세요.

**Load Settings** rejects a file with no applicable settings or a version-only audio section. Your hotkeys, MIDI mappings and server settings stay unchanged. For a slot-only backup, review the affected slots under **Full Restore**.

#### 백업 복원에 실패한 경우 / When backup restore fails

오류창과 로그에는 **실패 단계, 원인, 확인할 항목**이 표시됩니다. 파일 읽기,
백업 내용/플랫폼 검사, 장치·플러그인 준비, 설정/슬롯 쓰기 중 어느 단계에서
멈췄는지 확인하세요. 이미 다른 프리셋을 불러오는 중이면 완료 후 재시도합니다.
이전 상태로의 복구가 완전하지 않은 경우 별도 경고가 표시되므로 현재 설정을
확인한 뒤 다시 시도하세요. Settings의 **Export Log**로 진단을 저장할 수 있습니다.
백업 JSON이나 플러그인 상태 원문을 새 진단 메시지에 기록하지 않습니다.

The error dialog and log identify the **failed stage, reason and what to check**:
file access, backup structure/platform, audio/plug-in preparation, or settings/
slot writes. Wait for any current preset load to finish before retrying. An
incomplete rollback is reported separately; inspect current settings before
retrying. Use **Export Log** in Settings to save diagnostics. These diagnostics
do not dump backup JSON or serialized plug-in state. Existing legacy backups
keep the same acceptance rules; nonfatal device warnings remain warnings.

### 로그 뷰어 / Log Viewer

앱의 모든 이벤트(오디오 엔진, 플러그인, WebSocket, HTTP 등)를 실시간으로 확인합니다.

View all app events (audio engine, plugins, WebSocket, HTTP, etc.) in real-time.

- 타임스탬프 + 고정폭 폰트 / Timestamped + monospaced font
- **카테고리 태그 / Category tags**: `[APP]` `[AUDIO]` `[VST]` `[PRESET]` `[ACTION]` `[HOTKEY]` `[MIDI]` `[WS]` `[HTTP]` `[MONITOR]` `[IPC]` `[REC]` `[CONTROL]` — 서브시스템별 구분 / per subsystem
- **Export Log** — `.txt` 파일로 저장 (문제 신고 시 유용) / Save to `.txt` file (useful for bug reports)
- **Clear Log** — 로그 화면 지우기 / Clear the log display

### 유지보수 / Maintenance

모든 작업은 확인 대화상자가 먼저 표시됩니다. / All actions show a confirmation dialog.

| 기능 / Function | 설명 / Description |
|---|---|
| **Full Backup** | 전체 백업 (설정 + 녹음 폴더 + VST 체인 + 슬롯 A-E + Auto + 컨트롤) → `.dpfullbackup` 파일. 백업에 플랫폼 정보 포함 / Full backup (settings + recording folder + VST chain + slots A-E + Auto + controls) → `.dpfullbackup` file. Includes platform info |
| **Full Restore** | `.dpfullbackup` 파일에서 전체 복원. **같은 OS끼리만 가능** (Windows 백업은 Windows에서만, macOS 백업은 macOS에서만 복원). slot 파일 clear/write가 실패하면 건드린 quick-slot 파일은 이전 상태로 롤백됨 / Restore from `.dpfullbackup`. **Same OS only** (Windows backup → Windows, macOS → macOS). If slot clear/write fails, touched quick-slot files roll back to their previous state |
| **Clear Plugin Cache** | 스캔 결과를 삭제합니다. 4.5.4에서 직접 추가·제외한 폴더 설정은 유지합니다. / Clear the plugin list and rebuild it on the next scan. In 4.5.4, saved folder overrides remain intact. |
| **Clear All Presets** | 퀵 슬롯 A~E + Auto 슬롯 + 사용자 프리셋 전체 삭제, 현재 체인/슬롯 이름/프리로드 캐시도 클리어 / Delete all quick slots (A-E + Auto) + user presets, clears active chain, slot names, and preload cache |
| **Update Receiver...** (Windows) | 기존 설치 경로·버전 확인 후 공개판으로 갱신. 사용자 폴더 선택, 사용 중이면 Retry/Later / Review installed paths/versions and update from a public release; custom folder selection and Retry/Later for files in use |
| **Factory Reset** | 설정, 컨트롤, 프리셋(A–E와 Auto 포함), 플러그인 캐시, 검색 폴더 변경 사항(4.5.4), 녹음 설정과 관련 백업을 지웁니다. 기본 녹음 폴더의 WAV 파일은 유지합니다. / Remove settings, controls, presets (including A–E and Auto), plugin cache, scan folder overrides (4.5.4), recording configuration and associated backups. WAV files in the default recording folder are kept. |

**Full Restore**를 실행하면 적용하거나 지울 슬롯을 먼저 보여 줍니다. 오디오 설정과 슬롯을 함께 복원하면 빠진 슬롯과 백업도 지워집니다. 슬롯만 있는 백업은 명시된 슬롯만 바꿉니다. 사용 중인 슬롯을 이렇게 바꾸면 현재 체인은 유지되고 슬롯과의 연결은 해제됩니다.

**Full Restore** previews affected slots. Restoring audio settings and slots together clears unlisted slots and their backups. A slot-only file changes only listed slots. If it replaces your active slot, the live chain stays open and detaches from that slot.

**Windows 시작 복구 / Windows startup recovery (4.5.5+)**

이 옵션은 Windows 4.5.5부터 지원합니다. DirectPipe 설치 폴더에서 터미널을 열고 `.\DirectPipe.exe --recovery-safe-mode`를 실행하세요. **Recovery** 창은 플러그인이 없는 별도 설정으로 열리며 출력은 음소거되고 외부 제어와 IPC는 꺼집니다. 창을 닫은 뒤 평소처럼 실행하면 원래 설정으로 돌아갑니다. [Windows 시작 문제 해결](WINDOWS_UPDATE_RECOVERY.md)에서 설정 사본 위치와 업데이트 실패 시 확인할 사항을 볼 수 있습니다.

Windows hosts from 4.5.5 support this option. Open a terminal in the DirectPipe folder and run `.\DirectPipe.exe --recovery-safe-mode`. The **Recovery** window starts with separate settings, an empty chain, muted output, external controls off and IPC off. Close that window and launch normally to use your original settings. See [Windows startup and update help](WINDOWS_UPDATE_RECOVERY.md) for backup locations and troubleshooting.

장치가 없어도 **Recovery** 창에서 설정과 로그를 확인할 수 있습니다. 이때는 오디오를 사용할 수 없습니다. 공용 Receiver 업데이트는 평소처럼 실행한 창에서 진행하세요.

If no audio device is available, the **Recovery** window still opens for inspecting settings and logs. Audio remains offline. Open DirectPipe normally to update shared Receiver plug-ins.

<a id="startup-recovery"></a>

**시작 설정 복구 / DirectPipe Recovery (4.5.7)**

평소처럼 실행할 때 저장된 설정이나 이펙트를 불러오지 못하면 **Your settings are protected**가 표시됩니다. 처음 설치했거나 정상 설정을 읽은 경우에는 뜨지 않습니다. 읽을 수 있는 자동 백업으로 복구를 마치면 해당 백업의 이펙트는 현재 슬롯과 분리됩니다. 설정이 전혀 없고 슬롯 A만 남아 있어도 빈 체인을 그 슬롯에 저장하지 않습니다.

1. **View details**에서 실패 원인과 파일 위치를 확인하세요. **Save a copy**는 설정 폴더의 `Recovery Copies`에 시작 설정, 마지막 정상 설정, 종료 시 남은 복구 파일, A–E와 Auto 슬롯 및 해당 사본을 복사하고 원본과 대조합니다. **Show copy**로 확인하세요. 키 매핑, 별도 사용자 프리셋, 녹음 등은 포함하지 않습니다.
2. **Open last working setup**으로 마지막 정상 설정을 열거나 **Choose preset...**으로 장치와 이펙트가 함께 저장된 `.dppreset`을 고르세요. Windows 마이크 레벨 고정 항목만 잘못됐을 때는 **Recover without mic level hold**로 해당 항목을 제외할 수 있습니다. 복구 전에 원본 사본을 자동으로 확인합니다.
3. 장치나 플러그인을 준비해야 한다면 **Continue for now**를 누르세요. 가능한 경우 **Load temporarily**로 사용 가능한 이펙트만 불러옵니다. 슬롯 선택은 미리 듣기입니다. **Save Temp As**로 따로 저장할 수 있습니다. 다시 시도하려면 **Recovery...**를 누르세요.
4. 복구가 끝나면 슬롯 선택이 해제되고 자동 저장이 재개됩니다. 입력과 출력은 음소거되며 모니터와 Receiver 전송은 꺼져 있습니다. 마이크, 채널과 출력 장치를 확인한 뒤 필요한 경로를 켜세요. 실패하면 보호와 자동 저장 중지가 계속됩니다. 복구 중에는 일반 설정 백업과 전체 백업 대신 **Save a copy**를 사용하세요.

The panel appears when DirectPipe cannot load the saved startup setup or its effects. A first launch, a healthy setup or a successful automatic fallback does not open it. **View details** lists the affected files or effects. **Save a copy** verifies the original startup files, last working setup, shutdown recovery files and slot families in `Recovery Copies`. This copy excludes controls, separate user presets and recordings.

Use **Open last working setup** or **Choose preset...** with a complete `.dppreset` containing devices and effects. **Recover without mic level hold** is available for an isolated invalid microphone preference. DirectPipe verifies the originals before restoring. After success, autosave resumes with no slot selected. Input and output stay muted. Monitoring and Receiver transmission stay off until you check the devices and enable them.

**Continue for now** keeps autosave paused. **Recovery...** reopens the panel. You can preview slots or use **Load temporarily** when some effects are available. Use **Save Temp As** to keep a separate preset. Opening a slot or quitting leaves the originals protected. Use **Save a copy** while normal backup operations are paused. Outside startup recovery, **Plug-ins unavailable** lists missing effects. Check the logged paths and scan the folders again.

> **삭제 범위 / Files removed** — **Clear All Presets**와 **Factory Reset**은 설정 폴더의 `Slots/`와 `Presets/` 바로 아래에 있는 모든 파일을 지웁니다. 이 두 폴더에는 녹음 파일이나 별도로 보관할 백업을 두지 마세요.
>
> Both actions remove every file directly inside `Slots/` and `Presets/`, regardless of its extension. Store recordings and independent backups elsewhere.

---

## 인앱 업데이트 / In-App Update

> 아래 Receiver 확인 메뉴는 Windows용 본체 4.4.0 이상에서 사용할 수 있습니다. / The Receiver maintenance menu requires DirectPipe 4.4.0 or later on Windows.

DirectPipe는 시작할 때 GitHub의 최신 정식판과 설치된 본체 버전을 비교합니다. 같은 버전이거나 설치본이 더 최신이면 알림을 띄우지 않습니다. 기존 시험판과 정식판의 4.5.4 패키지는 동일하므로 다시 설치할 필요가 없습니다.

At startup, DirectPipe checks the latest stable GitHub release. There is no notification when the installed host is current or newer. The preview and stable packages for 4.5.4 are identical, so no reinstall is needed.

본체와 Receiver는 같은 버전으로 맞추세요. Windows에서 본체만 갱신한 경우 **Settings → Update Receiver...**에서 기존 설치본을 확인할 수 있습니다. macOS·Linux에서는 패키지에서 Receiver를 직접 복사하세요.

Use matching versions of the host and Receiver. After a host-only update on Windows, check installed copies under **Settings → Update Receiver...**. On macOS and Linux, copy the Receiver from the package manually.

Windows 업데이터는 본체가 종료될 때까지 최대 60초 기다립니다. 4.5.4에서는 .NET으로 ZIP을 풀어 다른 셸에서 물려받은 PowerShell 압축 모듈 경로의 영향을 피합니다. 처음 갱신할 때는 설치된 버전의 업데이터가 실행됩니다. 갱신이 멈추면 기존 EXE와 백업을 보존하고 [업데이트 진단·복구 안내](WINDOWS_UPDATE_RECOVERY.md)를 확인하세요.

The Windows updater waits up to 60 seconds for the host to exit. In 4.5.4, the updater uses .NET for ZIP extraction so it can work independently of PowerShell archive modules inherited from another shell. The first upgrade uses the updater in the installed version. If it stops, keep the existing executable and backups and see [update recovery](WINDOWS_UPDATE_RECOVERY.md).

정상 업데이트에서는 새 프로그램의 초기 설정·플러그인 로딩과 창/트레이 준비가 확인된 뒤 이전 본체 EXE를 정리합니다. **시작 시 트레이로 최소화** 설정이 켜져 있으면 창이 보이지 않아도 트레이 시작을 확인합니다. 시작을 확인하지 못하거나 복원·파일 정리가 실패하면 백업을 유지하고 단계·로그 위치를 안내합니다. 날짜가 붙은 수동 백업과 설정은 자동 정리 대상이 아닙니다. / After verified initial restore and window/tray startup, the updater removes only known previous host executables. Saved tray startup is respected. Failed or unconfirmed startup/cleanup retains recovery files and provides diagnostic details; dated manual backups and settings are preserved.

1. **새 버전 발견** → 하단 credit 라벨에 **"NEW vX.Y.Z"** 주황색 표시 / **New version found** → orange **"NEW vX.Y.Z"** on credit label
2. **라벨 클릭** → 업데이트 다이얼로그 / **Click label** → update dialog:
   - **Update Now** — Windows 인앱 업데이트. 다운로드한 ZIP의 SHA-256을 정확히 일치하는 `checksums.sha256` 항목과 대조한 뒤 교체·재시작하며, checksum을 읽을 수 없거나 불일치하면 중단 / Windows in-app update. After downloading the ZIP, requires an exact readable `checksums.sha256` entry and matching SHA-256 before replacement and restart; unreadable or mismatched metadata fails closed
   - **View on GitHub** — 브라우저에서 릴리즈 페이지 열기 / Open release page in browser
   - **Later** — 닫기 (다음 실행 시 다시 알림) / Dismiss (reminds again on next launch)

브라우저 수동 다운로드는 인앱 checksum 검사 밖이며, macOS/Linux는 릴리즈 페이지를 엽니다. / Manual browser downloads are outside the in-app checksum check; macOS/Linux open the release page.
SHA-256과 제품·버전 검사는 파일 일치 여부를 확인하며 코드 서명이나 게시자 인증을 대신하지 않습니다. 인앱 helper가 Authenticode 서명을 검증하는 기능은 아닙니다. / SHA-256 and product/version checks verify artifact identity; they do not replace code signing or publisher authentication. The in-app helper does not perform Authenticode verification.

3. **Windows 업데이트 완료** → 재시작 후 **"Updated to vX.Y.Z successfully!"** 알림 (보라색) / **Update complete** → purple **"Updated to vX.Y.Z successfully!"** notification after restart

> **인터넷 미연결 시**: 시작 시 자동 확인은 조용히 종료되며 기존 버전을 계속 사용할 수 있습니다. 사용자가 직접 시작한 Receiver 확인·다운로드는 실패 안내를 표시할 수 있습니다.
>
> **Offline**: The automatic startup check stays quiet and the existing version remains usable. Explicit Receiver checks/downloads may report a connection failure.

### Windows Receiver 업데이트 / Update an installed Receiver

1. **Settings > Update Receiver...**를 엽니다. 일반·등록 VST2/VST3 경로에서 설치본을 확인합니다. 사용자 경로는 **Choose Folder...**로 지정합니다. / Open the maintenance action; use **Choose Folder...** for a custom plugin folder.
2. 표시된 **정확한 설치 경로와 현재 → 공개 버전**을 확인합니다. 같은 버전과 더 최신 설치본은 유지됩니다. / Review the exact paths and installed-to-release versions; same/newer copies are preserved.
3. **Update**를 누릅니다. OBS 또는 다른 앱이 사용 중이면 **직접 종료**한 뒤 **Retry**를 누르거나 **Later**로 미룹니다. 실행 중인 다른 앱을 강제 종료하지 않습니다. / If a target is in use, close the indicated app yourself and choose **Retry**, or **Later** to defer. No other app is killed.
4. 보호된 폴더는 Windows 관리자 권한 승인이 필요할 수 있습니다. **Receiver만 갱신하면 DirectPipe는 계속 실행**됩니다. host 동반 갱신에는 기존 재시작 절차가 적용됩니다. / Protected folders may need UAC; Receiver-only upkeep keeps DirectPipe running, while combined host updates restart it.
5. 완료 후 OBS 등을 다시 열어 Receiver 버전과 소리를 확인합니다. **파일 설치 성공과 실제 오디오 확인은 별도**입니다. / Reopen the plugin host and verify the loaded Receiver version and audio; successful file installation does not prove live audio acceptance.

갱신에 필요한 임시·백업·bundle 내부 경로는 본체를 종료하기 전에 검사합니다.
Windows 파일 사용 확인이 지원하지 않는 긴 경로라면 먼저 오류를 안내합니다.
안내에 따라 더 짧은 설치 위치를 사용하세요. / Temporary, backup and bundle-child
paths are checked before host shutdown. Paths beyond the supported Windows
file-use inspection limit are rejected first; follow the prompt to use a shorter
installation location.

자동 검색은 일반 VST2/VST3 위치와 등록된 VST 경로를 제한된 깊이로 확인합니다. 모든 디스크를 검색하거나 새 설치 경로를 만들지 않으므로 누락된 설치는 **Choose Folder...**로 지정하세요. 개발·패키지 출력은 설치본으로
자동 선택하지 않으며, 파일 이름이나 제품 신원을 확인할 수 없는 복사본은 임의로
덮어쓰지 않습니다. 본체 갱신 중에도 동반 Receiver 갱신을 제안하며, Settings에서
Receiver만 확인할 수도 있습니다. Receiver 전용 시작 알림은 추가하지 않습니다.

Discovery scans common and registered VST locations to a bounded depth, not every disk. It updates existing installations rather than creating a new install location; use **Choose Folder...** when a path is missing. Build/package outputs
are excluded from automatic selection, and unknown or renamed copies may need
manual maintenance. Host updates also offer companion Receiver upkeep; the Settings action checks Receivers independently, without adding Receiver-only startup alerts.

---

## 오류 알림 / Error Notifications

상태 바에 비침습적 알림이 자동으로 표시됩니다. / Non-intrusive notifications in the status bar.

| 색상 / Color | 의미 / Meaning | 예시 / Example |
|---|---|---|
| 🔴 **빨간색** / Red | 오류 / Error | 오디오 장치 실패, 플러그인 로드 실패 / Audio device failure, plugin load failure |
| 🟠 **주황색** / Orange | 경고 / Warning | 장치 변경, 설정 문제 / Device change, settings issue |
| 🟣 **보라색** / Purple | 정보 / Info | 업데이트 완료, 설정 저장 / Update complete, settings saved |

심각도에 따라 3~8초 후 자동 사라짐. / Auto-fades after 3-8 seconds depending on severity.

---

## 문제 해결 / Troubleshooting

### 소리가 안 나와요 / No audio

1. **Audio 탭** → Input 장치가 올바른지 확인 / **Audio tab** → verify correct Input device
2. 왼쪽 **INPUT 미터** 확인 — 움직이면 마이크 입력은 정상 / Check left **INPUT meter** — if moving, mic input is OK
3. 미터가 안 움직이면 / If meter doesn't move:
   - **Windows**: 설정 → 개인 정보 → 마이크 접근 허용 확인 / Settings → Privacy → allow microphone access
   - **macOS**: 시스템 설정 → 개인 정보 보호 및 보안 → 마이크 → DirectPipe 허용 / System Settings → Privacy & Security → Microphone → allow DirectPipe
   - **Linux**: PulseAudio/PipeWire 장치 권한 확인 / Check PulseAudio/PipeWire device permissions
   - 다른 앱의 독점 모드 해제 (Windows) / Disable exclusive mode in other apps (Windows)
4. 장치가 목록에 있어도 소리가 나지 않으면 **Input capture**, **Input Ch**와 출력 채널을 확인하세요. 장치를 다시 연결한 뒤에도 문제가 계속되면 로그의 `activeIn`과 `activeOut`을 확인하세요. / If a listed device stays silent, check **Input capture**, **Input Ch**, and the output channels. If reconnecting does not help, check `activeIn` and `activeOut` in the log.
5. **OUT** 버튼이 초록색인지 확인 (빨간색 = 뮤트) / Check **OUT** button is green (red = muted)
6. **PANIC MUTE** 활성화 여부 확인 / Check if **PANIC MUTE** is active

### 소리가 끊기거나 지연이 커요 / Crackling or high latency

1. Audio 탭 → **Buffer Size** 올리기 (256 → 512) / Audio tab → increase **Buffer Size** (256 → 512)
2. CPU를 많이 쓰는 플러그인 Bypass 처리 / Bypass CPU-heavy plugins
3. 오디오 인터페이스가 있다면 **ASIO** (Windows) 또는 **JACK** (Linux) 드라이버 사용 / Use **ASIO** (Windows) or **JACK** (Linux) driver if you have an audio interface
4. 끊김이 발생할 때 하단 상태 바의 **CPU %** 변화와 **XRun** 증가를 확인하세요. XRun은 최근 60초 동안 드라이버가 보고한 횟수이며, 장치가 값을 제공하지 않으면 `N/A`로 표시합니다. / When you hear a dropout, check for a rise in **CPU %** or **XRun** in the status bar. XRun counts events reported by the driver in the last 60 seconds and shows `N/A` when no count is available.
5. XRun이 빠르게 증가하면 로그의 `XRun increased` 항목에서 장치명, SR, BS, active channel 정보를 확인 / If XRun rises quickly, check `XRun increased` log entries for device, SR, BS, and active-channel details
6. **Windows Audio (Low Latency)** 에서 끊기면 → **Windows Audio**로 변경하고 실제 적용 버퍼 비교 (Windows 전용) / If crackling on **Low Latency**, try **Windows Audio** and compare the applied buffer (Windows only)

### 오디오 장치가 갑자기 끊겼어요 / Audio device disconnected

DirectPipe는 USB 오디오 장치가 분리되면 **자동 재연결**을 시도합니다. / DirectPipe auto-reconnects when USB audio devices are unplugged.

- **분리 시** → 하단 상태 바에 **주황색 경고** 표시 / Orange warning on disconnect
- **재연결 시** → 원하는 장치가 다시 나타나면 자동 재연결 + **보라색 알림** (무기한 대기, 다른 장치로 폴백하지 않음) / Auto-reconnects when desired device reappears + purple notification (waits indefinitely, no fallback)
- **설정 보존** → 샘플레이트, 버퍼 크기, 채널 라우팅 유지 / SR, buffer size, and channel routing preserved
- **재부팅/시작 라우팅** → 선행 장치 손실이 없는 유효한 시작은 v4.2.0과 같이 시스템이 실제 선택한 기본 드라이버·입력·출력을 채택. 실제 손실 뒤에는 마지막 저장 target으로 자동 복구 / On reboot/startup, a valid start with no preceding device loss adopts the actual system-selected driver, input, and output as in v4.2.0; after a real loss, DirectPipe automatically recovers toward the last saved targets
- **모니터 장치** → 메인 장치와 독립적으로 자동 재연결 / Monitor device reconnects independently

> 장치 복원은 저장된 사용자 선택을 기준으로 하며 `CABLE Input` 또는 다른 특정 하드웨어 이름을 고정하지 않습니다. / Restoration follows the user's saved selection; `CABLE Input` and all other hardware names are not hard-coded.

> **Tip**: 재연결이 필요하면 콤보박스에는 비활성 `장치명 (Reconnect)` 상태가 선택됩니다. 목록을 열고 별도로 남아 있는 실제 `장치명` 항목을 한 번 클릭하면 같은 장치를 명시적으로 다시 엽니다. 다른 장치를 골랐다 돌아올 필요는 없습니다. Windows Audio는 유실된 입력/출력만, ASIO는 duplex 양쪽에 이 상태를 표시합니다. / When recovery is required, the combo selects a disabled `Device (Reconnect)` status. Open the list and click the separate real `Device` item once to explicitly reopen the same device; selecting another device first is unnecessary. Windows Audio shows this only for the lost direction, while ASIO shows it on both sides of the duplex device.

### Windows 소리 속성을 바꾼 뒤 마이크가 멈췄어요 / Mic stopped after changing Windows sound properties

Windows는 마이크가 연결된 상태에서도 속성 변경 알림을 반복해서 보낼 수 있습니다. 4.5.6에서는 입력이 정상일 때 이름 같은 일반 정보의 변경과 같은 값의 반복 알림을 무시합니다. 선택한 입력의 기본 형식이나 시스템 효과 사용 여부가 실제로 바뀌거나 스트림이 중단되면 같은 장치로 복구를 시도합니다. **Voice Clarity**나 **음성 포커스**의 변화가 이 조건에 해당하는지는 드라이버에 따라 다릅니다.

재연결이 반복되면 **Settings → Audit Mode**를 켜고 문제가 나타난 시각과 [로그](LOGRULE.md)를 확인하세요. 장치가 정상이어도 긴급 음소거와 **OUT** 음소거는 그대로 유지됩니다. 무음이나 마이크의 물리 음소거만으로 재연결하지 않습니다.

Windows can report many property changes while a microphone remains connected. In 4.5.6, metadata notifications and repeated values leave a healthy input running. A confirmed change to the selected input's default format or system effects setting, or a stopped stream, can trigger recovery on the same device. Drivers differ in how they report **Voice Clarity** and **Voice focus**.

If reconnects continue, enable **Settings → Audit Mode** and note the time in the [log](LOGRULE.md). Panic and **OUT** mute remain in effect after recovery. Silence and hardware mute alone do not trigger a restart.

- 입력 미터가 멈추면 잠시 기다리세요. 장치 목록 변경 알림이 들어오면 재연결 쿨다운 없이 즉시 재시도합니다.
- 재연결 중에는 저장된 target이 돌아올 때까지 입력을 무음 처리합니다. 다른 마이크로 몰래 바꾸지 않습니다.
- 계속 복구되지 않으면 Audio 탭의 Input 콤보박스를 열고 비활성 `(Reconnect)` 상태가 아닌 실제 저장 마이크 항목을 한 번 선택하세요.
- 문제 신고 시 `%AppData%/DirectPipe/directpipe.log`와 `.prev` 로그를 함께 첨부하세요.

- If the input meter stops, wait briefly. Device-list notifications bypass the reconnect cooldown and retry immediately.
- During reconnect, input stays silent until the saved target returns. DirectPipe does not silently switch to another microphone.
- If it still does not recover, open the Audio tab Input combo and select the real saved-microphone item once, not the disabled `(Reconnect)` status.
- When reporting the issue, attach `%AppData%/DirectPipe/directpipe.log` and `.prev`.

### 모니터 출력이 안 돼요 / No monitor output

1. Output 탭에서 모니터 **장치 선택** 확인 / Check monitor **device selection** in Output tab
2. **Enable** 토글이 켜져 있는지 확인 / Verify **Enable** toggle is on
3. **MON** 버튼이 초록색인지 확인 / Check **MON** button is green
4. 모니터는 별도 shared-mode 오디오 장치를 사용 (Windows: WASAPI, macOS: CoreAudio, Linux: ALSA) — ASIO 모드(Windows)에서도 동작 / Monitor uses a separate shared-mode audio device (Windows: WASAPI, macOS: CoreAudio, Linux: ALSA) — works even with ASIO (Windows)
5. 독점 모드에서는 메인 출력과 다른 모니터 장치를 선택 / In exclusive mode, select a monitor device different from the main output

> 목록에서 사라진 모니터는 약 3초 간격으로 확인합니다. 장치가 목록에는 있지만 반복해서 열리지 않으면 3→10→20→30초로 재시도 간격을 늘리고, 자동 재연결 진단은 첫 시도와 매 20번째 시도에 남깁니다. 로그에 초당 여러 번 `Reconnection attempt`가 반복되면 정상 동작이 아닙니다. / A missing monitor is checked about every 3 seconds. If it is enumerated but repeatedly cannot be opened, retries back off 3→10→20→30 seconds; automatic reconnect diagnostics are emitted on the first and every twentieth attempt. Multiple `Reconnection attempt` entries per second are not expected.

#### 모니터 출력 무음 (SR 불일치) / Monitor Silent (Sample Rate Mismatch)

메인 오디오 장치와 모니터 장치의 샘플레이트가 다르면 모니터 출력이 무음이 됩니다. 알림이 표시됩니다.

If the main audio device and monitor device have different sample rates, monitor output will be silent. A notification is shown.

해결 방법 / Solution:
1. **Windows**: 사운드 설정 → 모니터 장치 → 속성 → 고급 → 기본 형식을 메인 SR과 동일하게 변경 / Sound Settings → Monitor device → Properties → Advanced → Change default format to match main SR
2. **macOS**: Audio MIDI Setup → 모니터 장치 → 포맷을 메인 SR과 동일하게 / Audio MIDI Setup → Match monitor format to main SR
3. 또는 메인 SR을 모니터 장치에 맞추기 / Or match main SR to monitor device

> DirectPipe에서 모니터 장치의 시스템 기본 SR을 직접 변경할 수는 없습니다 (shared-mode 장치 제한).
> DirectPipe cannot change the monitor device's system default SR directly (shared-mode device limitation).

### 플러그인 오류 후 소리가 나지 않아요 / Output muted after a plugin error

**Plugin error: output muted**가 표시되면 체인에서 문제 플러그인을 제거하세요. DirectPipe는 처리 오류를 감지하면 출력을 음소거합니다. 장치를 다시 연결해도 이 보호 상태는 해제되지 않습니다.

If DirectPipe displays **Plugin error: output muted**, remove the faulty plugin from the chain. DirectPipe silences the output after a detected processing error. Reconnecting the audio device alone does not clear this state.

### 플러그인 스캔이 오래 걸려요 / Plugin scan takes long

- **Cancel Scan**으로 중단하면 마지막 완료 목록을 유지합니다. / **Cancel Scan** stops scanning and keeps the last completed list.
- 전체 검사는 각 스캐너의 진행 기록이 5분 동안 갱신되지 않으면 중단됩니다. 증분 검사와 폴더·파일별 검사는 시도당 5분이 제한입니다. / A full scan stops if a worker makes no checkpoint progress for five minutes. Incremental, folder and single-file scans have a five-minute limit per attempt.
- 충돌한 모듈은 다음 증분 검사에서 파일이 그대로면 건너뜁니다. **Skipped files**에서 직접 다시 시도할 수 있습니다. / Incremental scans skip unchanged modules with a recorded crash. Use **Skipped files** to retry one.
- 로그 / Log: Windows `%AppData%/DirectPipe/scanner-log.txt`, macOS `~/Library/Application Support/DirectPipe/scanner-log.txt`, Linux `~/.config/DirectPipe/scanner-log.txt`

### DirectPipe Receiver에서 끊김 / Receiver audio crackling

현재 본체와 Receiver는 최대 8개를 독립 연결합니다. 기존 필터·프리셋·Buffer
설정은 유지됩니다. `Connected (v1)`은 구형 방식이므로 Receiver 하나만 사용하세요.
`Receiver limit`이면 사용하지 않는 Receiver 필터를 제거·언로드하거나 해당 호스트 앱을 종료하면 자동으로 다시 연결합니다. 편집 창만 닫아서는 슬롯이 해제되지 않습니다.
`Connecting...`은 본체의 첫 오디오 처리를 기다리는 상태일 수 있습니다(패닉 뮤트 포함).
한 수신기의 정지·복귀는 다른 수신기를 막지 않으며, 넘친 큐는 복귀할 때 비웁니다.

Current host/Receiver pairs support eight independent connections. `Connected
(v1)` retains the old single-reader restriction. At `Receiver limit`, unload an
unused Receiver filter or close its host app; closing only the editor does not release a slot. The waiting connection retries automatically. `Connecting...`
can mean waiting for the host's first audio block, including while panic-muted.

**Trimmed frames**는 송수신 속도 차이로 큐에 쌓인 오디오를 줄이기 위해 Receiver가 건너뛴 프레임 수입니다. **Dropped frames**와 별도로 집계합니다. / **Trimmed frames** counts frames the Receiver skips to correct queue growth from clock drift. It is tracked separately from **Dropped frames**.

각 Receiver 편집창에서 현재 연결의 **Dropped frames**(큐가 넘쳐 송신 측에서 버린 프레임 수)와 **Short buffers**(재생 시작 뒤 요청을 다 채우지 못한 콜백 수)를 확인할 수 있습니다. 연결이 바뀌면 다시 집계합니다. 구형 v1 연결의 Dropped frames는 `N/A`입니다.

Each Receiver editor shows **Dropped frames**, the frames discarded by the producer when this reader's queue filled, and **Short buffers**, the playback callbacks that received fewer frames than requested. Counts restart on reconnection. Dropped frames shows `N/A` with the legacy v1 transport.

1. Receiver 플러그인 GUI에서 **Buffer** 한 단계 올리기 / Increase **Buffer** one step in Receiver plugin GUI
2. DirectPipe와 OBS **샘플레이트 동일하게** 맞추기 (48000Hz 권장) / Match DirectPipe and OBS **sample rates** (48000Hz recommended)
3. CPU 사용량 확인 / Check CPU usage

### 오류가 발생했는데 팝업이 없어요 / No error popup

- 하단 **상태 바** 확인 — 알림이 잠시 표시됨 (빨강/주황/보라) / Check bottom **status bar** — notifications appear briefly (red/orange/purple)
- **Settings 탭** → 로그 뷰어에서 전체 이벤트 기록 확인 / **Settings tab** → check full event log in log viewer
- **Export Log**로 로그 저장 후 문제 신고 / Save log with **Export Log** for bug reports

### 내 목소리가 두 번 들려요 (에코) / I hear myself twice (echo)

모니터 출력을 스피커로 재생하면 마이크가 스피커 소리를 다시 수음하여 **에코/피드백 루프**가 발생합니다.

Playing monitor output through speakers creates an **echo/feedback loop** as the mic picks up the speaker sound.

**해결 방법 / Solutions:**

| 원인 / Cause | 해결 / Solution |
|---|---|
| 모니터 + 스피커 동시 사용 / Monitor + speaker together | 모니터는 반드시 **헤드폰**으로 사용 (스피커 X) / Always use **headphones** for monitor (not speakers) |
| Discord에서 "내 목소리 듣기" 활성화 / Discord "hear myself" enabled | Discord 음성 설정 → "내 목소리를 되돌려 듣기" 끄기 / Discord voice settings → disable "echo my audio" |
| OS 마이크 루프백 활성화 / OS mic loopback enabled | **Windows**: 사운드 설정 → 마이크 속성 → "수신 대기" 탭 → 체크 해제 / Sound → mic properties → "Listen" tab → uncheck. **macOS**: 해당 없음 / N/A |
| 가상 케이블 출력이 DirectPipe 입력에 연결 / Virtual cable output connected to DirectPipe input | Audio 탭 Input이 **실제 마이크**인지 확인 (가상 케이블 출력이 아님) / Verify Audio tab Input is your **real mic** (not virtual cable output) |
| OBS 모니터링 활성화 / OBS monitoring enabled | OBS 오디오 소스 → 고급 오디오 속성 → 오디오 모니터링 → "끄기" / OBS audio source → Advanced Audio Properties → Audio Monitoring → "Off" |

> **핵심 원칙**: DirectPipe의 모니터 출력은 **자기 목소리 확인용**입니다. 반드시 **헤드폰/이어폰**으로만 사용하세요. 스피커로 모니터하면 피드백이 발생합니다.
>
> **Key principle**: DirectPipe's monitor output is for **self-monitoring only**. Always use **headphones/earbuds**. Speaker monitoring causes feedback.

### OBS에서 DirectPipe Receiver가 목록에 안 보여요 / DirectPipe Receiver not showing in OBS

1. Receiver 플러그인이 올바른 VST2 폴더에 있는지 확인 / Verify Receiver plugin is in the correct VST2 folder:
   - **Windows**: `C:\Program Files\VSTPlugins\` (권장), `C:\Program Files\Common Files\VST2\`, `C:\Program Files\Steinberg\VstPlugins\`
   - **macOS**: `~/Library/Audio/Plug-Ins/VST/`
   - **Linux**: `~/.vst/` 또는 / or `/usr/lib/vst/`
2. OBS를 **완전히 종료 후 재시작** (트레이에서도 종료) / **Fully restart OBS** (close from tray too)
3. OBS의 **비트** 확인 — DirectPipe Receiver는 **64비트** 플러그인. 32비트 OBS에서는 안 보임 / Check OBS **bitness** — Receiver is a **64-bit** plugin. Won't appear in 32-bit OBS
4. 그래도 안 보이면: OBS → 도구 → 설정 → VST 플러그인 경로에 플러그인이 있는 폴더 추가 / If still missing: OBS → Tools → Settings → add the plugin folder to VST plugin paths

### DirectPipe Receiver가 "Disconnected"로 표시돼요 / Receiver shows "Disconnected"

1. **DirectPipe가 실행 중**인지 확인 (시스템 트레이/메뉴 바 아이콘)
2. DirectPipe 하단의 **VST** 버튼이 **초록색**(IPC ON)인지 확인
3. OBS의 VST 필터에서 **"DirectPipe Receiver"**가 선택되어 있는지 확인
4. DirectPipe를 **먼저 실행**한 뒤 OBS를 시작하면 자동 연결됨
5. OBS가 먼저 실행된 경우: Receiver의 background connection worker가 약 100ms마다 연결 가능 여부를 확인합니다. DirectPipe 실행 후 잠시 대기

1. Check **DirectPipe is running** (system tray / menu bar icon)
2. Check the **VST** button at bottom of DirectPipe is **green** (IPC ON)
3. Verify **"DirectPipe Receiver"** is selected in OBS VST filter
4. Start **DirectPipe first**, then OBS — auto-connects
5. If OBS started first: the Receiver background connection worker checks about every 100ms; just wait after launching DirectPipe

### DirectPipe 종료/크래시 시 각 출력의 동작 / What happens when DirectPipe closes or crashes

| 출력 / Output | DirectPipe 종료 시 / When DirectPipe closes | 복구 방법 / Recovery |
|---|---|---|
| **Main OUT** (가상 케이블 → Discord) | Discord 마이크 즉시 무음 (가상 케이블에 오디오 전송 중단) / Discord mic goes silent immediately (audio to virtual cable stops) | DirectPipe 재시작 → 자동 복구 / Restart DirectPipe → auto-recovery |
| **VST** (IPC → OBS Receiver) | DirectPipe Receiver가 연결 해제 감지 → **부드러운 페이드아웃** (64 샘플) → 무음 → "Disconnected" 표시 / Receiver detects disconnect → **smooth fadeout** (64 samples) → silence → "Disconnected" | DirectPipe 재시작 + IPC 켜기 → 자동 재연결 / Restart DirectPipe + enable IPC → auto-reconnect |
| **MON** (모니터 → 헤드폰 / Monitor → Headphones) | 즉시 무음 (오디오 콜백 중단) / Immediate silence (audio callback stops) | DirectPipe 재시작 → 자동 복구 / Restart DirectPipe → auto-recovery |
| **REC** (WAV 녹음 / WAV Recording) | 정상 종료 시 대기 중인 데이터를 쓰고 WAV를 닫습니다. 강제 종료·충돌·쓰기 오류가 발생하면 파일 끝이나 헤더가 불완전할 수 있습니다. / During normal shutdown the recorder drains its queue and closes the WAV. A forced exit, crash, or write error can leave audio or the header incomplete. | 녹음 폴더에서 파일을 확인하고 재시작 후 수동 녹음 시작 / Check the file in the recording folder and start a new recording after restart |

> **OBS Receiver 자동 재연결**: DirectPipe를 다시 시작하면 DirectPipe Receiver의 background worker가 약 100ms마다 공유 메모리 연결을 확인합니다. DirectPipe에서 IPC를 켜면(VST 버튼 초록) 자동으로 재연결됩니다 — OBS를 재시작할 필요 없음.
>
> **OBS Receiver auto-reconnect**: After restarting DirectPipe, the Receiver background worker checks shared memory about every 100ms. Once IPC is enabled (VST button green), it reconnects automatically — no need to restart OBS.

> **Discord 자동 복구**: DirectPipe가 재시작되면 가상 케이블로의 오디오 출력이 자동으로 재개됩니다. Discord에서 별도 조작 없이 마이크가 다시 작동합니다.
>
> **Discord auto-recovery**: When DirectPipe restarts, audio output to the virtual cable resumes automatically. Microphone works again in Discord without any action.

---

## 설정 파일 위치 / Config File Locations

설정 파일의 기본 경로는 플랫폼에 따라 다릅니다. 아래 표에서 `<CONFIG>`는 다음과 같습니다:
- **Windows**: `%AppData%/DirectPipe/`
- **macOS**: `~/Library/Application Support/DirectPipe/`
- **Linux**: `~/.config/DirectPipe/`

Config file base path varies by platform. `<CONFIG>` below refers to the paths listed above.

| 파일 / File | 경로 / Path |
|---|---|
| 기본 설정 / Main settings | `<CONFIG>/settings.dppreset` |
| 종료 복구 설정 / Shutdown recovery settings | `<CONFIG>/settings.shutdown-recovery.json` (종료 또는 오디오 정지·미준비 상태에서 완전 chain과 병합할 수 없을 때 보존하는 비플러그인 설정; 전체 저장은 준비 후 재개 / non-plugin recovery settings when shutdown or stopped/unprepared audio cannot safely merge with a complete chain; full saving resumes after preparation) |
| 프리셋 슬롯 / Preset slots | `<CONFIG>/Slots/` |
| 플러그인 캐시 / Plugin cache | `<CONFIG>/plugin-cache.xml` |
| 검색 폴더 변경 사항 / Scan folder overrides (4.5.4) | `<CONFIG>/plugin-folders.xml` |
| 스캐너 로그 / Scanner log | `<CONFIG>/scanner-log.txt` |
| 기본 녹음 폴더 / Default recording folder | `Documents/DirectPipe Recordings/` · Output에서 변경 가능 / Configurable in Output |
| 포터블 모드 / Portable mode | `./config/` (실행 파일 옆 `portable.flag` 필요 / requires `portable.flag` next to executable) |

---

## 관련 문서 / Related Documentation

- [Quick Start](QUICKSTART.md) — USB 마이크 5분 설정 가이드 / 5-minute USB mic setup guide
- [Architecture](ARCHITECTURE.md) — 시스템 설계 / System design
- [Build Guide](BUILDING.md) — 소스 빌드 방법 / Build from source
- [Control API](CONTROL_API.md) — WebSocket / HTTP API 레퍼런스
- [Stream Deck Guide](STREAMDECK_GUIDE.md) — Stream Deck 플러그인 상세
