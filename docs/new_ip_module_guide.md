# New IP Module Guide

New FPGA modules should be integrated only through the maintained framework path:

```text
ps_runtime/src/fpga_tcp_server.c
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_<module>.c
  -> orin_runtime/<module>_backend.py
```

Required steps:

```text
1. Add or update the protocol opcode in ps_runtime/include/fpga_protocol.h.
2. Add a focused operator wrapper under ps_runtime/src/.
3. Dispatch the opcode in ps_runtime/src/fpga_runtime.c.
4. Add the Orin-side backend/client adapter.
5. Add a socket-level smoke test under tools/.
6. Document the IP register map under pl_ips/.
```

Do not add new bring-up echo servers or raw single-op TCP servers. The old
bring-up/raw RMSNorm paths have been removed.
