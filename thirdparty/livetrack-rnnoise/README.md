# LiveTrack RNNoise V1 in DirectPipe

The weights in `livetrack_rnnoise_model.bin` are an unchanged copy of
[LiveTrack RNNoise V1 v0.0.1](https://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/v0.0.1/models)
at commit `e6b703f8916a936ec6cf65c76cf5a336f5fce3d7`. The model is 5,682,880
bytes. Its SHA-256 is
`9d47341704189318a191c23890e5dbc9dc955cc45c09894ebcc08203f2e9b51a`.

[Model and dataset acknowledgements](RNNoiseNotices.txt) and the
[RNNoise license](../rnnoise/COPYING) are available offline in the
Noise Removal editor under **Credits**. The upstream project distributes
the model under [GPL v3](https://github.com/LiveTrack-X/LiveTrack-RNNoise/blob/v0.0.1/LICENSE).
출처: AI 허브 (aihub.or.kr). The training data stays with its providers.

## Inference

The host builds the vendored RNNoise C engine with [model.c](model.c)
in place of the stock generated weights. CMake verifies the pinned digest
and creates an aligned, read-only array in the build directory. Each
channel indexes those shared weights when DirectPipe prepares audio.
There is no network request, plug-in scan or model file lookup during use.
A missing or mismatched input stops the build. If the processor cannot
initialize, the editor reports that it is inactive.

The gain and voice detection layers consume 1,536 values in order from
Conv2, GRU1, GRU2 and GRU3. The band gains use the
[V1 smoothing rule](https://github.com/LiveTrack-X/LiveTrack-RNNoise/blob/v0.0.1/cmake/RnnoiseGainFloorPatch.cmake)
with unrestricted attenuation. DirectPipe retains the `builtin_noise_removal`
preset type, host buffers, rate conversion, dual-mono processing and voice
gate. The standalone VST's model selector, mix, attenuation and look-back
controls are outside the built-in processor.

## Verification

`LiveTrackRNNoiseTest.DefaultModelMatchesV1VoiceAndAudio` feeds a fixed
noise and pulse sequence through the default engine. Its reference values
come from the upstream V1 engine with the pinned model passed to
`rnnoise_model_from_buffer`. Check both voice probabilities and the audio
level after the pulse train when updating the model. Compare the raw engines
before DirectPipe's voice gate or any VST mix. For the preset path see
`LegacyNoiseRemovalLoadsLiveTrackV1AndPreservesGateAndBypass` in
[the preset tests](../../tests/test_preset_manager.cpp).
