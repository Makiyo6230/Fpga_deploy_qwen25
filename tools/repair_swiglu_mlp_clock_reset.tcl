# Repair SwiGLU MLP clock/reset by reusing the known-good QKV clock/reset nets.
#
# Usage in Vivado Tcl Console:
#   source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/repair_swiglu_mlp_clock_reset.tcl
# or:
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/repair_swiglu_mlp_clock_reset.tcl

proc _one_pin {name} {
    set pins [get_bd_pins -quiet $name]
    if {[llength $pins] != 1} {
        error "Expected exactly one pin '$name', got $pins"
    }
    return [lindex $pins 0]
}

proc _pin_net {name} {
    set pin [_one_pin $name]
    set nets [get_bd_nets -quiet -of_objects $pin]
    if {[llength $nets] != 1} {
        error "Expected pin '$name' to be on exactly one net, got $nets"
    }
    return [lindex $nets 0]
}

proc _move_pin_to_net {source_pin target_pin} {
    set source_net [_pin_net $source_pin]
    set target [_one_pin $target_pin]
    set target_nets [get_bd_nets -quiet -of_objects $target]
    if {[llength $target_nets] == 1} {
        set target_net [lindex $target_nets 0]
        if {$target_net eq $source_net} {
            puts "KEEP: $target_pin already on $source_net"
            return
        }
        disconnect_bd_net $target_net $target
        puts "DISCONNECT: $target_pin from $target_net"
    }
    connect_bd_net -net $source_net $target
    puts "CONNECT: $target_pin -> $source_net"
}

set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] != 1} {
    error "Expected exactly one system_wrapper.bd, got: $bd_file"
}
open_bd_design [lindex $bd_file 0]

_move_pin_to_net qkv_proj_0/ap_clk swiglu_mlp_0/ap_clk
_move_pin_to_net qkv_proj_0/ap_rst_n swiglu_mlp_0/ap_rst_n

validate_bd_design
save_bd_design
puts "REPAIR_SWIGLU_MLP_CLOCK_RESET=PASS"
