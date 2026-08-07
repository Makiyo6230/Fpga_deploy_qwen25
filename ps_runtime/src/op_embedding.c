#include "op_embedding.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"
#include "op_lm_head.h"

#define EMBED_CTRL_AP_CTRL 0x00U
#define EMBED_CTRL_INPUT_IDS 0x10U
#define EMBED_CTRL_EMBEDDING_TABLE 0x1CU
#define EMBED_CTRL_OUTPUT_R 0x28U
#define EMBED_CTRL_TOKEN_COUNT 0x34U
#define EMBED_CTRL_HIDDEN_SIZE 0x3CU
#define EMBED_CTRL_VOCAB_SIZE 0x44U
#define EMBED_CTRL_STATUS 0x4CU
#define EMBED_IP_TIMEOUT_POLLS 100000000U

#ifdef XILINX_STANDALONE
#include "xil_io.h"

static void write_addr64(uint32_t base, uint32_t offset, uintptr_t address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}

static int valid_shape(uint32_t hidden_size, uint32_t vocab_size)
{
    return hidden_size == EMBEDDING_HIDDEN_SIZE && vocab_size == EMBEDDING_VOCAB_SIZE;
}
#endif

void op_embedding_get_state(embedding_state_t *state)
{
    lm_head_state_t lm_state;

    if (state == 0) {
        return;
    }
    op_lm_head_get_state(&lm_state);
    state->ready = lm_state.ready;
    state->upload_active = lm_state.upload_active;
    state->hidden_size = lm_state.hidden_size;
    state->vocab_size = lm_state.vocab_size;
    state->total_bytes = lm_state.total_bytes;
    state->next_offset = lm_state.next_offset;
}

fpga_status_t op_embedding_load_weight(
    const fpga_buffer_t *chunk,
    embedding_weight_params_t *params)
{
    lm_head_weight_params_t lm_params;

    if (params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    lm_params.flags = params->flags;
    lm_params.hidden_size = params->hidden_size;
    lm_params.vocab_size = params->vocab_size;
    lm_params.total_bytes = params->total_bytes;
    lm_params.offset = params->offset;
    return op_lm_head_load_weight(chunk, &lm_params);
}

fpga_status_t op_embedding_run(
    const fpga_buffer_t *token_ids,
    fpga_buffer_t *output,
    embedding_params_t *params)
{
#ifdef XILINX_STANDALONE
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_EMBEDDING);
    lm_head_state_t weight_state;
    uint32_t control_base;
    uint32_t polls;
    uint32_t module_status;
    const uint32_t expected_token_bytes =
        params != 0 ? params->token_count * EMBEDDING_TOKEN_ID_BYTES : 0U;
    const uint32_t expected_output_bytes =
        params != 0 ? params->token_count * params->hidden_size * EMBEDDING_ELEMENT_BYTES : 0U;

    if (token_ids == 0 || output == 0 || params == 0 ||
        token_ids->addr == 0 || output->addr == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    params->output_bytes = 0U;
    params->status = EMBEDDING_STATUS_ERROR;

    if (!valid_shape(params->hidden_size, params->vocab_size) ||
        params->token_count == 0U ||
        params->token_count > EMBEDDING_MAX_TOKENS ||
        token_ids->bytes != expected_token_bytes ||
        output->bytes < expected_output_bytes ||
        op_lm_head_weight_storage_addr() == 0 ||
        op_lm_head_weight_storage_bytes() < EMBEDDING_WEIGHT_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    op_lm_head_get_state(&weight_state);
    if (weight_state.ready == 0U) {
        params->status = EMBEDDING_STATUS_NOT_READY;
        return FPGA_STATUS_OK;
    }
    if (ip == 0 || ip->available == 0U || ip->baseaddr == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    control_base = (uint32_t)ip->baseaddr;
    fpga_flush_buffer(token_ids);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);

    write_addr64(control_base, EMBED_CTRL_INPUT_IDS, (uintptr_t)token_ids->addr);
    write_addr64(control_base, EMBED_CTRL_EMBEDDING_TABLE, (uintptr_t)op_lm_head_weight_storage_addr());
    write_addr64(control_base, EMBED_CTRL_OUTPUT_R, (uintptr_t)output->addr);
    Xil_Out32(control_base + EMBED_CTRL_TOKEN_COUNT, params->token_count);
    Xil_Out32(control_base + EMBED_CTRL_HIDDEN_SIZE, params->hidden_size);
    Xil_Out32(control_base + EMBED_CTRL_VOCAB_SIZE, params->vocab_size);

    Xil_Out32(control_base + EMBED_CTRL_AP_CTRL, 1U);
    for (polls = 0U; polls < EMBED_IP_TIMEOUT_POLLS; ++polls) {
        if ((Xil_In32(control_base + EMBED_CTRL_AP_CTRL) & 0x2U) != 0U) {
            break;
        }
    }
    if (polls == EMBED_IP_TIMEOUT_POLLS) {
        return FPGA_STATUS_TIMEOUT;
    }

    module_status = Xil_In32(control_base + EMBED_CTRL_STATUS);
    params->status = module_status == 0U ? EMBEDDING_STATUS_OK : EMBEDDING_STATUS_ERROR;
    if (params->status == EMBEDDING_STATUS_OK) {
        fpga_invalidate_buffer(output);
        params->output_bytes = expected_output_bytes;
    }
    return FPGA_STATUS_OK;
#else
    (void)token_ids;
    (void)output;
    (void)params;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
