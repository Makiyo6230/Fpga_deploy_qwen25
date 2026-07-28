open_project m11u
open_solution f
export_design \
    -format ip_catalog \
    -rtl verilog \
    -vendor user.org \
    -library llm \
    -version 3.0 \
    -display_name "Attention Residual Add AXU9EGB BF16" \
    -description "BF16-storage fp32-add Qwen2.5 residual add for AXU9EGB"
exit
