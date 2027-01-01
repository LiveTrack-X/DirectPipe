/* SPDX-License-Identifier: BSD-3-Clause
   Adapted from Xiph RNNoise v0.2's generated layer bindings.
   See ../rnnoise/COPYING and README.md for model provenance. */
#include "rnnoise_data.h"

/* Each tensor begins on a 64-byte boundary relative to the blob.
   Keep the weights read-only and shared by all processor instances. */
#ifdef _MSC_VER
__declspec(align(64))
#else
__attribute__((aligned(64)))
#endif
const unsigned char livetrack_rnnoise_data[] = {
#include "LiveTrackRNNoise.inc"
};
const int livetrack_rnnoise_size = (int)sizeof(livetrack_rnnoise_data);

int init_rnnoise(RNNoise *model, const WeightArray *arrays) {
    if (linear_init(&model->conv1, arrays, "conv1_bias", NULL, NULL, "conv1_weights_float", NULL, NULL, NULL, 195, 128)) return 1;
    if (linear_init(&model->conv2, arrays, "conv2_bias", "conv2_subias", "conv2_weights_int8", "conv2_weights_float", NULL, NULL, "conv2_scale", 384, 384)) return 1;
    if (linear_init(&model->gru1_input, arrays, "gru1_input_bias", "gru1_input_subias", "gru1_input_weights_int8", "gru1_input_weights_float", "gru1_input_weights_idx", NULL, "gru1_input_scale", 384, 1152)) return 1;
    if (linear_init(&model->gru1_recurrent, arrays, "gru1_recurrent_bias", "gru1_recurrent_subias", "gru1_recurrent_weights_int8", "gru1_recurrent_weights_float", "gru1_recurrent_weights_idx", "gru1_recurrent_weights_diag", "gru1_recurrent_scale", 384, 1152)) return 1;
    if (linear_init(&model->gru2_input, arrays, "gru2_input_bias", "gru2_input_subias", "gru2_input_weights_int8", "gru2_input_weights_float", "gru2_input_weights_idx", NULL, "gru2_input_scale", 384, 1152)) return 1;
    if (linear_init(&model->gru2_recurrent, arrays, "gru2_recurrent_bias", "gru2_recurrent_subias", "gru2_recurrent_weights_int8", "gru2_recurrent_weights_float", "gru2_recurrent_weights_idx", "gru2_recurrent_weights_diag", "gru2_recurrent_scale", 384, 1152)) return 1;
    if (linear_init(&model->gru3_input, arrays, "gru3_input_bias", "gru3_input_subias", "gru3_input_weights_int8", "gru3_input_weights_float", "gru3_input_weights_idx", NULL, "gru3_input_scale", 384, 1152)) return 1;
    if (linear_init(&model->gru3_recurrent, arrays, "gru3_recurrent_bias", "gru3_recurrent_subias", "gru3_recurrent_weights_int8", "gru3_recurrent_weights_float", "gru3_recurrent_weights_idx", "gru3_recurrent_weights_diag", "gru3_recurrent_scale", 384, 1152)) return 1;
    if (linear_init(&model->dense_out, arrays, "dense_out_bias", NULL, NULL, "dense_out_weights_float", NULL, NULL, NULL, LIVETRACK_FEATURES, DENSE_OUT_OUT_SIZE)) return 1;
    if (linear_init(&model->vad_dense, arrays, "vad_dense_bias", NULL, NULL, "vad_dense_weights_float", NULL, NULL, NULL, LIVETRACK_FEATURES, VAD_DENSE_OUT_SIZE)) return 1;
    /* These layers have no quantized alternative. */
    return !model->conv1.float_weights || !model->dense_out.float_weights || !model->vad_dense.float_weights;
}
