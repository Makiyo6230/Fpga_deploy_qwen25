# PS software

The production integration target is `ps_runtime/src/op_add.c`.
`bringup_only/lwip_m11_raw_server.c` and the JL2121 BSP patch are retained only
as real-board validation evidence; do not register another production TCP
server or port.
