# DirectPipe 4.5.5

Status: Release verification in progress / 배포 검증 중

The source version is 4.5.5. The Stream Deck manifest uses 4.5.5.0.
Windows updater tests used a local build configured to detect the published
[4.5.4 release](RELEASE_4_5_4.md). Installation of a packaged 4.5.5 build
remains unverified.

## NoiseRemover (DSP) on Windows

The local Release build passed 47 native streaming DSP checks and 410 selected
host regression tests, including 28 focused DSP and integration tests. The run
included the RNNoise rate probe and an isolated GForm VST2 fixture. At 48 kHz,
both Auto and Learn still report 256 samples (5.333 ms) of DSP latency.

The tests finished a 0.25 s capture on request and kept learning past 60 s until
Finish. They also checked that canceled, silent or incomplete captures leave the
previous result intact. A JUCE test on an isolated Windows desktop used generated
audio to check the 1 s and 4 s elapsed labels, completion, window resizing and
return to normal output after Noise Only. The same 508,296-sample input with
synthetic speech and fan noise produced identical output to the prior DSP core
in each mode with the new controls at their defaults. Protection can also
preserve background tones or clicks. These tests did not cover live microphone
input, broadcast, listening quality or hardware latency.

## Recovery and shutdown regression checks

The Windows tests held the progress reader open during both a receipt write
and an atomic replacement. They also covered a recovery request delayed until
after preset-manager destruction and a startup chain loaded from a slot.
Restoring the last good snapshot preserved the plug-ins and left the changed
slot intact. The desktop recovery test passed all 18 checks with the rebuilt
executable in a temporary portable folder.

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
