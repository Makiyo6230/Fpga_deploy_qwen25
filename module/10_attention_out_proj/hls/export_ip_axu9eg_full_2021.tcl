open_project m10u
open_solution f
export_design \
    -format ip_catalog \
    -rtl verilog \
    -vendor user.org \
    -library llm \
    -version 3.0 \
    -display_name "Attention Output Projection AXU9EGB BF16" \
    -description "BF16-storage fp32-accumulate Qwen2.5 o_proj for AXU9EGB"
exit
