#include "fpga_runtime.h"
#include "ip_registry.h"

#ifdef XILINX_STANDALONE
#include "xil_printf.h"
#endif

int main(void)
{
    fpga_runtime_t runtime;
    fpga_status_t status = fpga_runtime_init(&runtime);

#ifdef XILINX_STANDALONE
    xil_printf("\r\n[BOOT] Fpga_deploy_qwen25 PS runtime\r\n");
    fpga_ip_print_registry();
    xil_printf("runtime init status=%lu\r\n", (unsigned long)status);
#endif

    /*
     * Integration point:
     *   Replace this idle loop with lwIP startup and fpga_runtime_dispatch().
     */
    while (1) {
        (void)status;
    }

    return 0;
}

