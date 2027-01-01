# Backup restore diagnostics

Date: 2026-11-12
Status: Current backup/restore behavior, introduced in 4.5.0; diagnostic checkpoints below are historical. See [4.5.4 checks](RELEASE_4_5_4.md), [4.5.2 published verification](RELEASE_4_5_2.md) and [historical 4.5.0 verification](RELEASE_4_5_0.md).

## 4.5.7 startup protection

A clean first launch or a successful automatic fallback opens normally. A
failed startup restore opens **DirectPipe Recovery**. Use **View details** to
identify the rejected setting or unavailable effect. **Save a copy** verifies
the settings and slots in **Recovery Copies**. **Continue for now** leaves
autosave paused. A temporary plugin chain or a slot preview stays protected
on exit. Reopen the panel with **Recovery...**.

For a complete restore, choose **Open last working setup**, **Choose preset...**
or, when offered, **Recover without mic level hold**. If the safety copy or
restore fails, the original profile stays protected. After a successful
restore, check the devices before enabling audio. The restored setup is
detached from the active slot. Input and output are muted, monitoring and
Receiver transmission are off. A full settings import refreshes the shortcut
and MIDI lists without restarting the app.

See the [4.5.7 checks](RELEASE_4_5_7.md) and [user guide](USER_GUIDE.md).

## 4.5.6 changes

Load Settings checks for applicable audio, application or control fields
before writing any files. A control-only backup is valid. A supplied audio
section with only a version, a slot number or a plug-in array is insufficient.
An interrupted settings transaction preserves the previous complete chain.
Only new local requests to engage panic or input mute can be added to
shutdown recovery while that transaction is pending.

Full Restore validates before displaying a confirmation. The preview lists
slots to write and slots to clear, including Auto. The reader accepts A–E
and the Auto key `*`. An unknown slot, empty full backup, invalid chain or
version-only audio section stops the restore before any file change.
Audio plus slots describes a complete replacement. Slot-only files merge
the named slots and keep a readable previous copy. Replacing an active slot
this way leaves the current chain detached.

Load Preset ignores an imported slot number. An empty chain does not erase a
saved slot or its fallback files during autosave. A local startup snapshot
must contain a plug-in array, which may be empty. A complete fallback takes
precedence over legacy device-only files. A failed recovery keeps autosave
paused. Input mute belongs to local startup state.

## Requested behavior

When loading a settings (`.dpbackup`) or full (`.dpfullbackup`) backup fails,
identify the failed stage, reason and what the user should check. Preserve
existing backups, settings and restore transactions across updates. No failing
owner backup was supplied, so this work addresses missing diagnostic feedback
rather than claiming a cause for a particular private file.

Previously, many parse/staging failures returned only `false`; the load dialog
then displayed the same generic message. A selected missing file could return
silently, and a failed read could become empty text. Async plug-in errors could
appear only in a transient notification.

## Resulting feedback

Each operation has a `SettingsExporter::RestoreDiagnostics` report. It reaches
the dialog and log through the same restore operation, with optional output
arguments preserving existing bool import results and callbacks.

| Stage | What to check |
| --- | --- |
| Selected file / read / empty content | File still exists, is readable, and is the intended intact export |
| JSON / backup version or section structure | Select the correct backup or export an intact copy again |
| Platform | Restore on the same OS; legacy backups without platform retain their previous acceptance |
| Runtime busy or unstable | Let the current preset load finish or resolve the partial load before retrying |
| Snapshot / temporary staging | Access to current settings/slots and writable temporary storage |
| Audio and plug-in restore | Earlier loader/device log messages; plug-in installation, format and architecture |
| Control / slot commit | Writable settings location, file locks and slot file access |
| Observed incomplete rollback | Inspect current audio settings, controls and slots before continuing |

File chooser cancellation remains quiet. A failed operation reports actionable
feedback; successful imports do not become failures merely because an existing
device warning occurred. If a lower layer does not identify the exact cause,
the report says audio/plug-in restoration failed and points to the earlier log;
it does not invent a missing plug-in or device diagnosis.

Async plug-in preparation also writes a bounded, single-line plug-in label and
loader error to the log before the existing notification callback. Diagnostics
do not dump backup JSON, saved plug-in state or control values. Reports are
operation-specific, never a global last-error variable or replacement callback.

## Compatibility

Backup serialization, legacy missing-platform behavior, accepted positive
version values, settings-only exclusion of chains/slots, full restore ordering,
snapshot/rollback and existing warning semantics are preserved. The application
still claims the existing load gate and releases it through the prior success/
failure paths. This change adds explanations rather than rewriting old backups.

4.5.0 adds opt-in selection of one physical input (for example Analog 1 or
Analog 2) with unity duplication before effects. Existing stereo-pair bindings
and independent Mono/Stereo processing remain the default. Concurrent separate
microphone chains and a mixer remain future proposals.

The optional Windows mic-level hold is OFF for old files missing its additive
field. Settings/full backups preserve per-endpoint consent; chain-only quick
slots leave it unchanged. Present malformed preferences fail before mutation,
and correction remains suspended during restoration or an incomplete rollback.
No old backup is automatically split or remapped to a new physical input.

## Historical diagnostic checkpoint verification

Seven diagnostic regressions failed against the initial scaffold because the
operation reports were empty while the existing failure paths executed. They
cover malformed input/legacy compatibility, invalid audio settings, unstable
runtime, control-write failure, slot prevalidation, late slot failure/rollback
and async plug-in preparation failure.

- Windows Release application/host-test target builds successfully.
- SettingsExporter suite: 31 passed, 0 failed; includes report clearing after a
  successful legacy import, safe log content, an actual incomplete rollback
  fixture and specific async commit failure surviving fallback reporting.
- Final focused engine/preset/settings/VST run: 238 passed, 1 optional GForm
  test skipped, 0 failed. The real GForm test passed separately for versions
  3.1 and 1.2 against the final executable.
- Independent source review found no actionable issue in legacy acceptance,
  transaction order, report lifetime, gate cleanup or the dialog/log paths.
- Final Windows Release CTest: 669 registrations, 666 passed, 3 skipped,
  0 failed (232.46 seconds). Skips are the environment-dependent concurrent
  dispatch and already-held multi-instance checks, plus optional external GForm.
  Separate real GForm runs passed for both official DLLs against this build.
- UTF-8/text integrity, patch whitespace and strict SDAD Doctor checks pass.

The counts above describe that earlier checkpoint, not the final 4.5.0 CI gate.
Current integrated evidence and remaining acceptance limits are recorded in
[the 4.5.0 verification record](RELEASE_4_5_0.md).

Local evidence is under `build/test-results/` and `build/backup-diagnostics-*`.
The prior mono-routing checkpoint is recorded independently in
[`MONO_VST_ROUTING.md`](MONO_VST_ROUTING.md).

No interactive native file chooser, physical device or owner's private backup
was used. Dialog wiring is compiled/source-reviewed; automated fixture tests
establish only the failure/compatibility cases they exercise. No installed
application, release asset, tag, remote comment or device setting was changed.
Internal async PresetManager audio/chain rollback outcomes are not exposed at
this reporting boundary. Earlier logs remain the source for those details;
the fallback does not assert that every previous setting was restored.

Read for these changes: `AGENTS.md`, state and `docs/INDEX.md`; the active packet
SPECs; targeted owner decisions/TODO/findings and operating-rule authority/
project constraints; `TESTING.md`; affected Audio/UI module READMEs; targeted
`CLAUDE.md` thread/lock/build patterns and product/architecture/user guides.
