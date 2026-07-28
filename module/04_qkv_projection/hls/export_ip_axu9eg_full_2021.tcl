# Generate the full QKV IP packaging workspace for AXU9EGB.
# Invoke through export_ip_axu9eg_2021.ps1 to patch Vivado 2021.1 revision.

open_project m4u
open_solution f
export_design \
    -format ip_catalog \
    -rtl verilog \
    -vendor user.org \
    -library qkv \
    -version 3.0 \
    -display_name "QKV Projection AXU9EGB BF16" \
    -description "BF16-storage fp32-accumulate Qwen2.5 QKV for AXU9EGB"
exit
