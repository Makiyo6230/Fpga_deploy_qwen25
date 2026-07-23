#ifndef FPGA_STATUS_H_
#define FPGA_STATUS_H_

typedef enum {
    FPGA_STATUS_OK = 0,
    FPGA_STATUS_ERROR = 1,
    FPGA_STATUS_BAD_REQUEST = 2,
    FPGA_STATUS_UNSUPPORTED = 3,
    FPGA_STATUS_TIMEOUT = 4,
    FPGA_STATUS_IP_NOT_READY = 5
} fpga_status_t;

#endif

