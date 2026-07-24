#include "fpga_runtime.h"
#include "ip_registry.h"

#ifdef XILINX_STANDALONE
#include "xil_printf.h"

#if defined(__GNUC__)
#define FPGA_WEAK __attribute__((weak))
#else
#define FPGA_WEAK
#endif

void fpga_platform_init(void) FPGA_WEAK;
void fpga_platform_poll(void) FPGA_WEAK;

void fpga_platform_init(void)
{
}

void fpga_platform_poll(void)
{
}

int start_application(void);
#endif

int main(void)
{
#ifdef XILINX_STANDALONE
    fpga_status_t status;

    xil_printf("\r\n[BOOT] Fpga_deploy_qwen25 PS runtime\r\n");
    fpga_platform_init();
    fpga_ip_print_registry();
    status = start_application() == 0 ? FPGA_STATUS_OK : FPGA_STATUS_ERROR;
    xil_printf("runtime start status=%lu\r\n", (unsigned long)status);
#else
    fpga_runtime_t runtime;
    fpga_status_t status = fpga_runtime_init(&runtime);

    if (status == FPGA_STATUS_OK) {
        status = fpga_tcp_server_start(&runtime);
    }
#endif

    while (1) {
#ifdef XILINX_STANDALONE
        fpga_platform_poll();
#endif
        (void)status;
    }

    return 0;
}
