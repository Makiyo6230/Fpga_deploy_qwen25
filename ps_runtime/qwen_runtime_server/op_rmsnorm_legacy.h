#ifndef OP_RMSNORM_LEGACY_H_
#define OP_RMSNORM_LEGACY_H_

#include <stdint.h>

#define RMSNORM_LEGACY_FIXED_ROWS 36U
#define RMSNORM_LEGACY_HIDDEN_SIZE 896U
#define RMSNORM_LEGACY_ELEMENT_BYTES 2U
#define RMSNORM_LEGACY_FIXED_ELEMENTS (RMSNORM_LEGACY_FIXED_ROWS * RMSNORM_LEGACY_HIDDEN_SIZE)
#define RMSNORM_LEGACY_INPUT_BYTES (RMSNORM_LEGACY_FIXED_ELEMENTS * RMSNORM_LEGACY_ELEMENT_BYTES)
#define RMSNORM_LEGACY_WEIGHT_BYTES (RMSNORM_LEGACY_HIDDEN_SIZE * RMSNORM_LEGACY_ELEMENT_BYTES)
#define RMSNORM_LEGACY_OUTPUT_BYTES (RMSNORM_LEGACY_FIXED_ELEMENTS * RMSNORM_LEGACY_ELEMENT_BYTES)

int op_rmsnorm_legacy_init(void);

int op_rmsnorm_legacy_run(
    uint32_t row_count,
    uint32_t eps_bits,
    const uint8_t *input_payload,
    const uint8_t *weight_payload,
    const uint8_t **output_payload,
    uint32_t *output_bytes,
    uint32_t *hw_time_us,
    uint32_t *total_time_us);

#endif
