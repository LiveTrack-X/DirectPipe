# DirectPipe 4.5.3

Status: Local checks complete. Platform validation pending. / 로컬 검사 완료, 플랫폼별 검증 진행 중

The host and Receiver builds use 4.5.3. The Stream Deck manifest uses 4.5.3.0.

본체와 Receiver의 버전은 4.5.3이며 Stream Deck 매니페스트 버전은 4.5.3.0입니다.

## Plugin removal and legacy presets / 플러그인 제거와 구형 프리셋

The Windows Release suite passed all 872 tests. After adding cancellation on shutdown, the rebuilt host passed 158 related tests, including a new check that closing the chain reaps a stalled scanner. Together the two runs covered all 873 registered tests with no failures or skips. The two removal tests and two scanner cancellation and shutdown tests each passed ten consecutive runs. Stream Deck passed 29 separate tests.

Windows Release 전체 검사 872건이 통과했습니다. 종료 시 검사 취소 처리를 추가하고 다시 빌드한 뒤, 멈춘 스캐너의 종료를 확인하는 새 검사를 포함해 관련 검사 158건이 통과했습니다. 두 실행의 중복을 제외하면 등록된 873건이 모두 통과했으며 실패와 건너뜀은 없었습니다. 제거 관련 2건과 검사 취소·종료 관련 2건은 각각 10회 연속 통과했습니다. Stream Deck 29건은 별도 검사입니다.

- **Removal / 제거** — Tests deferred confirmation for both the row X and the toolbar Remove button. After reordering two identically named filters, only the selected instance was removed. Cancelling or replacing the graph with one that reused the node ID left the chain intact.
  행의 X와 하단 Remove에서 확인을 보류한 채 같은 이름의 필터 두 개를 재정렬했습니다. 처음 선택한 항목만 제거됐고, 취소하거나 같은 노드 ID를 쓰는 새 그래프로 교체한 경우에는 체인이 유지됐습니다.
- **Presets / 프리셋** — Slot recall and active-slot import both failed before the fix when only a second copy of the Receiver was indexed. Both restored the original VST2 DLL after the fix, preserving bypass and the saved file. Full preset import also restored an unindexed VST3 bundle. Missing files, blocked paths and mismatched classes left the current chain intact.
  원본 대신 다른 폴더의 Receiver만 스캔된 상태에서 슬롯 불러오기와 활성 슬롯 가져오기가 모두 실패하는 현상을 재현했습니다. 수정 후 두 경로 모두 원본 VST2 DLL을 복원하고 바이패스와 원본 파일을 유지했습니다. 전체 프리셋에서도 목록에 없는 VST3 번들을 복원했습니다. 원본이 없거나 차단됐거나 클래스가 다르면 현재 체인을 유지했습니다.
- **DPWIM** — In temporary folders, the single-file scanner identified both the bundle and the internal Windows binary of 0.3.4 and local 0.3.5. Each result preserved the exact requested path and the previous scanner log. Live mixer operation remains unverified.
  임시 폴더에서 DPWIM 0.3.4와 개발 중인 0.3.5의 번들 및 내부 Windows 바이너리를 각각 확인했습니다. 네 경우 모두 요청한 경로와 기존 스캔 로그를 유지했습니다. 실제 믹서 동작은 별도 검증 대상입니다.

## Stabilization checks / 안정화 검증

The totals below describe the stabilization run before the separate DPWIM 0.3.5 upgrade test was added. They do not include that later test. / 아래 수치는 DPWIM 0.3.5 설치본으로의 업데이트 검사를 추가하기 전에 실행한 안정화 검사 기록입니다. 이후 추가된 검사는 이 집계에 포함되지 않습니다.

The Windows Release suite passed 856 of 862 tests with six skips and zero failures. After isolating the Windows test mutexes, pumping the JUCE message queue in the dispatch test and supplying the optional fixtures, all 104 selected tests passed on the rebuilt binaries. This covered every earlier skip. All 862 distinct cases passed across both runs. Stream Deck passed 29 separate tests.

Windows Release 전체 검사에서 856건 통과, 6건 건너뜀, 실패 0건을 확인했습니다. 테스트용 잠금과 메시지 큐를 준비하고 선택 테스트 자료를 추가한 뒤 재빌드했습니다. 이전에 건너뛴 6건을 포함해 재검사 104건이 모두 통과했습니다. 두 실행의 중복을 제외하면 등록된 862건이 모두 통과했습니다. Stream Deck 검사 29건은 별도입니다.

