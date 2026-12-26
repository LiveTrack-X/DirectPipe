## DirectPipe v4.5.5

[Windows ZIP](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-Windows.zip) · [Windows Recovery](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-Recovery.exe) · [macOS DMG](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-macOS.dmg) · [Linux](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-Linux.tar.gz) · [Stream Deck](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/com.directpipe.directpipe.streamDeckPlugin) · [SHA-256](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/checksums.sha256)

### 한국어

**Windows에서 앱이 열리지 않아도 AppData를 지우지 않고 복구할 수 있습니다.** ZIP에 포함된 `DirectPipe Recovery.exe`를 실행하세요. 복구 도구만 따로 받았다면 `DirectPipe-Recovery.exe`를 기존 `DirectPipe.exe`와 같은 폴더에 놓으세요. 앱에서는 **Settings → Recovery...**로 열 수 있습니다. 본체만 업데이트했다면 **Install and Open**으로 동봉 도구를 설치하세요. 안전 모드와 설정 복원에는 4.5.5 이상이 필요합니다. 구버전은 **Repair DirectPipe Only**로 본체부터 복구하세요.

- **복구와 설정 보호** — 플러그인을 끈 별도 환경에서 음소거로 시작하거나, 시작 설정을 복원하거나, 본체만 다시 설치할 수 있습니다. 복원·재설치 전에는 트레이에서 본체를 종료하세요. 플러그인이 누락된 경우 **Load temporarily**로 나머지 체인을 열고 **Save Temp As**로 별도 저장할 수 있습니다.
- **NoiseRemover (DSP)** — 새로 추가하면 Simple 화면의 Auto가 배경 소음을 추적합니다. 일정한 잡음은 **Learn → Start Learning**을 누르고 말하지 않은 채 원하는 만큼 기다린 다음 **Finish Learning**을 누르세요. Advanced에서 감쇠량, 민감도, 추적 속도, 음성·순간음 보호와 주파수 범위를 조절할 수 있습니다. **Noise Only**를 누르는 동안 제거된 소리가 방송·녹음에도 전달됩니다.
- **Windows 업데이트** — 운영체제와 버전에 맞는 공식 패키지만 선택하고, 체크섬이 중복되면 설치를 중단합니다. 앱이 빠르게 종료될 때 설치가 중단되는 문제를 수정하고 자동 재시작까지 진행 상황을 표시합니다. 4.5.5로 처음 업데이트할 때는 기존 버전의 업데이터가 실행됩니다. 실패하면 [Windows 복구 안내](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md)를 참고하세요.
- **Stream Deck 4.5.5.0** — Stream Deck 7.1 이상이 필요하고 내장 Node.js 24를 사용합니다. Mac에서는 macOS 13 이상이 필요합니다.

### English

**Recover a Windows installation without deleting AppData, even when the app will not start.** Run `DirectPipe Recovery.exe` from the ZIP or place the standalone `DirectPipe-Recovery.exe` beside your existing `DirectPipe.exe`. Open **Settings → Recovery...** in the app. After a host-only update, choose **Install and Open** if prompted. Muted startup and settings restore need 4.5.5 or later. For an older host, choose **Repair DirectPipe Only** first.

- **Recovery and settings** — Start muted in an isolated session without plug-ins, restore startup settings or repair just the host. Quit the host from the tray before restoring or repairing. If plug-ins are missing, use **Load temporarily** to open the rest of the chain and **Save Temp As** to keep a separate preset.
- **NoiseRemover (DSP)** — New instances open in Simple with Auto tracking. For steady noise, choose **Learn → Start Learning**, stay quiet and select **Finish Learning** when ready. There is no time limit. Advanced adds live metering, sensitivity, adaptive speed, voice and transient protection, and frequency limits. Holding **Noise Only** sends the removed signal to live outputs and recordings.
- **Windows updates** — DirectPipe selects the exact official package for your platform and version and rejects ambiguous checksums. Fixed an installation failure on fast shutdown and added progress through automatic restart. The first update to 4.5.5 still uses the updater in your installed version. See the [Windows recovery guide](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md) if it fails.
- **Stream Deck 4.5.5.0** — Requires Stream Deck 7.1 or later and uses its Node.js 24 runtime. Mac users need macOS 13 or later.
