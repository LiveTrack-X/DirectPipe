# DirectPipe 4.5.5

Status: Unreleased / 미출시

The source version is 4.5.5. The Stream Deck manifest uses 4.5.5.0.
Windows updater tests used a local build configured to detect the published
[4.5.4 release](RELEASE_4_5_4.md). Installation of a packaged 4.5.5 build
remains unverified.

## Windows package (local staging)

The local Windows ZIP contained the host, DirectPipe Recovery.exe, both
Receiver binaries and VST3 module metadata. The staging step extracted
DirectPipe-Recovery.exe byte for byte and both local assets passed checksum
verification. GitHub release staging and public downloads remain untested.

## Windows recovery (local Release build)

The portable desktop test passed 18 checks including locked settings rollback,
local ZIP repair, restart, first autosave and preservation of a different slot.
The English recovery UI was also exercised with a missing test plug-in.
After Restore Selected Settings and Start DirectPipe, the built-in Filter
loaded with no active slot. After Quit, the original settings in the
`.previous` file and slot A matched their pre-test SHA-256 hashes.
The test host ran in Audio Only mode alongside an existing instance.
This does not verify third-party plug-in compatibility or live audio quality.
