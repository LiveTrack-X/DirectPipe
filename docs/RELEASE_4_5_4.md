# DirectPipe 4.5.4

Status: Prerelease / 시험판

This release targets device routing and stream recovery. The host and Receiver
use 4.5.4 and the Stream Deck package uses 4.5.4.0. The previous 4.5.3 draft
predates these changes. The stable updater remains on the public stable channel.

장치 전환과 오디오 스트림 복구를 개선한 시험판입니다. 본체와 Receiver는 4.5.4,
Stream Deck은 4.5.4.0입니다. 미공개 4.5.3 초안에는 이번 수정이 포함되지 않습니다.
안정판 자동 업데이트는 기존 채널을 유지합니다.

## Coverage / 검증 범위

Before the version bump, the routing changes passed all 901 local Windows Release
cases, including 22 additions. All 16 original simulated routing cases passed.
Nine switches from a native mono mic to a four-input interface recovered the
first pair with the selected output at 48 kHz and 128 frames. These software
checks do not establish recording quality or hardware compatibility.

버전 변경 직전 Windows Release 로컬 검사 901개가 모두 통과했습니다. 추가된 검사
22개와 기존 모의 장치 시나리오 16개를 확인했습니다. 1채널 마이크에서 4채널
인터페이스로 9회 전환해 48 kHz, 128프레임과 출력 선택을 유지하면서 입력 1·2번을
복원했습니다. 실제 기기의 녹음 품질과 호환성은 별도 확인이 필요합니다.

## Hardware checks / 실기기 확인

On an M4 Mac mini with EarPods and an Audient iD4, check input switching,
the selected physical socket, meters and recording after reconnecting both
devices. Verify mono and stereo presets with the interface connected late.

M4 Mac mini에 EarPods와 Audient iD4를 연결하고 입력 전환, 선택한 물리 단자,
재연결 후 미터와 녹음을 확인합니다. 인터페이스를 나중에 연결하는 경우에도
모노 및 스테레오 프리셋이 정확히 복원되는지 확인합니다.
