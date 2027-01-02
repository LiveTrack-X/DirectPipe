## DirectPipe v4.5.7

**로컬 검증 완료 · 공개 보류 / Local checks complete · Publication on hold** · 4.5.7 is not published.

### 한국어

- **+ Add Plugin → Built-in**에서 **LiveTrack RNNoise**를 추가하고 **Edit**로 원본 화면을 열 수 있습니다. Windows x64, macOS 13 이상 Apple Silicon, Linux x64에서 지원합니다. Linux에는 Ubuntu 24.04에서 원본 v1.0.0 소스로 다시 빌드한 VST3를 넣었습니다. Auto를 처음 만들거나 초기화하면 LiveTrack RNNoise v1.0.0 내장 엔진과 원본 편집 화면을 사용합니다. 수동으로 추가한 VST3와 설정은 서로 독립적입니다. DPWIM은 직접 추가할 때만 들어갑니다. 저장된 Auto 체인은 그대로 불러옵니다.
- Windows x64에는 **DPWIM (Windows Input Mixer)** v0.3.5를 내장했습니다. 마이크 효과 뒤에 두면 앱 소리를 함께 보낼 수 있습니다. 기존 외부 DPWIM 프리셋은 원래 설치 파일을 사용합니다. DirectPipe의 별도 설치·업데이트 메뉴는 제거했습니다.
- Windows에서 같은 경로로 실행할 때 알림 영역 아이콘을 같은 ID로 등록합니다. 첫 실행 때 표시 설정을 한 번 더 선택해야 할 수 있습니다. 4.5.7에서 다음 버전으로 업데이트할 때부터 바탕 화면에 직접 둔 실행 파일의 위치를 유지하도록 개선했습니다. 자동 정렬이 켜져 있거나 기존 자리가 찼을 때는 이동하지 않습니다.
- Windows에서 일부 USB 마이크의 1번 채널만 선택했을 때 입력이 실제보다 크게 잡히거나 왜곡되는 문제를 수정했습니다. 기존 모노 입력과 채널 선택을 유지합니다.
- Stream Deck 플러그인의 WebSocket 라이브러리를 보안 수정이 포함된 `ws` 8.23.4로 업데이트했습니다.
- **Controls > Hotkeys**에서 `F8`처럼 한 키만 눌러도 등록할 수 있습니다. 단독 키는 다른 앱에서 입력할 때도 동작하므로 **Use key**로 확인하세요. 조합 키는 바로 저장됩니다. 충돌하거나 저장에 실패하면 기존 단축키를 유지합니다.
- 시작 설정을 열지 못하면 **DirectPipe Recovery**에서 원인과 복구 방법을 확인할 수 있습니다. **Save a copy**로 원본을 보관하거나 **Open last working setup**으로 마지막 정상 설정을 열 수 있습니다.
- Windows 마이크 레벨 고정 옵션만 잘못된 경우 해당 옵션을 빼고 복구할 수 있습니다. 시작 복구 중에는 슬롯을 선택하거나 앱을 종료해도 기존 설정과 슬롯을 덮어쓰지 않습니다.
- 전체 설정을 복구한 뒤에는 입력과 출력이 음소거되고 모니터와 Receiver 전송이 꺼집니다. 장치를 확인한 뒤 필요한 경로를 켜세요.

### English

- Choose **+ Add Plugin → Built-in → LiveTrack RNNoise**, then **Edit** for the original editor. Available on Windows x64, Apple Silicon with macOS 13 or later, and Linux x64. Linux uses the original v1.0.0 source rebuilt on Ubuntu 24.04. New and reset Auto chains use the embedded LiveTrack RNNoise v1.0.0 engine with its original editor. The manual VST3 keeps separate settings. DPWIM is manual only. Saved Auto chains keep their original effects.
- Windows x64 includes **DPWIM (Windows Input Mixer)** v0.3.5. Place it after your microphone effects to mix in app audio. DirectPipe no longer has a separate DPWIM installer or updater. Keep your external copy for presets that use it.
- Windows now uses a consistent notification icon ID for the same executable path. You may need to show the icon again once. Updates launched from 4.5.7 onward try to keep a desktop executable in its place when auto-arrange is off and the original space is free.
- Fixed excessive level and distortion with some USB microphones when only the first Windows input channel was selected. Existing mono and channel selections are preserved.
- Updated the Stream Deck plug-in to `ws` 8.23.4 for two WebSocket security fixes.
- In **Controls > Hotkeys**, press a single key such as `F8` and choose **Use key**. A single shortcut also triggers while typing in other apps. Combinations save immediately. A conflict or save failure leaves the previous shortcut in place.
- If startup settings fail to load, **DirectPipe Recovery** explains the problem. Choose **Save a copy** to keep the original files or **Open last working setup** to restore a previous setup.
- If the Windows microphone level preference alone is invalid, you can recover without it. While startup protection is active, previewing slots or quitting preserves the original setup and slots.
- After a full recovery, input and output stay muted. Monitoring and Receiver transmission stay off. Check your devices before enabling the paths you need.
