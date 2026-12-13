# DirectPipe 4.5.4

Status: Prerelease / 시험판

This release targets device routing and stream recovery. The host and Receiver
use 4.5.4 and the Stream Deck package uses 4.5.4.0. The previous 4.5.3 draft
predates these changes. The stable updater remains on the public stable channel.

장치 전환과 오디오 스트림 복구를 개선한 시험판입니다. 본체와 Receiver는 4.5.4,
Stream Deck은 4.5.4.0입니다. 미공개 4.5.3 초안에는 이번 수정이 포함되지 않습니다.
안정판 자동 업데이트는 기존 채널을 유지합니다.

## Published prerelease / 공개 시험판

[Download 4.5.4 / 시험판 다운로드](https://github.com/LiveTrack-X/DirectPipe/releases/tag/v4.5.4) · [Source / 소스](https://github.com/LiveTrack-X/DirectPipe/commit/e1099622f558f38bfa15d9fca9b6619754471b80) · [Platform CI / 플랫폼 검사](https://github.com/LiveTrack-X/DirectPipe/actions/runs/49120908388) · [SHA-256](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/checksums.sha256)

The release is marked as a prerelease. GitHub Latest still pointed to 4.5.2
at publication. The updater compares the installed numeric version with
Latest. A subsequent stable build must have a version above 4.5.4 to be offered
automatically to preview users.

이 시험판을 공개한 직후 GitHub 최신 안정판은 4.5.2였습니다. 자동 업데이트는
최신 안정판과 설치 버전을 비교합니다. 시험판 사용자에게 자동으로 안내하려면
다음 안정판의 버전이 4.5.4보다 높아야 합니다.

| 4.5.4 checks / 검사 | Passed / 통과 | Skipped / 생략 | Failed / 실패 |
| --- | ---: | ---: | ---: |
| Windows Release, local serial / 로컬 순차 | 901 | 0 | 0 |
| Windows CI | 897 | 4 | 0 |
| macOS CI | 766 | 41 | 0 |
| Linux CI | 766 | 41 | 0 |
| Stream Deck | 29 | 0 | 0 |
| API parser | 9 | 0 | 0 |

All 13 device-routing tests passed on all three CI platforms. macOS also
passed 25 fresh-process driver snapshot restores. The Windows CI skips
require optional audio, DPWIM and GForm fixtures covered locally. A first
parallel Windows run failed once while preparing an older VST3 file for the
short-path Receiver test. It passed five isolated reruns and the full serial
run. The cause remains undetermined.

새 장치 전환 검사 13개는 세 플랫폼에서 모두 통과했습니다. macOS의 드라이버
복원은 새 프로세스에서 25회 통과했습니다. Windows CI의 생략 항목 4개는 로컬에서
별도 자료로 확인했습니다. 첫 Windows 병렬 실행에서 구형 VST3 테스트 파일 생성이
한 번 실패했습니다. 단독 5회와 전체 순차 검사에서는 통과했으며 원인은 미확정입니다.

The public page and all five assets were fetched without authentication.
The four packages matched the CI payloads and the published SHA-256 list.
The Windows ZIP host matched the isolated API test executable. The packaged
Receiver restored ten 4.5.2 states in each Windows format. The macOS runner
verified arm64 and x86_64 for the app, VST2, VST3 and AU, mounted the DMG and
compared the files. Linux ELF payloads and all ten Stream Deck action IDs
were checked. Windows binaries are unsigned. macOS uses ad-hoc signing
without Apple notarization. This prerelease has no VirusTotal report.

인증 없이 공개 페이지와 파일 5개를 다운로드했습니다. 패키지 4개의 해시를 CI 결과와
공개 SHA-256 목록에 대조했습니다. Windows ZIP 본체는 API 검사를 거친 실행 파일과
일치했고, Receiver는 VST2와 VST3에서 4.5.2 설정을 각각 10개 복원했습니다.
macOS에서 앱과 VST2·VST3·AU의 arm64 및 x86_64 구성을 확인하고 DMG를 마운트해
파일을 대조했습니다. Linux 실행 파일과 Stream Deck 액션 식별자 10개도 확인했습니다.
Windows는 미서명이며 macOS는 임시 서명으로 Apple 공증을 받지 않았습니다.
이번 시험판에는 VirusTotal 보고서가 없습니다.

## Routing regression history / 장치 전환 회귀 검사 이력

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
