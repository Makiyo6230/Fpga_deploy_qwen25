#ifndef IP_REGISTRY_H_
#define IP_REGISTRY_H_

#include <stdint.h>

typedef struct {
    const char *name;
    uintptr_t baseaddr;
    uint32_t device_id;
    uint32_t available;
} fpga_ip_entry_t;

typedef enum {
    FPGA_IP_RMSNORM = 0,
    FPGA_IP_LINEAR = 1,
    FPGA_IP_ATTENTION = 2,
    FPGA_IP_MLP = 3,
    FPGA_IP_ADD = 4,
    FPGA_IP_EMBEDDING = 5,
    FPGA_IP_QKV_PROJECTION = 6,
    FPGA_IP_ROPE = 7,
    FPGA_IP_KV_CACHE = 8,
    FPGA_IP_GQA_REPEAT = 9,
    FPGA_IP_QK_SOFTMAX = 10,
    FPGA_IP_ATTENTION_VALUE = 11,
    FPGA_IP_ATTENTION_OUT_PROJ = 12,
    FPGA_IP_SILU = 13,
    FPGA_IP_LM_HEAD = 14,
    FPGA_IP_SWIGLU_MLP = 15,
    FPGA_IP_COUNT = 16
} fpga_ip_id_t;

const fpga_ip_entry_t *fpga_ip_get(fpga_ip_id_t id);
void fpga_ip_print_registry(void);

#endif
