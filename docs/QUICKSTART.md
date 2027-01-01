# Quick Start: USB 마이크 설정 가이드 / USB Mic Setup Guide

> **DirectPipe 4.5.4** · [검증 기록 / Release checks](RELEASE_4_5_4.md)
>
> Receiver를 사용한다면 본체와 같은 버전으로 맞추세요. Windows에서는 **Settings → Update Receiver...**에서 설치본을 확인하고, macOS·Linux에서는 다운로드한 패키지에서 Receiver를 직접 복사합니다.
>
> If you use the Receiver, match its version to the host. On Windows, check installed copies under **Settings → Update Receiver...**. On macOS and Linux, copy the Receiver from the downloaded package.

> USB 마이크 사용자를 위한 5분 온보딩 가이드. 자세한 내용은 [User Guide](USER_GUIDE.md) 참조.
>
> 5-minute onboarding guide for USB mic users. See [User Guide](USER_GUIDE.md) for details.

> **1~3단계에서 마이크와 효과를 설정합니다.** Discord/OBS로 보내려면 4단계, 헤드폰으로 들으려면 5단계까지 진행하세요.
>
> **Steps 1–3 set up your mic and effects.** Use step 4 for Discord or OBS and step 5 to listen on headphones.

---

## 1. 다운로드 & 실행 / Download & Launch

