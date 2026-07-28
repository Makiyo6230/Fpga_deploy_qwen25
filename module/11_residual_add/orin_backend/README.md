# Orin backend

Files under `bringup_only/` produced the verified raw TCP and Qwen 8-token
board result. Production integration must port the same tensor conversion to
the maintained `OFQWNRQ1` `FpgaRuntimeClient` path on port 50052.
