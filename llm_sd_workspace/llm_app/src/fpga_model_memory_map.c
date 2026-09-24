#include "fpga_model_memory_map.h"

#include <stdint.h>

#define FPGA_MODEL_ADDR_ALIGNMENT 64ULL

static uint32_t range_end(uint64_t addr, uint64_t bytes, uint64_t *end)
{
    if (end == 0 || bytes == 0ULL || addr > UINT64_MAX - bytes) {
        return 0U;
    }
    *end = addr + bytes;
    return 1U;
}

static uint32_t aligned_addr(uint64_t addr)
{
    return (addr & (FPGA_MODEL_ADDR_ALIGNMENT - 1ULL)) == 0ULL ? 1U : 0U;
}

uint32_t fpga_model_memory_map_range_in_model_ddr(uint64_t addr, uint64_t bytes)
{
    uint64_t end;

    if (range_end(addr, bytes, &end) == 0U) {
        return 0U;
    }
    return addr >= FPGA_MODEL_DDR_BASE_ADDR && end <= FPGA_MODEL_DDR_END_ADDR ? 1U : 0U;
}

static fpga_status_t validate_runtime_sections(void)
{
#ifdef XILINX_STANDALONE
    extern char __bss_end__[];
    extern char _heap_end[];
    extern char _end[];

    if ((uint64_t)(uintptr_t)__bss_end__ >= FPGA_MODEL_APP_DDR_END_ADDR ||
        (uint64_t)(uintptr_t)_heap_end >= FPGA_MODEL_APP_DDR_END_ADDR ||
        (uint64_t)(uintptr_t)_end >= FPGA_MODEL_APP_DDR_END_ADDR) {
        return FPGA_STATUS_ERROR;
    }
#endif
    return FPGA_STATUS_OK;
}

fpga_status_t fpga_model_memory_map_validate(void)
{
    if (FPGA_MODEL_APP_DDR_END_ADDR != FPGA_MODEL_DDR_BASE_ADDR) {
        return FPGA_STATUS_ERROR;
    }
    if (FPGA_MODEL_DDR_END_ADDR != 0x7FF00000ULL) {
        return FPGA_STATUS_ERROR;
    }
    if (FPGA_MODEL_SHARED_BASE_ADDR != FPGA_MODEL_DDR_BASE_ADDR ||
        FPGA_MODEL_SHARED_END_ADDR > FPGA_MODEL_LAYER_BASE_ADDR) {
        return FPGA_STATUS_ERROR;
    }
    if (FPGA_MODEL_LAYER_END_ADDR != FPGA_MODEL_FINAL_NORM_ADDR) {
        return FPGA_STATUS_ERROR;
    }
    if (FPGA_MODEL_FINAL_NORM_END_ADDR > FPGA_MODEL_ROPE_COS_ADDR ||
        FPGA_MODEL_ROPE_SIN_ADDR != FPGA_MODEL_ROPE_COS_ADDR + FPGA_MODEL_ROPE_TABLE_BYTES ||
        FPGA_MODEL_ROPE_END_ADDR != 0x7BC81000ULL ||
        FPGA_MODEL_ROPE_END_ADDR > FPGA_MODEL_DDR_END_ADDR) {
        return FPGA_STATUS_ERROR;
    }
    if (aligned_addr(FPGA_MODEL_SHARED_BASE_ADDR) == 0U ||
        aligned_addr(FPGA_MODEL_LAYER_BASE_ADDR) == 0U ||
        aligned_addr(FPGA_MODEL_FINAL_NORM_ADDR) == 0U ||
        aligned_addr(FPGA_MODEL_ROPE_COS_ADDR) == 0U ||
        aligned_addr(FPGA_MODEL_ROPE_SIN_ADDR) == 0U) {
        return FPGA_STATUS_ERROR;
    }
    if (fpga_model_memory_map_range_in_model_ddr(
            FPGA_MODEL_SHARED_BASE_ADDR,
            FPGA_MODEL_SHARED_BYTES) == 0U ||
        fpga_model_memory_map_range_in_model_ddr(
            FPGA_MODEL_LAYER_BASE_ADDR,
            FPGA_MODEL_LAYER_REGION_BYTES) == 0U ||
        fpga_model_memory_map_range_in_model_ddr(
            FPGA_MODEL_FINAL_NORM_ADDR,
            FPGA_MODEL_FINAL_NORM_BYTES) == 0U ||
        fpga_model_memory_map_range_in_model_ddr(
            FPGA_MODEL_ROPE_COS_ADDR,
            FPGA_MODEL_ROPE_TOTAL_BYTES) == 0U) {
        return FPGA_STATUS_ERROR;
    }
    return validate_runtime_sections();
}
