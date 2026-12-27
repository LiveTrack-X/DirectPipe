## DirectPipe v4.5.5

[Windows ZIP](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-Windows.zip) · [macOS DMG](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-macOS.dmg) · [Linux](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/DirectPipe-v4.5.5-Linux.tar.gz) · [Stream Deck](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/com.directpipe.directpipe.streamDeckPlugin) · [SHA-256](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.5/checksums.sha256)

### 한국어

- **설정 보호** — Windows에서 `.\DirectPipe.exe --recovery-safe-mode`로 실행하면 기존 설정을 보존한 채 별도의 빈 체인을 음소거로 엽니다. 플러그인이 누락되면 **Load temporarily**로 나머지 체인을 열고 **Save Temp As**로 별도 저장할 수 있습니다. 활성 슬롯이 없어도 기존 슬롯 A를 덮어쓰지 않습니다.
- **NoiseRemover (DSP)** — 새로 추가하면 Simple 화면의 Auto가 배경 소음을 추적합니다. 일정한 잡음은 **Learn → Start Learning**을 누르고 말하지 않은 채 원하는 만큼 기다린 다음 **Finish Learning**을 누르세요. Advanced에서 감쇠량, 민감도, 추적 속도, 음성·순간음 보호와 주파수 범위를 조절할 수 있습니다. **Noise Only**를 누르는 동안 제거된 소리가 방송·녹음에도 전달됩니다.
- **Windows 업데이트** — 운영체제와 버전에 맞는 공식 패키지만 선택하고, 체크섬이 중복되면 설치를 중단합니다. 앱이 빠르게 종료될 때 설치가 중단되는 문제를 수정했습니다. 자동 재시작 후 시작 완료를 최대 3분간 기다립니다. 4.5.5로 처음 업데이트할 때는 기존 버전의 업데이터가 실행됩니다. 실패하면 [Windows 복구 안내](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md)를 참고하세요.
- **Stream Deck 4.5.5.0** — Stream Deck 7.1 이상이 필요하고 내장 Node.js 24를 사용합니다. Mac에서는 macOS 13 이상이 필요합니다.

### English

- **Settings protection** — On Windows, launch the host with `--recovery-safe-mode` to open a separate, muted session without plug-ins. If a plug-in is missing, use **Load temporarily** and **Save Temp As** to keep a separate preset. Starting without an active slot now preserves slot A.
- **NoiseRemover (DSP)** — New instances open in Simple with Auto tracking. For steady noise, choose **Learn → Start Learning**, stay quiet and select **Finish Learning** when ready. There is no time limit. Advanced adds live metering, sensitivity, adaptive speed, voice and transient protection, and frequency limits. Holding **Noise Only** sends the removed signal to live outputs and recordings.
- **Windows updates** — DirectPipe selects the exact official package for your platform and version and rejects ambiguous checksums. The updater handles a fast shutdown and waits up to three minutes for startup confirmation after automatic restart. The first update to 4.5.5 still uses the updater in your installed version. See the [Windows recovery guide](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md) if it fails.
- **Stream Deck 4.5.5.0** — Requires Stream Deck 7.1 or later and uses its Node.js 24 runtime. Mac users need macOS 13 or later.
