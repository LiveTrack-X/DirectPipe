# DirectPipe 4.5.4

Status: Published stable 4.5.4 / 정식 릴리스

The host and Receiver use 4.5.4. The Stream Deck package uses 4.5.4.0.
This release includes the changes from the unpublished 4.5.3 draft.

본체와 Receiver는 4.5.4, Stream Deck은 4.5.4.0입니다.
미공개 4.5.3 초안의 변경 사항도 포함합니다.

## Stable release / 정식 배포

[Download 4.5.4 / 정식판 다운로드](https://github.com/LiveTrack-X/DirectPipe/releases/tag/v4.5.4) · [Source / 소스](https://github.com/LiveTrack-X/DirectPipe/commit/e1099622f558f38bfa15d9fca9b6619754471b80) · [Platform CI / 플랫폼 검사](https://github.com/LiveTrack-X/DirectPipe/actions/runs/49120908388) · [SHA-256](https://github.com/LiveTrack-X/DirectPipe/releases/download/v4.5.4/checksums.sha256)

GitHub Latest moved from 4.5.2 to 4.5.4. The release kept the same tag,
builds and checksums as the preview. DirectPipe checks for a higher version,
so users who installed 4.5.4 earlier need no further update.

GitHub 최신 안정판을 4.5.2에서 4.5.4로 변경했습니다. 먼저 공개한 빌드의 태그와
파일, 체크섬을 그대로 유지했습니다. DirectPipe는 더 높은 버전만 안내하므로
이미 4.5.4를 설치했다면 다시 설치할 필요가 없습니다.

## Software checks / 소프트웨어 검사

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

The public page and all seven assets, including both reports, were fetched without authentication.
The four packages matched the CI payloads and the published SHA-256 list.
The Windows ZIP host matched the isolated API test executable. The packaged
Receiver restored ten 4.5.2 states in each Windows format. The macOS runner
verified arm64 and x86_64 for the app, VST2, VST3 and AU, mounted the DMG and
compared the files. Linux ELF payloads and all ten Stream Deck action IDs
were checked. Windows binaries are unsigned. macOS uses ad-hoc signing
without Apple notarization. The five original assets retained their IDs and SHA-256 hashes.

인증 없이 공개 페이지와 보고서 두 개를 포함한 파일 7개를 다운로드했습니다.
패키지 4개의 해시를 CI 결과와
공개 SHA-256 목록에 대조했습니다. Windows ZIP 본체는 API 검사를 거친 실행 파일과
일치했고, Receiver는 VST2와 VST3에서 4.5.2 설정을 각각 10개 복원했습니다.
macOS에서 앱과 VST2·VST3·AU의 arm64 및 x86_64 구성을 확인하고 DMG를 마운트해
파일을 대조했습니다. Linux 실행 파일과 Stream Deck 액션 식별자 10개도 확인했습니다.
Windows는 미서명이며 macOS는 임시 서명으로 Apple 공증을 받지 않았습니다.
기존 파일 5개의 ID와 SHA-256은 그대로 유지했습니다.

## Publication and scans / 공개 및 검사 순서

GitHub Latest selected v4.5.4 at 2026-12-13 14:57 UTC. The public API and
download page resolved to the same release. The exact-file scan check ran
**after** promotion, out of order with the [release checklist](BUILDING.md).
The two reports were added separately. The updater's original
`checksums.sha256` still covers the four installable packages. The two
report digests are recorded below.

2026년 12월 13일 23:57(한국 시간)에 정식판으로 전환한 뒤 공개 API와 다운로드
페이지에서 v4.5.4를 확인했습니다. [릴리스 절차](BUILDING.md)와 달리 이번에는
정식 전환 후 최종 파일을 검사하고 보고서 두 개를 추가했습니다. 업데이터가 사용하는
기존 `checksums.sha256`에는 설치 패키지 4개의 해시를 유지했습니다.
두 보고서의 SHA-256은 아래에 따로 기록했습니다.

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

- `virustotal-report.json` · `ff7b41525d56e8089e0e8070c0d7568d200cce7ec7e4b780d430af495023ca7e`
- `virustotal-report.md` · `85f6834f4c2aa3272c198e3389d2636548878c2decb0b4445b9db8f2e6b4d874`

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

The reporter confirmed that the Audient iD4 now works as the input after
switching from EarPods on an M4 Mac mini. Separate checks remain for
recording and listening quality, the selected socket after USB reconnection
and mono or stereo presets restored before the interface connects.

M4 Mac mini에서 EarPods를 쓰다가 Audient iD4를 입력으로 선택하지 못했던
제보자가 이번 버전에서 입력이 정상 작동한다고 확인했습니다. 녹음·청취 품질,
USB 재연결 후의 물리 단자 선택, 인터페이스를 나중에 연결했을 때의 모노·스테레오
프리셋 복원은 별도로 확인해야 합니다.