- **VST** — VST 폴더 두 개에 등록된 네 항목은 한 폴더가 끊겨도 일반·전체 검사 모두에서 유지됐습니다. 두 폴더가 모두 끊겨도 기존 목록 파일은 바뀌지 않았습니다. 재연결 후 네 식별자가 일치했고, 폴더 하나를 직접 제거하면 두 항목만 남았습니다. 충돌 없이 실패한 테스트 모듈은 파일 변경 없이 다음 일반 검사에서 복구됐습니다. Two isolated folders contained four Receiver entries. Incremental and full scans retained all four with one folder offline. Losing both folders preserved the previous file byte for byte. Reconnecting restored all four identities. Explicitly removing a folder left two entries. A test module that initially returned no classes loaded on the next incremental scan with its binary unchanged.
- **프리셋 / Presets** — 실제 Receiver를 다른 폴더로 이동하고 동기·비동기 복원을 확인했습니다. 같은 ID의 후보가 여럿일 때는 현재 체인과 원본 프리셋을 유지했습니다. Both load paths restored a relocated Receiver and preserved the active chain and original preset when the match was ambiguous.
- **WAV** — 실제 인코더에 쓰기·헤더·동기화 오류를 주입했습니다. 데이터 쓰기 실패 사례에서 이전에 기록한 1초 분량을 다시 읽었습니다. 물리 디스크를 가득 채우는 실험은 하지 않았습니다. Tests injected write, header and flush failures into the WAV encoder's output. The data-write failure case retained one readable second. A physical disk was not filled.
- **Receiver** — 4.5.2에서 저장한 음소거 두 상태와 버퍼 다섯 단계의 조합을 4.5.3에서 복원했습니다. VST2 10건과 VST3 10건이 모두 통과했습니다. Both rebuilt wrappers restored all 20 states captured from 4.5.2. Buffer-only restores retained mute and malformed settings left both parameters unchanged.

### Additional compatibility checks / 추가 호환성 검사

- GForm VST2 1.2 and 3.1 kept both output channels. DPWIM installation passed with the pinned 0.3.4 archive and the online installer in temporary directories. RNNoise processed speech and noise at eight rates from 8 to 192 kHz.
- GForm VST2 1.2와 3.1에서 양쪽 출력 채널이 유지됐습니다. 임시 폴더에서 DPWIM 0.3.4 ZIP과 온라인 설치 경로를 검증했습니다. RNNoise로 8~192 kHz의 샘플레이트 8종에서 음성·잡음 입력을 처리했습니다.

The concurrent control test delivered 400 distinct events from four threads exactly once on the message thread. Both that test and the Windows multi-instance lock test passed 20 consecutive iterations. The lock test uses process-specific mutex names to avoid interfering with a running host.

제어 스레드 네 개가 보낸 이벤트 400개를 메시지 스레드에서 하나씩 중복 없이 받았습니다. 이 검사와 Windows 중복 실행 제어권 검사는 각각 20회 연속 통과했습니다. 실행 중인 앱과 충돌하지 않도록 잠금 검사에만 테스트 프로세스별 이름을 사용했습니다.

These checks used isolated Windows processes. Real OBS or DAW project reloads, device playback and long listening sessions remain unverified.

격리된 Windows 환경에서 검사했습니다. 실제 OBS·DAW 프로젝트 복원, 장치 재생과 장시간 청취는 별도 검증이 필요합니다.

## Separate DPWIM installer checks / 별도 DPWIM 설치 검사

A later Windows run passed 20 offline checks. The upgrade test used the published 0.3.4 VST3 ZIP and a local 0.3.5 ZIP with simulated GitHub responses. It verified the new managed copy, the unchanged 0.3.4 binary and a repeat check without another download. The targeted scan test covered both the VST3 bundle and the Windows binary path. These tests overlap the earlier suite and are counted separately.

이후 Windows에서 오프라인 검사 20건이 통과했습니다. GitHub 응답만 모의하고 공개 0.3.4와 개발 0.3.5의 실제 VST3 ZIP으로 새 버전 설치, 기존 파일 보존, 재확인 시 중복 다운로드 방지를 검증했습니다. 전용 스캔 검사에서는 번들 경로와 내부 Windows 바이너리 경로를 모두 확인했습니다. 앞선 안정화 검사와 겹치는 항목이 있어 두 건수를 합산하지 않습니다.

The tests used temporary folders. They did not publish DPWIM, update a user's installation or switch a live chain. / 임시 폴더에서 검사했습니다. DPWIM 공개 배포, 사용자 설치본 갱신, 실행 중인 체인 교체는 이 검사에 포함되지 않습니다.

## Initial version checks / 최초 버전 변경 검증

On 2026-12-13 the Windows Release build passed 40 focused compatibility tests and the Stream Deck suite passed 29 tests. Scanning the 4.5.2 and 4.5.3 Receiver builds returned matching VST2 and VST3 identifiers. All three VST3 class IDs matched.

2026-12-13 Windows Release 빌드에서 호환성 검사 40건과 Stream Deck 테스트 29건이 통과했습니다. Receiver 4.5.2와 4.5.3의 VST2·VST3 식별자와 VST3 클래스 ID 3개가 모두 일치했습니다.

[4.5.2 release verification / 4.5.2 공개 버전 검증 기록](RELEASE_4_5_2.md)
