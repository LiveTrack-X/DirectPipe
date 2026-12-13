## DirectPipe v4.5.4

### 한국어

**오디오 인터페이스를 바꿀 때 마이크 입력이 열리지 않던 문제를 수정했습니다.** M4 Mac mini에서 EarPods를 쓰다가 Audient iD4를 입력으로 선택할 수 없었던 사용자가 이번 버전에서 정상 작동을 확인했습니다.

- **입력 전환** — 스테레오 모드에서는 다채널 인터페이스의 입력 1·2번을 엽니다. 모노 모드에서는 출력 장치를 다시 연결해도 선택한 마이크 채널을 유지합니다.
- **프리셋과 장치 복구** — 인터페이스를 나중에 연결해도 저장한 입력 모드와 채널을 복원합니다. 모노 채널을 열 수 없으면 경고하고, 스트림이 실제로 재시작됐는지 확인한 뒤 복구를 알립니다.
- **VST 전체 스캔** — 검사 대상이 32개 이상이면 스캐너 두 개가 나눠 처리합니다. 스캔을 취소해도 마지막으로 완료한 목록을 유지합니다.
- **Windows** — ASIO 장치 전환을 개선했습니다. 4.5.4 업데이터는 외부 PowerShell 모듈 설정과의 충돌을 줄이기 위해 .NET으로 ZIP 압축을 풉니다.
- **녹음과 Receiver** — WAV 저장에 실패하면 녹음을 멈추고 부분 파일 경로를 표시합니다. Receiver에서 버퍼 설정만 복원할 때는 현재 음소거 상태를 유지합니다.

**업데이트 안내** · 기존 4.5.4 설치본과 파일이 같아 재설치할 필요가 없습니다. 이전 버전은 설치된 업데이터로 처음 갱신합니다. Windows에서 ZIP 압축 해제가 실패하면 [복구 안내](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md)를 참고하세요. Windows에서 본체를 직접 교체했다면 **Settings → Update Receiver...**에서 Receiver도 확인하세요. macOS와 Linux에서는 패키지에 포함된 Receiver를 직접 복사하세요.

**Mac에서 마이크 한 개를 사용하는 경우** · **Input**에서 인터페이스를 선택하고 **Input capture → Mono (single channel)**을 고른 뒤 **Input Ch**에서 마이크를 연결한 단자를 선택하세요.

### English

**Fixed a failure to open microphone input when switching audio interfaces.** The user who reported the issue on an M4 Mac mini confirmed that switching from EarPods to an Audient iD4 now works.

- **Input switching** — Pair mode requests inputs 1 and 2 on a multichannel interface. Mono mode keeps the selected microphone channel when you reconnect the output device.
- **Presets and recovery** — DirectPipe restores the saved input mode and channels even if the interface connects later. It warns if a mono channel cannot open and checks that the stream has restarted before reporting recovery.
- **Full VST scans** — Two scanners share the work when at least 32 modules need inspection. Cancelling a scan keeps the last completed list.
- **Windows** — Improved ASIO device switching. The 4.5.4 updater extracts ZIP files with .NET to avoid conflicts with inherited PowerShell modules.
- **Recording and Receiver** — A WAV write failure stops recording and shows the partial file path. Restoring only the Receiver buffer setting preserves the current mute state.

**Upgrading** · If you already have 4.5.4, the files are identical and you can skip reinstalling. Older versions use their own updater for the first upgrade. If Windows ZIP extraction fails, see [update recovery](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md). After a manual Windows upgrade, check **Settings → Update Receiver...**. On macOS and Linux, copy the Receiver from the package manually.

**Using one mic on a Mac** · Select your interface under **Input**, choose **Input capture → Mono (single channel)** and set **Input Ch** to the socket your microphone uses.

### VirusTotal

