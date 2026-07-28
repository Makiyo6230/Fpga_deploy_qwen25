# Orin backend status

The QKV FPGA kernel is board-verified, but the maintained `OFQWNRQ1` runtime
backend is not implemented in this module drop. Integration must add the Q/K/V
weight and bias payload/residency contract before wiring the backend.
