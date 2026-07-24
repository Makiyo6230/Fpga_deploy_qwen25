#include "ip_registry.h"

#include "fpga_platform_config.h"

#ifdef XILINX_STANDALONE
#include "xil_printf.h"
#endif

#ifndef FPGA_RMSNORM_BASEADDR
#define FPGA_RMSNORM_BASEADDR 0UL
#endif

#ifndef FPGA_LINEAR_BASEADDR
#define FPGA_LINEAR_BASEADDR 0UL
#endif

#ifndef FPGA_ATTENTION_BASEADDR
#define FPGA_ATTENTION_BASEADDR 0UL
#endif

#ifndef FPGA_MLP_BASEADDR
#define FPGA_MLP_BASEADDR 0UL
#endif

#ifndef FPGA_ADD_BASEADDR
#define FPGA_ADD_BASEADDR 0UL
#endif

#ifndef FPGA_EMBEDDING_BASEADDR
#define FPGA_EMBEDDING_BASEADDR 0UL
#endif

#ifndef FPGA_QKV_PROJECTION_BASEADDR
#define FPGA_QKV_PROJECTION_BASEADDR 0UL
#endif

#ifndef FPGA_ROPE_BASEADDR
#define FPGA_ROPE_BASEADDR 0UL
#endif

#ifndef FPGA_KV_CACHE_BASEADDR
#define FPGA_KV_CACHE_BASEADDR 0UL
#endif

#ifndef FPGA_GQA_REPEAT_BASEADDR
#define FPGA_GQA_REPEAT_BASEADDR 0UL
#endif

#ifndef FPGA_QK_SOFTMAX_BASEADDR
#define FPGA_QK_SOFTMAX_BASEADDR 0UL
#endif

#ifndef FPGA_ATTENTION_VALUE_BASEADDR
#define FPGA_ATTENTION_VALUE_BASEADDR 0UL
#endif

#ifndef FPGA_ATTENTION_OUT_PROJ_BASEADDR
#define FPGA_ATTENTION_OUT_PROJ_BASEADDR 0UL
#endif

#ifndef FPGA_SILU_BASEADDR
#define FPGA_SILU_BASEADDR 0UL
#endif

#ifndef FPGA_LM_HEAD_BASEADDR
#define FPGA_LM_HEAD_BASEADDR 0UL
#endif

#ifndef FPGA_SWIGLU_MLP_BASEADDR
#define FPGA_SWIGLU_MLP_BASEADDR 0UL
#endif

static const fpga_ip_entry_t g_ip_registry[FPGA_IP_COUNT] = {
    {"rmsnorm", FPGA_RMSNORM_BASEADDR, 0U, FPGA_RMSNORM_BASEADDR != 0UL},
    {"linear", FPGA_LINEAR_BASEADDR, 0U, FPGA_LINEAR_BASEADDR != 0UL},
    {"attention", FPGA_ATTENTION_BASEADDR, 0U, FPGA_ATTENTION_BASEADDR != 0UL},
    {"mlp", FPGA_MLP_BASEADDR, 0U, FPGA_MLP_BASEADDR != 0UL},
    {"add", FPGA_ADD_BASEADDR, 0U, FPGA_ADD_BASEADDR != 0UL},
    {"embedding", FPGA_EMBEDDING_BASEADDR, 0U, FPGA_EMBEDDING_BASEADDR != 0UL},
    {"qkv_projection", FPGA_QKV_PROJECTION_BASEADDR, 0U, FPGA_QKV_PROJECTION_BASEADDR != 0UL},
    {"rope", FPGA_ROPE_BASEADDR, 0U, FPGA_ROPE_BASEADDR != 0UL},
    {"kv_cache", FPGA_KV_CACHE_BASEADDR, 0U, FPGA_KV_CACHE_BASEADDR != 0UL},
    {"gqa_repeat", FPGA_GQA_REPEAT_BASEADDR, 0U, FPGA_GQA_REPEAT_BASEADDR != 0UL},
    {"qk_softmax", FPGA_QK_SOFTMAX_BASEADDR, 0U, FPGA_QK_SOFTMAX_BASEADDR != 0UL},
    {"attention_value", FPGA_ATTENTION_VALUE_BASEADDR, 0U, FPGA_ATTENTION_VALUE_BASEADDR != 0UL},
    {"attention_out_proj", FPGA_ATTENTION_OUT_PROJ_BASEADDR, 0U, FPGA_ATTENTION_OUT_PROJ_BASEADDR != 0UL},
    {"silu", FPGA_SILU_BASEADDR, 0U, FPGA_SILU_BASEADDR != 0UL},
    {"lm_head", FPGA_LM_HEAD_BASEADDR, 0U, FPGA_LM_HEAD_BASEADDR != 0UL},
    {"swiglu_mlp", FPGA_SWIGLU_MLP_BASEADDR, 0U, FPGA_SWIGLU_MLP_BASEADDR != 0UL}
};

const fpga_ip_entry_t *fpga_ip_get(fpga_ip_id_t id)
{
    if ((unsigned int)id >= (unsigned int)FPGA_IP_COUNT) {
        return 0;
    }
    return &g_ip_registry[id];
}

void fpga_ip_print_registry(void)
{
#ifdef XILINX_STANDALONE
    unsigned int i;
    xil_printf("\r\n[FPGA IP registry]\r\n");
    for (i = 0; i < (unsigned int)FPGA_IP_COUNT; ++i) {
        xil_printf("%s base=0x%08lx available=%lu\r\n",
                   g_ip_registry[i].name,
                   (unsigned long)g_ip_registry[i].baseaddr,
                   (unsigned long)g_ip_registry[i].available);
    }
#endif
}
