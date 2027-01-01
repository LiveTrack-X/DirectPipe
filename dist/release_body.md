## DirectPipe v4.5.7

**로컬 검증 완료 · 공개 보류 / Local checks complete · Publication on hold** · 4.5.7 is not published.

### 한국어

- 내장 **Noise Removal**에 [LiveTrack RNNoise V1](https://github.com/LiveTrack-X/LiveTrack-RNNoise/releases/tag/v0.0.1)을 적용했습니다. 기존 프리셋과 Auto에 바로 적용되며, 강도·음성 감지 임계값·우회 설정을 유지합니다. 소리가 달라질 수 있으니 방송 전에 모니터링으로 확인해 주세요.
- Windows에서 일부 USB 마이크의 1번 채널만 선택했을 때 입력이 실제보다 크게 잡히거나 왜곡되는 문제를 수정했습니다. 기존 모노 입력과 채널 선택을 유지합니다.
- Stream Deck 플러그인의 WebSocket 라이브러리를 보안 수정이 포함된 `ws` 8.23.4로 업데이트했습니다.
- **Controls > Hotkeys**에서 `F8`처럼 한 키만 눌러도 등록할 수 있습니다. 단독 키는 다른 앱에서 입력할 때도 동작하므로 **Use key**로 확인하세요. 조합 키는 바로 저장됩니다. 충돌하거나 저장에 실패하면 기존 단축키를 유지합니다.
- 시작 설정을 열지 못하면 **DirectPipe Recovery**에서 원인과 복구 방법을 확인할 수 있습니다. **Save a copy**로 원본을 보관하거나 **Open last working setup**으로 마지막 정상 설정을 열 수 있습니다.
- Windows 마이크 레벨 고정 옵션만 잘못된 경우 해당 옵션을 빼고 복구할 수 있습니다. 시작 복구 중에는 슬롯을 선택하거나 앱을 종료해도 기존 설정과 슬롯을 덮어쓰지 않습니다.
- 전체 설정을 복구한 뒤에는 입력과 출력이 음소거되고 모니터와 Receiver 전송이 꺼집니다. 장치를 확인한 뒤 필요한 경로를 켜세요.

### English

- Built-in **Noise Removal** now uses [LiveTrack RNNoise V1](https://github.com/LiveTrack-X/LiveTrack-RNNoise/releases/tag/v0.0.1). Existing presets and Auto use it without a separate install. Strength, voice threshold and bypass settings carry over. Preview the new sound before going live.
- Fixed excessive level and distortion with some USB microphones when only the first Windows input channel was selected. Existing mono and channel selections are preserved.
- Updated the Stream Deck plug-in to `ws` 8.23.4 for two WebSocket security fixes.
- In **Controls > Hotkeys**, press a single key such as `F8` and choose **Use key**. A single shortcut also triggers while typing in other apps. Combinations save immediately. A conflict or save failure leaves the previous shortcut in place.
- If startup settings fail to load, **DirectPipe Recovery** explains the problem. Choose **Save a copy** to keep the original files or **Open last working setup** to restore a previous setup.
- If the Windows microphone level preference alone is invalid, you can recover without it. While startup protection is active, previewing slots or quitting preserves the original setup and slots.
- After a full recovery, input and output stay muted. Monitoring and Receiver transmission stay off. Check your devices before enabling the paths you need.
