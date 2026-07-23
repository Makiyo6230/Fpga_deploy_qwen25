#ifndef FPGA_BUFFERS_H_
#define FPGA_BUFFERS_H_

#include <stddef.h>
#include <stdint.h>

#include "fpga_status.h"

#define FPGA_BUFFER_ALIGNMENT 64U
#define FPGA_HIDDEN_SIZE 896U
#define FPGA_BF16_BYTES 2U
#define FPGA_ACTIVATION_BYTES (16U * 1024U * 1024U)
#define FPGA_WORKSPACE_BYTES (32U * 1024U * 1024U)
#define FPGA_WEIGHT_BYTES (64U * 1024U * 1024U)
#define FPGA_WEIGHT_RMS_BYTES (FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES)

typedef struct {
    void *addr;
    size_t bytes;
} fpga_buffer_t;

typedef struct {
    fpga_buffer_t activation_a;
    fpga_buffer_t activation_b;
    fpga_buffer_t workspace;
    fpga_buffer_t weights;
    fpga_buffer_t output;
} fpga_buffer_pool_t;

fpga_status_t fpga_buffers_init(fpga_buffer_pool_t *pool);
void fpga_flush_buffer(const fpga_buffer_t *buffer);
void fpga_invalidate_buffer(const fpga_buffer_t *buffer);

#endif
