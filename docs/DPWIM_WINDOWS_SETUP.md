# DPWIM in DirectPipe 4.5.7 · Windows 앱 소리 합치기

DirectPipe for Windows x64 includes the original [DPWIM v0.3.5 preview](https://github.com/LiveTrack-X/DPWIM/releases/tag/v0.3.5) VST3. App capture uses Windows process loopback and requires Windows build 20348 or later. Check the build number with `winver`.

Windows x64용 DirectPipe에는 DPWIM v0.3.5 프리뷰가 들어 있습니다. 앱 소리를 캡처하려면 Windows 빌드 20348 이상이 필요합니다. `winver`에서 빌드 번호를 확인할 수 있습니다.

## 마이크 설정을 유지하면서 앱 소리 더하기

1. 기존 마이크 입력과 OUT, 모니터, Receiver 설정을 유지합니다. **+ Add Plugin → Built-in → DPWIM (Windows Input Mixer)**를 선택합니다.
2. 마이크에만 적용할 잡음 제거와 음성 효과 뒤에 DPWIM을 놓습니다. **Edit**로 원본 믹서 화면을 엽니다. **Dry Input**을 켜 두면 앞단에서 처리한 마이크 소리도 들립니다.
3. 소스 한 칸에서 원하는 앱을 선택해 켭니다. **Desktop**은 DirectPipe 프로세스 트리를 제외한 데스크톱 소리를 합칩니다. 소스는 최대 네 개입니다. **MAIN OUT**을 확인하면서 소스별 Gain을 맞추세요.
4. OBS에서도 같은 앱이나 데스크톱 소리를 받고 있으면 두 번 섞일 수 있습니다. 다른 앱이 DirectPipe 출력을 다시 재생하면 되먹임이 생길 수 있습니다. 한 경로씩 확인하세요.

**M**은 해당 소리만 끕니다. 캡처와 싱크는 유지됩니다. **OFF**는 캡처와 재연결을 중지합니다. **Waiting**이 계속되면 앱 실행 여부를 확인한 뒤 **Refresh apps**로 다시 선택하세요. 앱 경로가 바뀌었거나 같은 앱을 여러 개 실행하면 자동으로 구분하기 어렵습니다. **Sync Offset**은 소리 간 시차를 맞춥니다. 캡처, 싱크 보정, 피치 처리로 전체 지연이 커질 수 있습니다.

## Keep the microphone and add an app

1. Keep your current input, output, monitoring and Receiver routes. Choose **+ Add Plugin → Built-in → DPWIM (Windows Input Mixer)**.
2. Place it after any effects intended for the microphone alone. Open **Edit** and leave **Dry Input** on to hear the processed microphone.
3. Enable one of the four sources and pick an app. **Desktop** captures the desktop excluding the DirectPipe process tree. Adjust source gain while checking **MAIN OUT**.
4. Check OBS for a second copy of the same app or desktop sound. An app that plays the DirectPipe output back into the capture path can create feedback.

**M** mutes the source while keeping capture and sync active. **OFF** stops capture and reconnection. If a source stays at **Waiting**, start the app and use **Refresh apps** to choose the process. A moved executable or multiple matches may prevent automatic selection. **Sync Offset** aligns sources. Capture, offset and pitch processing can add delay.

## 기존 설치본과 프리셋 / Existing VST3s and presets

기존 외부 DPWIM 프리셋은 저장된 외부 파일을 계속 사용합니다. 해당 파일을 지우거나 교체하지 마세요. 내장판으로 옮기려면 프리셋을 복사해 두고 내장판을 추가한 뒤 소스와 설정을 확인하세요. 두 인스턴스가 같은 소리를 동시에 캡처하지 않도록 주의하세요.

DirectPipe no longer offers separate DPWIM install or update commands. It leaves existing external files and presets intact. Keep the external VST3 for presets that reference it. To switch, save a copy of the preset, add the bundled effect and check the sources and settings before removing the old instance from the copied chain. Avoid running two captures of the same source.

The original editor can still show its own release link. Following that link opens the DPWIM project. DirectPipe refreshes the built-in copy through its own releases. On first use the host verifies and expands the effect in `BundledPlugins` under its configuration folder. If verification fails, close DirectPipe, back up only the named cache folder outside `BundledPlugins` and try again.

플러그인 자체 화면의 업데이트 링크는 DPWIM 프로젝트를 엽니다. 내장본은 DirectPipe에 포함된 버전을 사용합니다. 최초 사용 시 설정 폴더 아래 `BundledPlugins`에서 파일을 확인합니다. 검증에 실패하면 DirectPipe를 닫고 안내에 표시된 캐시 폴더만 다른 위치로 옮겨 보관한 뒤 다시 시도하세요. 설정 폴더 전체는 그대로 두세요.

[DPWIM controls and limitations / 세부 기능과 제약](https://github.com/LiveTrack-X/DPWIM/tree/v0.3.5) · [Build inputs / 빌드 구성](BUILDING.md)
