## DirectPipe v4.5.6

**Local development build / 로컬 개발 버전** · No release has been published for this version. / 이 버전은 아직 배포하지 않았습니다.

### 한국어

- 패닉은 직접 해제할 때까지 유지됩니다. 프리셋이 패닉을 켜면 녹음이 멈추고, 패닉을 풀어도 녹음은 다시 시작되지 않습니다. 프리셋 전환 중에는 출력이 차단됩니다.
- Load Preset은 이 PC의 슬롯을 덮어쓰지 않습니다. 복원 전에는 바뀔 슬롯과 지울 슬롯을 확인할 수 있습니다. 슬롯만 담은 파일은 지정된 슬롯에만 적용됩니다.
- 입력 음소거는 이 PC에서 다시 시작해도 유지됩니다. 녹음에 오디오 프레임이 하나도 없으면 경고합니다.
- NoiseRemover (DSP)는 Finish Learning을 누르면 마지막으로 처리한 결과를 즉시 저장할 수 있습니다. 시간제한은 없습니다.
- Stream Deck은 새 연결에서 첫 상태를 받기 전에 누른 명령을 나중에 실행하지 않습니다. 작은 볼륨 변화와 입력이 무음으로 돌아오는 시점도 외부 표시에 반영합니다.
- Windows는 장치를 다시 연 직후의 형식 변경을 재확인합니다. 4.5.6 업데이터는 시작 확인과 복구 파일 정리를 마친 뒤 이번에 내려받은 패키지를 정리합니다.

### English

- Panic stays on until explicitly released. A preset that engages panic stops recording. Unmuting leaves recording stopped. Preset transitions stay silent.
- Load Preset leaves local slots alone. Full Restore lists the slots it will write or clear. Slot-only imports keep all unlisted slots.
- Input mute persists locally. An empty recording warns you when no audio frames arrived.
- Finish Learning makes the last usable DSP estimate available to save immediately. Learning has no time limit.
- Stream Deck discards presses made before the new connection receives state. External meters reflect silence and small fader changes.
- Windows rechecks input format changes after reopening a device. The 4.5.6 updater removes its own verified download after startup and backup cleanup succeed.
