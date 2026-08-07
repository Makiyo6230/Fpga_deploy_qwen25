proc env_or_default {name default_value} {
    if {[info exists ::env($name)] && $::env($name) ne ""} {
        return $::env($name)
    }
    return $default_value
}

set default_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"
set default_xsa "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/system_wrapper_wrapper.xsa"
set base_xpr [file normalize [env_or_default BASE_XPR $default_xpr]]
set out_xsa [file normalize [env_or_default OUT_XSA $default_xsa]]

open_project $base_xpr
set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] != 1} {
    error "Expected exactly one system_wrapper.bd, got: $bd_file"
}
open_bd_design [lindex $bd_file 0]
validate_bd_design
save_bd_design
generate_target all [get_files [lindex $bd_file 0]]
write_hw_platform -fixed -force -file $out_xsa

puts "EXPORT_CURRENT_VIVADO_XSA=PASS $out_xsa"
