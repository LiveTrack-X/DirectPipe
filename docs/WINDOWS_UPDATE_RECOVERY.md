# Windows update diagnosis and recovery

The November 2026 investigation below covers the 4.5.0 updater. See the [4.5.2 verification record](RELEASE_4_5_2.md) and the [4.5.4 verification record](RELEASE_4_5_4.md).

## DirectPipe 4.5.7 · 시작 설정 보호 / Startup protection

정상 실행에서 **DirectPipe Recovery**가 열리면 **View details**로 원인을 확인하고 **Save a copy**로 원본을 보관하세요. **Open last working setup** 또는 **Choose preset...**으로 장치와 이펙트가 포함된 설정을 복구하세요. 자동 저장이 멈춘 동안에는 슬롯을 미리 듣거나 **Continue for now**로 나중에 복구할 수 있습니다. 다시 열려면 **Recovery...**를 누르세요. [복구 화면 안내](USER_GUIDE.md#startup-recovery)

When normal startup cannot load a saved setup, **DirectPipe Recovery** shows the cause and the available actions. Use **Save a copy** to preserve the original files. Use **Open last working setup** or **Choose preset...** to restore devices and effects together. **Continue for now** keeps autosave paused. Reopen **Recovery...** to try again. [Recovery guide](USER_GUIDE.md#startup-recovery)

## DirectPipe 4.5.7 · 바탕 화면과 알림 영역 / Desktop and notification area

**기존 버전에서 4.5.7로 올릴 때는 기존 업데이터가 실행됩니다.** 새 파일 교체 방식은 4.5.7에서 다음 버전으로 업데이트할 때부터 적용됩니다. 업데이트 후에도 실행 파일 이름과 설치 폴더를 유지하세요.

- **바탕 화면**에 `DirectPipe.exe` 파일을 바로 둔 경우에만 기존 위치를 기억합니다. 새 버전의 시작을 확인한 뒤 빈 자리일 때만 복원을 시도합니다. 자동 정렬이 켜져 있거나 탐색기가 다시 시작된 경우, 화면 배치가 바뀐 경우, 다른 아이콘이 그 자리에 있으면 복원을 건너뜁니다. 다른 아이콘이나 바로 가기는 옮기지 않습니다.
- **시계 옆 알림 영역**은 4.5.7부터 같은 실행 경로에 같은 식별자를 사용합니다. 처음 한 번은 숨겨진 아이콘 메뉴에서 DirectPipe를 다시 꺼내야 할 수 있습니다. 표시 여부는 Windows와 사용자가 결정합니다. 작업 표시줄에 고정한 앱이나 레지스트리는 변경하지 않습니다.

**The installed version performs the update.** Moving from 4.5.6 to 4.5.7 uses the old file replacement code. Future updates launched by 4.5.7 use Windows file replacement with a backup. Keep the executable name and installation directory unchanged.

- For an executable directly on the user's desktop, the updater records its position and attempts to restore that single item after a confirmed launch. It skips restoration if auto-arrange is active, the desktop view or Explorer session changed, the position expired or another item occupies the space. Shortcuts and other icons stay untouched.
- Starting with 4.5.7, DirectPipe uses a stable notification icon identifier for each executable path. You may need to show the icon next to the clock again once. Windows controls its visibility. DirectPipe leaves taskbar pins and registry settings alone.

## DirectPipe 4.5.6 · Windows 업데이트 / Windows updater

업데이트에는 **현재 설치된 버전**의 업데이터가 사용됩니다. 4.5.5에서
4.5.6으로 처음 이동할 때는 이전 임시 파일이 남을 수 있습니다. 4.5.6
업데이터는 본체만 교체할 때 ZIP에서 실행 파일 하나만 꺼냅니다. 본체와
Receiver를 함께 업데이트할 때도 시작과 백업 정리가 확인된 뒤, 이번에
내려받은 파일의 해시가 맞으면 해당 파일만 지웁니다. 시작 확인에 실패하면
로그와 복구 파일을 보존하세요. 다운로드가 잠겨 있거나 변경되면
결과 파일의 `downloadCleanupError`에 이유가 남습니다.

The **installed version** supplies the updater. An initial upgrade from
4.5.5 can still leave the older updater's temporary files. The 4.5.6 host-only
path extracts just DirectPipe.exe. Both host-only and paired installs wait for
verified startup and backup cleanup before deleting their own checksummed
download. If startup fails, keep the recovery files and log. A locked or
changed download is retained and recorded in `downloadCleanupError`.

## DirectPipe 4.5.5

### Windows에서 설정을 보존하며 시작하기

아래 명령은 Windows 4.5.5에서 추가되었습니다. 4.5.4에는 이 옵션이 없습니다. 4.5.4를 별도 설정으로 시험하려면 새 폴더에 ZIP을 풀고 처음 실행하기 전에 빈 `portable.flag` 파일을 만드세요.

1. 기존 설정을 삭제하거나 Factory Reset을 누르지 마세요. DirectPipe 설치 폴더에서 터미널을 열고 아래 명령을 실행하세요.

   ~~~powershell
   .\DirectPipe.exe --recovery-safe-mode
   ~~~

2. **Recovery** 창은 빈 체인과 별도 설정으로 열립니다. 출력은 음소거되고 외부 제어와 IPC가 꺼집니다. 창을 닫으면 임시 실행이 종료됩니다. 다음에 평소처럼 실행하면 기존 설정을 사용합니다.
3. 플러그인을 읽지 못했다면 **View details** 또는 **Plug-ins unavailable**에서 이름을 확인하고 로그의 경로와 대조하세요. 가능한 경우 **Load temporarily**로 사용할 수 있는 이펙트만 불러와 **Save Temp As**로 따로 저장하세요.
4. 원본을 보관하려면 트레이에서 앱을 종료하고 설정 폴더 전체를 별도 위치에 복사하세요. 일반 설치는 `%APPDATA%\DirectPipe`, 포터블 설치는 프로그램 옆의 `config`입니다. 마지막 정상 시작 사본 `settings.last-good.dppreset`과 슬롯 파일도 함께 보관하세요.
5. 업데이트 중에는 본체가 닫힌 동안 별도의 진행 창이 뜨지 않습니다. 설치된 버전이 업데이트를 처리합니다. 4.5.5 업데이터는 자동 재시작 후 시작 확인을 최대 3분간 기다립니다. 다시 열리지 않으면 기존 폴더와 로그를 보존하고 [공개판](https://github.com/LiveTrack-X/DirectPipe/releases/latest)의 Windows ZIP을 새 폴더에 풀어 확인하세요. 새 폴더에 `portable.flag` 빈 파일을 먼저 만들면 일반 설치의 설정과 분리됩니다.

오디오 장치가 없거나 드라이버가 열리지 않아도 복구 창에서 설정을 확인할 수 있습니다. 장치가 준비되면 **Audio** 탭에서 선택하세요. 복구 시작 시 출력과 모니터는 꺼져 있고 복구 창에서는 이전 업데이트의 시작 성공을 기록하지 않습니다. 공용 Receiver 업데이트는 일반 실행에서만 가능합니다.

시작 설정과 사본이 모두 없어도 남아 있는 슬롯 A는 덮어쓰지 않습니다. 4.5.7에서 시작 복구를 완료하면 슬롯이 선택되지 않은 상태로 자동 저장이 재개됩니다. 입력·출력 음소거와 모니터·IPC 상태를 확인한 뒤 필요한 경로만 켜세요.

### Windows startup with separate settings

Windows 4.5.5 introduced this option. To test 4.5.4 separately,
extract its ZIP into a new folder and create an empty `portable.flag` there
before opening the host.

From 4.5.5, open a terminal beside the host and run the command above.
The **Recovery** window starts with an empty chain, muted output, external
controls and IPC disabled, and separate settings under
`%LOCALAPPDATA%\DirectPipe-Recovery`. Close the window to end the session.
Start the app normally to return to your original profile. This option
requires a working host and does not reinstall the program.

The isolated window can open even when there is no audio device or the
driver fails to open. Select a device in **Audio** once it is available.
Recovery starts with output muted and the monitor off. It cannot acknowledge
a pending host update. Receiver maintenance requires a normal launch.

If normal startup reports missing plug-ins, check their names and logged
paths. When available, **Load temporarily** opens the usable processors.
Use **Save Temp As** to save a separate preset. Before changing a slot,
quit from the tray and copy the entire settings folder, including
`settings.last-good.dppreset` if present. Use `%APPDATA%\DirectPipe`
for a regular installation or the adjacent `config` folder in portable mode.

When startup settings are absent, an existing slot A or backup stays
detached from the empty chain. In 4.5.7, a successful explicit recovery
resumes autosave with no slot selected. Input and output remain muted
and monitor and IPC stay off. A failed attempt keeps the originals
protected. Selecting a slot only previews its effects during recovery.

The installed version runs the updater. There is no extra progress window
while the host is closed. The 4.5.5 updater waits up to three minutes for
startup confirmation after restart. If startup fails, keep the original
folder and log. Extract the [current public Windows ZIP](https://github.com/LiveTrack-X/DirectPipe/releases/latest)
into a new folder and create an empty `portable.flag` there before running
the program to keep the test separate from your regular settings.

## DirectPipe 4.5.4

The Windows host updater uses .NET Framework `ZipFile.ExtractToDirectory` for ZIP staging. This avoids loading an incompatible `Expand-Archive` module through an inherited `PSModulePath`. Extraction still runs under Windows PowerShell. The updater checks for a single `DirectPipe.exe` before replacing the installed host. If extraction fails, the installed executable stays in place. Check the `extract` stage in the update log.

Windows 본체 업데이터는 상위 셸의 모듈 검색 경로에 영향을 받는 `Expand-Archive` 대신 Windows PowerShell에서 .NET의 ZIP 압축 해제 기능을 호출합니다. 압축 해제에 실패하면 기존 실행 파일을 유지합니다. 업데이트 로그의 `extract` 단계를 확인하세요.

The installed version runs the update. A 4.5.2 installation still uses its own updater when installing a newer version. / 업데이트는 현재 설치된 버전의 업데이터가 실행합니다. 4.5.2에서 새 버전으로 처음 갱신할 때도 4.5.2의 동작이 적용됩니다.

## Comparison with previous releases

The v4.3.0 and v4.4.0 host-only wait/install/completion helper source was
identical after line-ending normalization. Version 4.4.0 added a separate
Receiver maintenance transaction. An upgrade **to** 4.4.0 is initiated by the
updater in the older running executable. The newly downloaded executable
cannot repair that earlier installer before it runs.

### Earlier update behavior (follow-up comparison)

The owner's recollection that the old EXE disappeared after startup is correct.
The earlier comparison of 4.3.0 with 4.4.0 did not cover the earlier cleanup
policy change:

| Tagged versions inspected | Startup backup cleanup | Parent wait / host restart |
| --- | --- | --- |
| 3.8.0, 3.9.0/3.9.12, 3.10.3, 4.0.0, 4.1.2 | Deletes `DirectPipe_backup.exe` on startup | Waits by `DirectPipe.exe` image name; restarts with PowerShell `Start-Process` |
| 4.2.0, 4.2.6 | Still deletes the backup on startup | Waits for the launching PID; same `Start-Process` restart |
| 4.2.7, 4.2.8, 4.3.0, 4.4.0 | Retains the backup for the next update rotation | Launching-PID wait and `Start-Process`; 4.4.0 adds the separate Receiver transaction |

Commit `e92b8c76f52d7864de71563c13573acf299a7aad` (4.2.7) removed the
startup backup deletion and changed its regression test from
`SuccessfulStandaloneUpdateKeepsBackupUntilNextStartup` to
`SuccessfulStandaloneUpdateKeepsBackupForNextRotation`. Thus backup retention
was an intentional policy change, rather than proof that startup failed.
Commit `7914d79f9f50475ca9a70d8c410040eb0c6470d3` (4.2.0) introduced the
launching-PID wait instead of waiting for every `DirectPipe.exe` process.

On the inspected installation, `DirectPipe.exe` is 4.4.0 and
`DirectPipe_backup.exe` is 4.3.0. Other date-suffixed `.backup-*`/`.bak-*` files
are older 4.0.x copies and were not targets of that named-backup cleanup.
Downloaded/staged `DirectPipe_update.exe`, ZIP, BAT and `_update` are separate
temporary files. None of these installed files was deleted or changed.

Backup retention and automatic restart are separate results. The historical
`Start-Process` call did not verify application readiness. The 4.5.0 updater
uses desktop-context relaunch and records completion errors, as described
below. A read-only COM probe resolved this Windows desktop/application object;
it launched no process and does not establish real app restart readiness or
identify the owner's earlier restart failure. That history-only comparison
changed no code or binaries; the subsequent OD-0006 implementation is below.

The installed directory name suggests 3.7.0, but the actual current EXE has
file/product version 4.4.0 and matches the retained public 4.4.0 download.
Its backup EXE is 4.3.0. These files and the running application were not
changed. Their presence does not establish whether the historical update
finished normally or required manual recovery. No retained error identifies
the owner's original failure stage, so its cause remains unconfirmed.

## Controlled old-updater observations

An isolated TEMP harness mechanically evaluated the original C++ BAT template;
it did not call a compiled old helper or launch the old application.

- A copied real 4.3.0 EXE upgraded to the verified public 4.4.0 ZIP successfully.
- A locked synthetic current EXE caused replacement failure. The old helper
  deleted an existing backup before failing and left only console feedback.
- Waiting for an owned fixture PID had no deadline. It ended when the fixture
  process exited; no installed application was stopped.

These demonstrate concrete failure and diagnostic gaps, rather than the cause
of the owner's historical incident. Evidence is retained under
`build/release-4.5.0-evidence/` and the fixture paths listed in its reports.

## 4.5.0 behavior

The updater retains the Windows BAT host installer, strict release/version
checks, ZIP/standalone host support and the separate Receiver transaction.
It adds a bounded wait for the launching PID, same-volume host replacement,
preservation of a pre-existing backup, rollback verification and durable
stage/error/recovery diagnostics. It never terminates another audio program.

Under OD-2026-11-11-0006, confirmed initial startup now precedes automatic
cleanup of known previous host EXEs. File replacement, application readiness
and cleanup are separate results. Readiness follows initial settings/plugin
restore and preload completion, then the saved window/tray policy. Loading,
partial or unstable restore and a failed window policy cannot acknowledge ready.
The inspected installed preference has tray startup enabled; that can hide a
successful launch, but does not establish the historical incident's cause.

New host/paired installers pass only a unique attempt token. The app derives
its acknowledgement path from its own per-install receipt; no arbitrary CLI
file path is accepted. The app writes through a short sibling temporary file,
checks write/flush/close and commits atomically without replacing an existing
acknowledgement; valid long destination paths do not gain a second long basename.
The installer checks token, version, executable path,
the acknowledging PID's actual image, candidate hash and a 500 ms liveness
interval. The installed updater controls the wait. The 4.5.5 updater allows 180 seconds for startup acknowledgement and 60 seconds for host exit. It durably saves
ready evidence before any backup deletion, validates captured backup hashes,
then deletes the older prior backup before the most recent host backup.
Receiver-only maintenance and Receiver recovery backups retain their contract.

Missing, stale, foreign, negative or dead-process acknowledgement keeps the
committed candidate and host recovery files; it never rolls back underneath
a possibly running candidate. Ready-but-incomplete cleanup is reported as
cleanup failure; a later flag/result failure is reported as completion failure.
The ready app polls finalization, consumes its success flag and notifies only
after the final verified result. The installer reports errors when no ready
application is available to display them.

For old flag-only updaters, the new app waits for the same ready boundary and
requires a matching version flag, no pending receipt/token, real DirectPipe PE
identity and exact SHA-256 checks. Only `DirectPipe_backup.exe` (strictly older)
and redundant `DirectPipe_update.exe` (same/older) are eligible. Staged cleanup
runs before the newest backup and stops on failure. Exclusive handles bind
Windows deletion to the verified file; reparse paths, unverified identities,
locks and permissions cause retention with an actionable warning. No flag
means no automatic legacy EXE deletion. Dated/manual backups and settings stay.

Download, script and log preparation use a unique caller-writable TEMP folder.
Replacement staging is beside the installed EXE, including when elevation is
needed. The app closes only after installer launch succeeds; cancelling UAC
leaves it running. Real application GUI/audio startup and protected-folder UAC
still require interactive acceptance; harmless TEMP fixtures do not prove them.

Each executable path has its own receipt under
`%APPDATA%/DirectPipe/update-results/<path-sha256>.json`; Windows path case does
not create another identity. The unique TEMP work folder contains `update.log`.
The failure dialog identifies these locations and retained recovery files.
Replacement success and completion/restart failure are distinct outcomes.
On startup, actionable results are shown until the warning is dismissed;
acknowledging them retains the receipt and recovery files. A later updater's
changed receipt is not overwritten by that acknowledgement. A target version
older than the running version is treated as superseded.

The focused suite passed 57/57: 10 real desktop-launch host cases, 2 paired
cases, 13 startup-support cases, 21 existing host script cases and 11 receipt
decisions. The extension first failed 19 of 23 initial checks, before production
implementation; two later cases cover native PE inspection and late ready-
receipt I/O failure. The consoleless Win32 stand-in links no JUCE/audio code,
and is used for both old and new fixture hosts, including rollback paths.
It exercises the actual desktop COM launcher and actual process-image checks;
it is not the real DirectPipe GUI. Notifications are suppressed in fixtures.
These counts describe the startup-confirmation checkpoint. Current combined
results and the final workflow gate are in the [verification record](RELEASE_4_5_0.md).

The 4.5.0 ZIP from that local checkpoint also passed the frozen 4.3.0/4.4.0 legacy template's
install-only path in TEMP. It installed the exact archived host, retained the
copied 4.3.0 EXE as backup and preserved synthetic configuration markers. This
demonstrates that package's normal old-updater path; it cannot repair old
updater failure handling or establish the owner's historical cause. It was a
mechanically evaluated template, not an executed historical application.

## If an older updater stops

Keep the current EXE and any backup/recovery files. Capture the exact error and
whether it stopped at download, waiting, replacement or restart. Check whether
the application is still running and whether the destination is writable or
locked. Do not remove backups to retry.

For manual recovery, obtain the exact Windows ZIP and `checksums.sha256` from
the same official release, verify the archive, close DirectPipe yourself and
extract the host to a new folder first. Preserve the existing settings and
Receiver installations. Avoid overwriting a loaded Receiver; close its using
application before Receiver maintenance. A fresh-folder host can confirm the
download without deleting the previous installation.

The controlled legacy/startup fixtures did not change the user's installation,
approve UAC or establish real DirectPipe GUI/device acceptance. Publication and
public-file verification are separate results in the verification record.
