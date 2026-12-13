## DirectPipe v4.5.3

[English](#english) · [한국어](#한국어)

### English

#### Changes

- **Faster full VST scans.** DirectPipe divides 32 or more eligible modules between two scanner processes. Each scanner reuses its crash marker. If a module crashes during inspection, the affected worker can skip it and resume its own part of the scan.
- **More reliable presets.** A saved plugin takes priority at its original path. A moved plugin can be restored from a single matching installation by format and class ID. For older path-only presets, DirectPipe can inspect the original file even when it is missing from the scan list. Ambiguous matches leave the current chain in place.
- **Safer removal.** The row X and **Remove** button follow the selected instance if the list is reordered. A late confirmation cannot remove a replacement with the same name.
- **Recording and Receiver.** WAV write or flush failures stop recording and show the partial file path. A buffer-only Receiver restore keeps the current mute setting. Malformed settings leave both values unchanged. Receiver diagnostics show frames trimmed for clock drift.
- **Stream Deck.** Version 4.5.3.0 updates `ws` to 8.23.2 for [GHSA-37g9-w4hg-h9qr](https://github.com/advisories/GHSA-37g9-w4hg-h9qr).

#### Scanning and recovery

DirectPipe remembers scan folders and keeps entries from temporarily disconnected drives. **Cancel Scan** preserves the last completed list. Use **Skipped files** to retry one file or **Clear Cache & Rescan** to check the full library. Back up your presets before moving plugins. If several copies match, select the intended installation and save the preset again.

#### Upgrade and compatibility

- Update the host and Receiver together. After a host-only or manual upgrade, check **Settings → Update Receiver...**. The installed updater performs the first upgrade. From 4.5.3 onward, Windows ZIP extraction uses .NET directly to avoid conflicts with inherited PowerShell modules.
- On Windows, **Add Plugin → Install DPWIM / Check for Updates...** manages the separate DPWIM VST3. **Open Plugin List** scans the installed folder. Existing instances and Auto stay unchanged. To switch versions, add the new instance, check its settings and save your preset.
- Auto still uses Filter, RNNoise and Auto Gain. Add **NoiseRemover (DSP)** manually under **Add Plugin → Built-in**.

#### Verification and limitations

All 873 Windows Release checks passed locally with the optional fixtures. The final Windows ZIP restored 20 Receiver states saved in 4.5.2 across VST2 and VST3. All 29 Stream Deck tests passed. Both full and production-only npm audits reported zero findings at build time.

[Platform CI](https://github.com/LiveTrack-X/DirectPipe/actions/runs/49080064218) tested the [release source](https://github.com/LiveTrack-X/DirectPipe/commit/5bd0a272ae739da0bff956690355b41f22951639). The Windows API smoke test ran the same executable included in the ZIP. Platform and fixture skips are counted separately.

| Platform | Passed | Skipped | Failed |
|---|---:|---:|---:|
| Windows | 869 | 4 | 0 |
| macOS | 738 | 41 | 0 |
| Linux | 738 | 41 | 0 |

On one Windows PC, full scans of 40 test modules took a median of 903 ms with 4.5.2 and 418 ms with 4.5.3 over six alternating runs per version. The test used repeated Receiver copies and matched all 40 identities. Real plugin libraries may perform differently.

**Windows binaries are unsigned. macOS uses ad-hoc signing without notarization.** Real OBS or DAW projects, hardware and extended listening require separate verification.

[Verification record](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/RELEASE_4_5_3.md) · [Windows update recovery](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md)

#### Downloads and checksums

- `DirectPipe-v4.5.3-Windows.zip` — x64 host and Receiver VST2/VST3
- `DirectPipe-v4.5.3-macOS.dmg` — universal arm64/x86_64 app and Receiver VST2/VST3/AU
- `DirectPipe-v4.5.3-Linux.tar.gz` — x86_64 host and Receiver VST2/VST3
- `com.directpipe.directpipe.streamDeckPlugin` — Stream Deck 4.5.3.0

Verify the downloads against `checksums.sha256`. [All changes since 4.5.2](https://github.com/LiveTrack-X/DirectPipe/compare/v4.5.2...v4.5.3)

---

### 한국어

#### 주요 변경 사항

- **VST 전체 검사 속도 개선** — 검사 대상 모듈이 32개 이상이면 스캐너 두 개가 나누어 검사합니다. 각 스캐너는 충돌 추적 파일을 재사용합니다. 검사 중 특정 모듈이 충돌하면 해당 스캐너가 문제 모듈을 건너뛰고 담당 구간의 검사를 재개할 수 있습니다.
- **프리셋 복원 개선** — 저장된 원래 경로를 우선합니다. 플러그인을 옮긴 경우 포맷과 클래스 ID가 일치하는 설치본이 하나면 복원합니다. 경로만 저장된 구형 프리셋도 스캔 목록에 없는 원본 파일을 직접 확인할 수 있습니다. 후보를 특정할 수 없으면 현재 체인을 유지합니다.
- **플러그인 삭제 오류 수정** — 행의 X 또는 하단 **Remove**를 누른 뒤 순서가 바뀌어도 처음 선택한 항목만 삭제합니다. 확인이 늦어져도 같은 이름의 새 항목은 삭제되지 않습니다.
- **녹음과 Receiver** — WAV 쓰기나 디스크 동기화에 실패하면 녹음을 멈추고 부분 파일 경로를 표시합니다. Receiver는 버퍼 설정만 복원할 때 현재 음소거를 유지합니다. 설정이 손상된 경우 두 값 모두 유지합니다. 진단 화면에는 클록 차이를 보정하기 위해 건너뛴 프레임 수가 표시됩니다.
- **Stream Deck** — 4.5.3.0에서 [GHSA-37g9-w4hg-h9qr](https://github.com/advisories/GHSA-37g9-w4hg-h9qr) 대응을 위해 `ws`를 8.23.2로 갱신했습니다.

#### 스캔과 복구

검색 폴더를 기억하며 드라이브 연결이 일시적으로 끊겨도 기존 항목을 유지합니다. **Cancel Scan**을 누르면 마지막으로 완료한 목록이 유지됩니다. 파일 하나만 다시 검사하려면 **Skipped files**, 전체를 검사하려면 **Clear Cache & Rescan**을 사용하세요. 플러그인을 옮기기 전에는 프리셋을 백업하세요. 일치하는 설치본이 여럿이면 원하는 버전을 선택하고 프리셋을 다시 저장하세요.

#### 업데이트 및 호환성

- 본체와 Receiver를 함께 업데이트하세요. 본체만 갱신했거나 수동으로 교체했다면 **Settings → Update Receiver...**에서 Receiver를 확인하세요. 최초 업데이트는 현재 설치된 버전의 업데이터가 실행합니다. 4.5.3부터는 Windows에서 상위 셸의 PowerShell 모듈과 충돌하지 않도록 .NET으로 ZIP을 직접 해제합니다.
- Windows에서 **Add Plugin → Install DPWIM / Check for Updates...**로 별도 DPWIM VST3를 관리합니다. **Open Plugin List**를 누르면 설치 폴더를 검사합니다. 기존 인스턴스와 Auto는 유지됩니다. 새 버전으로 전환하려면 새 인스턴스를 추가하고 설정을 확인한 뒤 프리셋을 저장하세요.
- Auto는 기존 Filter, RNNoise, Auto Gain 구성을 유지합니다. **NoiseRemover (DSP)**는 **Add Plugin → Built-in**에서 수동으로 추가하세요.

#### 검증 결과 및 제한 사항

선택 테스트 자료를 포함한 로컬 Windows Release 검사 873건이 모두 통과했습니다. 최종 Windows ZIP의 Receiver VST2와 VST3에서 4.5.2가 저장한 상태 총 20개를 복원했습니다. Stream Deck 검사 29건이 통과했고, 빌드 시점의 전체·배포용 npm 의존성 검사 결과는 모두 0건이었습니다.

[플랫폼별 CI](https://github.com/LiveTrack-X/DirectPipe/actions/runs/49080064218)에서 [릴리스 소스](https://github.com/LiveTrack-X/DirectPipe/commit/5bd0a272ae739da0bff956690355b41f22951639)를 검사했습니다. Windows API 검사는 ZIP에 포함된 실행 파일과 동일한 파일로 진행했습니다. 플랫폼이나 선택 자료에 따라 건너뛴 항목을 별도로 표시했습니다.

| 플랫폼 | 통과 | 건너뜀 | 실패 |
|---|---:|---:|---:|
| Windows | 869 | 4 | 0 |
| macOS | 738 | 41 | 0 |
| Linux | 738 | 41 | 0 |

Windows PC 한 대에서 테스트 모듈 40개를 버전별로 6회씩 번갈아 전체 검사했습니다. 소요 시간 중앙값은 4.5.2가 903ms, 4.5.3이 418ms였습니다. Receiver 복사본을 사용했고 40개 식별자가 모두 일치했습니다. 실제 플러그인 구성에 따라 결과가 달라질 수 있습니다.

**Windows 바이너리는 미서명입니다. macOS는 임시 서명이며 Apple 공증을 받지 않았습니다.** 실제 OBS·DAW 프로젝트, 하드웨어, 장시간 청취는 별도 검증이 필요합니다.

[검증 기록](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/RELEASE_4_5_3.md) · [Windows 업데이트 복구](https://github.com/LiveTrack-X/DirectPipe/blob/main/docs/WINDOWS_UPDATE_RECOVERY.md)

#### 다운로드 및 체크섬

- `DirectPipe-v4.5.3-Windows.zip` — x64 본체 및 Receiver VST2/VST3
- `DirectPipe-v4.5.3-macOS.dmg` — arm64/x86_64 유니버설 앱 및 Receiver VST2/VST3/AU
- `DirectPipe-v4.5.3-Linux.tar.gz` — x86_64 본체 및 Receiver VST2/VST3
- `com.directpipe.directpipe.streamDeckPlugin` — Stream Deck 4.5.3.0

다운로드한 파일은 `checksums.sha256`으로 확인하세요. [4.5.2 이후 전체 변경 사항](https://github.com/LiveTrack-X/DirectPipe/compare/v4.5.2...v4.5.3)
