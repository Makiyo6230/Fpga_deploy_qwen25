#ifndef FPGA_PROTOCOL_H_
#define FPGA_PROTOCOL_H_

#include <stdint.h>

#define FPGA_PROTOCOL_REQUEST_MAGIC "OFQWNRQ1"
#define FPGA_PROTOCOL_RESPONSE_MAGIC "OFQWNRP1"
#define FPGA_PROTOCOL_PORT 50052U

typedef enum {
    FPGA_OP_PING = 0,
    FPGA_OP_RUN_RMSNORM = 1,
    FPGA_OP_RUN_LINEAR = 2,
    FPGA_OP_RUN_ATTENTION = 3,
    FPGA_OP_RUN_MLP = 4,
    FPGA_OP_RUN_ADD = 5,
    FPGA_OP_RUN_EMBEDDING = 10,
    FPGA_OP_RUN_QKV_PROJECTION = 11,
    FPGA_OP_RUN_ROPE = 12,
    FPGA_OP_RUN_KV_CACHE_UPDATE = 13,
    FPGA_OP_RUN_GQA_REPEAT = 14,
    FPGA_OP_RUN_QK_SOFTMAX = 15,
    FPGA_OP_RUN_ATTENTION_VALUE = 16,
    FPGA_OP_RUN_ATTENTION_OUT_PROJ = 17,
    FPGA_OP_RUN_SILU = 18,
    FPGA_OP_RUN_SWIGLU_MLP = 19,
    FPGA_OP_RUN_LM_HEAD = 20,
    FPGA_OP_RUN_QWEN_LAYER = 100,
    FPGA_OP_RUN_PREFILL_BLOCK = 101,
    FPGA_OP_RUN_DECODE_ONE_TOKEN = 102
} fpga_opcode_t;

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t opcode;
    uint32_t flags;
    uint32_t payload_bytes;
    uint32_t reserved0;
} fpga_request_header_t;

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t status;
    uint32_t payload_bytes;
    /* Running PS-side per-opcode averages; the header size is unchanged. */
    uint32_t hw_time_us;
    uint32_t total_time_us;
} fpga_response_header_t;

#endif