정식 전환 후 배포 패키지 4개와 Windows ZIP 안의 본체·Receiver VST2·VST3를 각각 검사했습니다. 아래 분모는 검사를 완료한 엔진 수입니다. 미지원·실패·시간 초과는 제외했습니다. 무탐지가 안전을 보장하지는 않습니다.

After promotion to stable, we checked the four packages and three individual Windows binaries. The denominator counts engines that returned a verdict. Unsupported files, failures and timeouts are excluded. Zero detections do not guarantee safety.

| File / 파일 | Detections / 탐지 | Unsupported / 미지원 | Failures / 실패 | Timeouts / 시간 초과 | Report / 보고서 |
| --- | ---: | ---: | ---: | ---: | --- |
| Windows ZIP | **0/65** | 6 | 1 | 1 | [VirusTotal](https://www.virustotal.com/gui/file/3021a8e08482cb1047c6b28220d723ce47d80adf8117e182bc1df134a6af8b30) |
| Windows host EXE | **0/67** | 4 | 0 | 2 | [VirusTotal](https://www.virustotal.com/gui/file/4f0b27a06b66e9fc1bcdf6025b744e24d8cd7da013792a97f0e48c29c3324434) |
| Receiver VST2 DLL | **0/69** | 4 | 0 | 0 | [VirusTotal](https://www.virustotal.com/gui/file/ad7a8fc1dc32a29ff47c1ad55e44f3b1ff523f2ff09a6bd771612af1c0fd38c6) |
| Receiver VST3 | **0/66** | 4 | 0 | 3 | [VirusTotal](https://www.virustotal.com/gui/file/9e72d0a7c7747fa3ba4915658109a21707d803af973f5936f31390abccfd0a44) |
| macOS DMG | **0/61** | 12 | 0 | 0 | [VirusTotal](https://www.virustotal.com/gui/file/077654d728dbcff01aa4a4c15a4128575a763831101d2c5d621b3377c9c328c8) |
| Linux tar.gz | **0/49** | 10 | 1 | 13 | [VirusTotal](https://www.virustotal.com/gui/file/66df224e2cb6b45d8d8354eb281d3b2ac48023df6f2a7c07de219392f51d1724) |
| Stream Deck | **0/65** | 8 | 0 | 0 | [VirusTotal](https://www.virustotal.com/gui/file/ad3df44787afde501167e8dedfc797f6e146b80278d7f8d977be68a0949718fe) |

검사 시각과 SHA-256 / Analysis times and SHA-256 · [Markdown](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/virustotal-report.md) · [JSON](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/virustotal-report.json)

### Downloads / 다운로드

| Platform | File |
| --- | --- |
| Windows x64 | [DirectPipe-v4.5.4-Windows.zip](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/DirectPipe-v4.5.4-Windows.zip) |
| macOS · Apple Silicon & Intel · Beta | [DirectPipe-v4.5.4-macOS.dmg](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/DirectPipe-v4.5.4-macOS.dmg) |
| Linux x64 · Experimental | [DirectPipe-v4.5.4-Linux.tar.gz](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/DirectPipe-v4.5.4-Linux.tar.gz) |
| Stream Deck 4.5.4.0 | [com.directpipe.directpipe.streamDeckPlugin](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/com.directpipe.directpipe.streamDeckPlugin) |
| SHA-256 | [checksums.sha256](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/checksums.sha256) |

Linux 배포본에는 `GLIBC_2.38`과 `GLIBCXX_3.4.32`가 필요합니다. Windows 파일은 미서명입니다. macOS 앱은 임시 서명되었으며 Apple 공증을 받지 않았습니다.

Linux binaries require `GLIBC_2.38` and `GLIBCXX_3.4.32`. Windows binaries are unsigned. The macOS app uses ad-hoc signing without Apple notarization.

[Verification / 검증 기록](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/RELEASE_4_5_4.md) · [Changes since 4.5.2 / 전체 변경](https://github.com/LiveTrack-X/DirectPipe/compare/v4.5.2...v4.5.4)
