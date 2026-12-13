## DirectPipe v4.5.4

**Prerelease / 시험판** · [Stable release / 안정판](https://github.com/LiveTrack-X/DirectPipe/releases/latest)

### 한국어

**오디오 인터페이스 연결 복구를 위한 시험판입니다.** 설치 전에 설정을 백업하세요. 자동 업데이트로는 배포되지 않습니다.

- 헤드셋 마이크에서 다채널 인터페이스로 전환하면 스테레오 모드에서 입력 1·2번을 요청합니다. 모노 모드에서 선택한 입력은 출력 장치가 끊기거나 다시 연결돼도 유지합니다.
- 저장한 인터페이스를 나중에 연결해도 프리셋의 채널과 캡처 설정을 복원합니다. 드라이버가 선택한 모노 채널을 열지 못하면 경고합니다. 정지된 장치는 스트림 재시작을 확인한 뒤 복구를 알립니다.
- ASIO 전환, 모노·스테레오 출력 전환, 출력 None 해제와 모니터의 최초 샘플레이트 설정을 개선했습니다.
- 4.5.2 이후 추가된 VST 전체 스캔 병렬 처리, 프리셋 복구, Windows ZIP 업데이트 개선도 포함합니다.

**Apple Silicon Mac**에서는 `DirectPipe-v4.5.4-macOS.dmg`을 받으세요. **Input**에서 인터페이스를 선택하세요. 마이크 한 개는 **Input capture → Mono (single channel)**을 선택한 뒤 **Input Ch**에서 실제 연결한 단자를 고르세요. 입력 미터와 재연결 후 선택 상태를 확인해 주세요.

macOS 패키지는 임시 서명되며 Apple 공증을 받지 않았습니다. Windows 패키지에는 신뢰된 인증서 서명이 없습니다. 실제 M4 Mac mini와 Audient iD4 조합의 녹음·청취 검증은 남아 있습니다.

### English

**This preview focuses on audio interface switching and recovery.** Back up settings before testing. It is a manual download.

- Switching from a headset mic to a multichannel interface requests inputs 1–2 in pair mode. Reconnecting an output preserves the selected mono microphone.
- Restore saved channels and capture mode even when the interface connects later. Warn on a rejected mono selection and check that a stopped stream has restarted before reporting recovery.
- Improve ASIO switching, mono and stereo output changes, returning from None, and the initial monitor sample rate.
- Includes parallel full VST scanning, preset recovery and Windows ZIP updater improvements since 4.5.2.

For **Apple Silicon**, download `DirectPipe-v4.5.4-macOS.dmg`. Select the interface under **Input**. For one microphone, select **Input capture → Mono (single channel)** and choose the connected socket under **Input Ch**. Check the meter and the selected channel after reconnecting.

The macOS package uses ad-hoc signing without Apple notarization. Windows binaries lack a trusted publisher signature. Recording and listening on a physical M4 Mac mini with an Audient iD4 remain unverified.

### Downloads / 다운로드

| Platform | File |
| --- | --- |
| macOS · Apple Silicon & Intel | `DirectPipe-v4.5.4-macOS.dmg` |
| Windows x64 | `DirectPipe-v4.5.4-Windows.zip` |
| Linux x64 | `DirectPipe-v4.5.4-Linux.tar.gz` |
| Stream Deck 4.5.4.0 | `com.directpipe.directpipe.streamDeckPlugin` |
| SHA-256 | `checksums.sha256` |

[Verification / 검증 기록](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/RELEASE_4_5_4.md) · [Changes since 4.5.2 / 전체 변경](https://github.com/LiveTrack-X/DirectPipe/compare/v4.5.2...v4.5.4)