[최신 릴리즈 다운로드 / Download latest release](https://github.com/LiveTrack-X/DirectPipe/releases/latest) → 플랫폼별 파일 다운로드 / Download for your platform:

| 플랫폼 / Platform | 파일 / File | 실행 / Run |
|---|---|---|
| Windows | `.zip` → 압축 해제 → `DirectPipe.exe` | Unzip → Run `.exe` |
| macOS (beta) | `.dmg` → `DirectPipe.app`을 Applications로 드래그 | Drag `.app` to Applications |
| Linux (experimental) | `.tar.gz` → 압축 해제 → `DirectPipe` 바이너리 | Extract → Run `./DirectPipe` |

> **Windows**: 현재 신뢰된 코드 서명 인증서가 없어 Windows 패키지는 unsigned이며 SmartScreen/브라우저 평판 경고가 나타날 수 있습니다. 공식 GitHub Release에서만 받고 ZIP을 `checksums.sha256`과 대조하세요. 디지털 서명이 있는 빌드는 상태가 `Valid`인지도 확인하고, 손상되거나 유효하지 않은 서명은 실행하지 마세요.
> DirectPipe currently has no trusted Windows code-signing certificate, so Windows packages are unsigned and may trigger browser/SmartScreen reputation warnings. Download only from the official GitHub Release and verify the ZIP against `checksums.sha256`. If a signature is present, also require it to be `Valid`.
>
> **macOS** — 앱은 임시 서명되었으며 Apple 공증을 받지 않았습니다. 공식 DMG의 SHA-256을 확인하세요. / The app is ad-hoc signed and has no Apple notarization. Verify the official DMG against `checksums.sha256`. [Gatekeeper 안내 / Opening the app](PLATFORM_GUIDE.md#gatekeeper-보안-경고--security-warning)
>
> **Linux** — [실행 환경 / Runtime requirements](PLATFORM_GUIDE.md#linux-experimental) · 실행 권한이 없으면 / If needed, run `chmod +x DirectPipe`.

---

## 2. USB 마이크 선택 / Select Your USB Mic

1. 오른쪽 **Audio** 탭 → **Driver** 선택 / Right panel **Audio** tab → Select **Driver**:
   - Windows: `Windows Audio` (기본값, 권장 / default, recommended)
   - macOS: `CoreAudio`
   - Linux: `ALSA` 또는 / or `JACK`
2. **Input**: USB 마이크 선택 (예: `Microphone (Blue Yeti)`) / Select your USB mic
3. 왼쪽 **INPUT** 미터가 움직이면 마이크 인식 성공 / If the left **INPUT** meter moves, mic is working

**오디오 인터페이스에 마이크 한 개를 연결했다면** **Input capture → Mono (single channel)**을 선택하고 **Input Ch**에서 마이크를 꽂은 단자를 고르세요. 입력 미터에서는 L만 움직여도 정상이며, 효과 체인에는 같은 신호가 L/R 양쪽으로 전달됩니다. **Channel Mode**는 그대로 두세요.

**For a single mic on an audio interface**, choose **Input capture → Mono (single channel)**, then select the physical socket under **Input Ch**. Only L moves on the input meter. The mic feeds both channels before effects. Leave **Channel Mode** as it is.

기본 **Stereo pair (existing)** 모드로 1채널 마이크에서 다채널 인터페이스로 전환하면 1·2번 입력을 요청합니다. / In the default **Stereo pair (existing)** mode, switching from a one-channel mic to a multichannel interface requests inputs 1 and 2.

Windows의 **Keep Windows mic level at 100**은 기본 꺼짐인 별도 옵션이며,
지원 입력의 시스템 전체 레벨에 영향을 줍니다. 자동으로 켜지지 않습니다.
지원 범위와 한계는 [Windows 마이크 레벨 안내](USER_GUIDE.md#windows-mic-level-hold)를
확인하세요. / The optional system-wide Windows mic-level hold defaults off.

> **왜 Driver를 선택하나요?** DirectPipe는 운영체제의 오디오 시스템(드라이버)을 통해 마이크에 접근합니다. 대부분의 경우 기본값이 자동 선택되어 있으니, Input에서 마이크만 고르면 됩니다.
>
> **Why select a Driver?** DirectPipe accesses your mic through your OS audio system (driver). In most cases the default is already selected — just pick your mic from the Input dropdown.
>
> 드라이버별 상세 비교: [플랫폼 가이드 — 오디오 드라이버](PLATFORM_GUIDE.md#오디오-드라이버--audio-drivers)

```
Audio 탭 / Audio Tab
┌──────────────────────────────┐
│ Driver: [Windows Audio     ] │  ← Windows 기본값 / Windows default
│         [CoreAudio         ] │  ← macOS
│         [ALSA / JACK       ] │  ← Linux
│ Input:  [Blue Yeti         ] │  ← USB 마이크 선택 / Select your mic
│ Output: [CABLE Input       ] │  ← 4단계에서 설정 / Set in Step 4
│ SR: 48000  BS: 256           │
└──────────────────────────────┘
```

---

## 3. [Auto] 클릭 — 바로 차이를 들어보세요! / Click [Auto] — Hear the Difference!

> **VST 플러그인을 몰라도 괜찮습니다!** [Auto] 버튼 하나로 기본적인 마이크 보정이 즉시 적용됩니다. 더 세밀한 조정은 VST 플러그인으로.
>
> **Don't know what VST plugins are? No problem!** The [Auto] button handles essential mic correction instantly. Fine-tune further with VST plugins.

1. 왼쪽 상단 입력 게인 옆의 **[Auto]** 버튼 클릭 / Click the **[Auto]** button next to the input gain slider (top-left)
2. **Auto** 슬롯의 기본 구성은 다음 세 가지입니다. 이전에 저장한 Auto 슬롯이 있으면 그 설정을 불러옵니다. / The **Auto** slot starts with these three processors. A saved Auto slot recalls your own settings.
   - **Filter** — 에어컨 소음, 마이크 진동 같은 저주파 잡음을 제거합니다 / Removes low-frequency noise like AC hum and mic rumble
   - **Noise Removal** — AI가 배경 잡음을 억제합니다. 8-192 kHz는 내부 48 kHz 변환으로 처리하며, 체인에서 실제 동작 상태를 확인하세요 / Suppresses background noise using native 48 kHz or internal conversion at supported rates
   - **Auto Gain** — 음량을 자동 조절합니다 (작으면 올리고 크면 줄임) / Auto-levels your volume (boosts quiet, tames loud)

> **적용한 효과를 들어보려면** 헤드폰을 연결하고 5단계에서 모니터를 설정하세요. Discord/OBS로 보내려면 아래 4단계를 진행하세요.
>
> **To hear the effects**, connect headphones and set up monitoring in step 5. To send the signal to Discord or OBS, continue to step 4.

> 각 프로세서를 클릭하면 세부 파라미터를 조정할 수 있습니다. 우클릭 → Reset to Defaults로 기본값 복원.
> Click each processor to adjust parameters. Right-click → Reset to Defaults to restore defaults.

---

## 4. 출력 경로 선택 (Discord/OBS로 보내기) / Choose Output Path (Send to Discord/OBS)

> **왜 이 단계가 필요한가요?** DirectPipe는 마이크 소리를 처리하지만, 처리된 소리를 Discord나 OBS 같은 다른 앱에서 사용하려면 "출력 경로"를 설정해야 합니다. 혼자 녹음만 한다면 이 단계를 건너뛰어도 됩니다.
>
> **Why is this step needed?** DirectPipe processes your mic audio, but to use it in other apps like Discord or OBS, you need to set up an "output path." If you only want to record locally, you can skip this step.

사용 목적에 따라 아래에서 **해당하는 것만** 설정하세요. / Set up only what you need:

### Discord / Zoom 사용자 (가상 오디오 케이블 필요) / Discord / Zoom Users (Virtual Audio Cable)

> **가상 오디오 케이블이란?** DirectPipe의 출력을 다른 앱에서 마이크처럼 인식하게 해주는 소프트웨어입니다. 한 번 설치하면 계속 사용할 수 있습니다.
>
> **What is a virtual audio cable?** It's software that makes DirectPipe's output appear as a microphone to other apps. Install once and it works permanently.

가상 오디오 케이블 설치 / Install a virtual audio cable:

| 플랫폼 / Platform | 소프트웨어 / Software | 비고 / Notes |
|---|---|---|
| Windows | [VB-Audio Virtual Cable](https://vb-audio.com/Cable/) (무료 / free) | 설치 후 **PC 재부팅** / **Reboot** after install |
| macOS | [BlackHole](https://existential.audio/blackhole/) (무료 / free) 또는 / or [Loopback](https://rogueamoeba.com/loopback/) (유료 / paid) | BlackHole 2ch 권장 / BlackHole 2ch recommended |
| Linux | [PipeWire](https://pipewire.org/) (내장 / built-in) 또는 / or JACK 라우팅 / routing | PipeWire가 최신 배포판 기본 / PipeWire default on modern distros |

설정 / Setup:

1. DirectPipe **Audio** 탭 → **Output**: 가상 케이블 입력 선택 / Select virtual cable input as Output
   - Windows: `CABLE Input (VB-Audio Virtual Cable)`
   - macOS: `BlackHole 2ch`
   - Linux: PipeWire/JACK 가상 장치 / virtual device
2. Discord/Zoom 음성 설정 → 마이크: 가상 케이블 출력 선택 / Set virtual cable output as mic in Discord/Zoom
   - Windows: `CABLE Output (VB-Audio Virtual Cable)`
   - macOS: `BlackHole 2ch`
   - Linux: PipeWire/JACK 해당 장치 / corresponding device

> 상세 내용: [사용자 가이드 — 가상 케이블과 Receiver 선택](USER_GUIDE.md#가상-케이블-vs-directpipe-receiver-선택-가이드--virtual-cable-vs-directpipe-receiver-which-to-use)

```
USB 마이크 → DirectPipe → 가상 케이블 / Virtual Cable
                                 ↓
               Discord/Zoom ← 가상 케이블 출력 / Virtual Cable Output (마이크로 인식 / recognized as mic)
```

### OBS 사용자 (가상 케이블 불필요) / OBS Users (No Virtual Cable)

> **왜 OBS는 가상 케이블이 필요 없나요?** DirectPipe에 포함된 Receiver 플러그인이 OBS 안에서 직접 오디오를 수신하기 때문입니다. 실제 지연은 장치·버퍼·플러그인 설정에 따라 달라집니다.
>
> **Why no virtual cable for OBS?** The included Receiver plugin receives audio directly inside OBS. Actual latency depends on devices, buffers and plugins.

1. Receiver 플러그인을 VST2 폴더에 복사 / Copy Receiver plugin to VST2 folder:
   - Windows: `DirectPipe Receiver.dll` → `C:\Program Files\VSTPlugins\`
   - macOS: `DirectPipe Receiver.vst` → `~/Library/Audio/Plug-Ins/VST/`
   - Linux: `libDirectPipe Receiver.so` → `/usr/lib/vst/` 또는 / or `~/.vst/`
2. DirectPipe 하단 **VST** 버튼 클릭 (초록색 = IPC ON) / Click **VST** button at bottom (green = ON)
3. OBS → 오디오 소스 → 필터 → VST 2.x → **DirectPipe Receiver** 선택 / Select in OBS VST filter

4. DirectPipe와 OBS의 샘플레이트를 같게 설정하고 Receiver 연결 상태를 확인합니다.
   / Match the host and OBS sample rates and check the Receiver connection status.

본체와 Receiver가 모두 독립 수신을 지원하면(4.4.0부터) 같은 처리 음성을 최대 8곳에서 받을 수 있습니다.
`Connected (v1)`이 표시되면 기존 단일 수신 연결이므로 해당 연결에는 Receiver 하나만 사용하세요.
Windows의 기존 Receiver는 **Settings > Update Receiver...**에서 경로·버전을 확인하고
갱신할 수 있습니다. 사용 중인 OBS는 직접 종료한 뒤 **Retry**, 또는 **Later**를 선택합니다.
/ When both DirectPipe and Receiver support independent connections (introduced in 4.4.0),
up to eight Receivers can receive the same processed audio. If the editor shows `Connected (v1)`, use only one Receiver on that legacy connection.
Windows **Settings > Update Receiver...** previews existing copies; close OBS
manually before **Retry**, or choose **Later**. Online upkeep follows public releases.

4.5.2부터 새 Receiver는 **Medium**(1024프레임)으로 시작하며 기존 프로젝트를 열면 저장한 버퍼를 복원합니다.
48 kHz에서 Medium의 보고 지연은 21.33 ms이며 DirectPipe의 DSP 지연에 추가됩니다.
/ Since 4.5.2, new Receivers start at **Medium** (1,024 frames). Opening an existing project restores its saved buffer choice. At 48 kHz, Medium adds 21.33 ms of reported buffering to DirectPipe’s DSP latency.

> 플랫폼별 Receiver 설치 경로 상세: [플랫폼 가이드 — Receiver 설치](PLATFORM_GUIDE.md#receiver-설치--receiver-installation)

```
USB 마이크 → DirectPipe
      ↓ IPC (공유 메모리 / shared memory)
OBS [DirectPipe Receiver] → 방송/녹화 / stream/record
```

### 둘 다 사용 (권장) / Both (Recommended)

Discord는 VB-Cable로, OBS는 DirectPipe Receiver로 보내면 **각 앱의 마이크를 독립 제어** 가능.

Send Discord via VB-Cable, OBS via DirectPipe Receiver — **independently control each app's mic**.

---

## 5. 헤드폰 모니터 설정 / Monitor with Headphones

자기 목소리에 이펙트가 적용된 소리를 실시간으로 확인할 수 있습니다. [Auto] 버튼을 눌렀다면, 여기서 그 차이를 직접 들어보세요!

Hear your processed voice in real-time through headphones. If you clicked [Auto], this is where you hear the difference!

1. **Output** 탭 → **Monitor** 섹션 / **Output** tab → **Monitor** section
2. **Device**: 헤드폰/이어폰 장치 선택 / Select your headphone device
3. **Enable** 토글 ON / Toggle ON
4. 상태가 **Active** (초록색)이면 정상 / Green **Active** = working

> 반드시 **헤드폰/이어폰**으로만 모니터하세요. 스피커로 모니터하면 피드백(하울링)이 발생합니다.
> **왜?** 마이크가 스피커 소리를 다시 수음하면서 소리가 무한 반복됩니다.
>
> Always monitor with **headphones/earbuds only**. Speaker monitoring causes feedback.
> **Why?** The mic picks up the speaker output and creates an infinite sound loop.

---

## 6. VST 플러그인 직접 추가 (고급) / Add VST Plugins (Advanced)

> 이미 VST 플러그인(음향 효과 소프트웨어)을 사용하고 있거나, [Auto] 외에 추가 이펙트를 적용하고 싶다면 이 단계를 진행하세요.
>
> If you already use VST plugins (audio effect software), or want to add effects beyond [Auto], follow this step.

1. **"Scan..."** 클릭 → VST 플러그인 자동 스캔 (처음 한 번만) / Click "Scan..." to find plugins (once)
2. **"+ Add Plugin"** 클릭 → 목록에서 선택 / Click "+ Add Plugin" → select from list
3. **Edit** 버튼으로 플러그인 GUI 열기 / Click **Edit** to open plugin GUI

> [Auto]와 VST 플러그인은 같은 체인에 혼합 사용 가능합니다. 예: [Auto] + 추가 EQ.
> Auto and VST plugins can be mixed in the same chain. Example: [Auto] + additional EQ.

<details>
<summary><b>무료 VST 플러그인 추천 / Recommended Free VST Plugins</b></summary>

| 플러그인 / Plugin | 용도 / Purpose | 링크 / Link |
|---|---|---|
| **RNNoise** | AI 노이즈 제거 / AI noise removal | [다운로드 / Download](https://github.com/werman/noise-suppression-for-voice) |
| **ReaPlugs** | EQ, 컴프레서, 게이트 / EQ, compressor, gate | [다운로드 / Download](https://www.reaper.fm/reaplugs/) |
| **TDR Nova** | 다이나믹 EQ / Dynamic EQ | [다운로드 / Download](https://www.tokyodawn.net/tdr-nova/) |

> 모두 무료, 64-bit VST2/VST3. / All free, 64-bit VST2/VST3.
</details>

---

## 7. 프리셋 저장 / Save a Preset

현재 플러그인 체인 설정을 저장해두면 다음에 즉시 불러올 수 있습니다. 상황별로 다른 설정을 만들어두고 한 번에 전환하세요.

Save your current plugin chain to load instantly next time. Create different setups for different situations and switch with one click.

- 왼쪽 슬롯 버튼 **A** 클릭 → 현재 체인이 A 슬롯에 저장 / Click slot **A** → saves current chain
- **우클릭** → **Rename** → 이름 지정 (예: "게임", "통화") / Right-click → **Rename** (e.g., "Game", "Chat")
- 슬롯 **B~E**에 다른 설정 저장 → 원클릭으로 전환 / Save different setups to B-E → one-click switch

```
[A|게임]  [B|통화]  [C|노래]  [ D ]  [ E ]
  Game     Chat     Sing    empty   empty
```

---

## 완료! / Done!

DirectPipe가 시스템 트레이에 상주합니다. X 버튼은 종료가 아닌 **트레이 최소화**입니다.

DirectPipe stays in the system tray (Windows/Linux) or menu bar (macOS). The X button **minimizes to tray**, not quit.

| 동작 / Action | 방법 / How |
|---|---|
| 창 복원 / Restore | 트레이 아이콘 더블클릭 (macOS: 메뉴 바 아이콘 클릭) / Double-click tray icon (macOS: click menu bar icon) |
| 패닉 뮤트 / Panic Mute | 트레이 우클릭 → "Panic Mute" 체크/해제 / Right-click tray → check/uncheck "Panic Mute" |
| 완전 종료 / Quit | 트레이 우클릭 → "Quit DirectPipe" (macOS: 메뉴 바 아이콘 → Quit) / Right-click tray → "Quit DirectPipe" |

---

## 다음 단계 / Next Steps

| 하고 싶은 것 / What you want | 참조 / Reference |
|---|---|
| 단축키로 제어 / Control via hotkeys | [User Guide — 키보드 단축키](USER_GUIDE.md#키보드-단축키--keyboard-shortcuts) |
| Stream Deck 연동 / Stream Deck setup | [Stream Deck Guide](STREAMDECK_GUIDE.md) |
| MIDI 컨트롤러 매핑 / MIDI controller mapping | [User Guide — MIDI 제어](USER_GUIDE.md#midi-제어--midi-control) |
| HTTP/WebSocket API 연동 / API integration | [Control API Reference](CONTROL_API.md) |
| ASIO 저지연 설정 (Windows) / ASIO low-latency (Windows) | [User Guide — 드라이버 선택](USER_GUIDE.md#드라이버-선택-가이드--driver-selection-guide) |
| 소리 안 남 / No audio | [User Guide — 문제 해결](USER_GUIDE.md#문제-해결--troubleshooting) |

**+ Add Plugin → Built-in**에서 **LiveTrack RNNoise** 또는 Windows x64용 **DPWIM (Windows Input Mixer)**을 고르세요. **Edit**으로 바로 설정할 수 있습니다. 기본 Auto 체인은 그대로입니다. [사용법](DPWIM_WINDOWS_SETUP.md).

Select an effect in **+ Add Plugin → Built-in**, then **Edit**. Both bundled effects are manual choices. Auto keeps its original defaults.
