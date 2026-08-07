# Export the revised qwen25_jxp module 05/08 HLS kernels as Vivado IP.
#
# Inputs:
#   JXP_ROOT       optional, defaults to D:/master/yan/LLM/qwen25_jxp
#   HLS_WORK_ROOT  optional, defaults to ${JXP_ROOT}/hls_export_work
#
# Outputs:
#   ${HLS_WORK_ROOT}/qwen25_rope_bf16_prj/solution1/impl/ip
#   ${HLS_WORK_ROOT}/qwen25_attn_bf16_prj/solution1/impl/ip

set default_jxp_root {D:/master/yan/LLM/qwen25_jxp}

if {[info exists ::env(JXP_ROOT)]} {
    set jxp_root $::env(JXP_ROOT)
} else {
    set jxp_root $default_jxp_root
}

if {[info exists ::env(HLS_WORK_ROOT)]} {
    set work_root $::env(HLS_WORK_ROOT)
} else {
    set work_root [file join $jxp_root hls_export_work]
}

file mkdir $work_root

proc export_hls_ip {name top src_dir src_file header_file tb_files} {
    global work_root

    set saved_dir [pwd]
    cd $work_root
    set project_name "${name}_prj"
    open_project -reset $project_name
    set_top $top
    add_files [file join $src_dir $src_file]
    add_files [file join $src_dir $header_file]
    foreach tb_file $tb_files {
        add_files -tb [file join $src_dir $tb_file]
    }

    open_solution -reset solution1
    set_part {xczu9eg-ffvb1156-2-i}
    create_clock -period 10 -name default

    csim_design -clean
    csynth_design
    set export_status [catch {export_design -rtl verilog -format ip_catalog} export_msg]
    if {$export_status != 0} {
        set ip_dir [file join $work_root $project_name solution1 impl ip]
        set pack_tcl [file join $ip_dir run_ippack.tcl]
        if {![file exists $pack_tcl]} {
            error $export_msg
        }
        set fh [open $pack_tcl r]
        set pack_text [read $fh]
        close $fh
        regsub {set Revision[ \t]+"[0-9]+"} $pack_text {set Revision    "1"} pack_text
        set fh [open $pack_tcl w]
        puts -nonewline $fh $pack_text
        close $fh
        puts "WARN: export_design failed for $name; retrying IP packager with safe core_revision=1"
        set saved_pack_dir [pwd]
        cd $ip_dir
        set vivado_bin {D:/Xilinx/Vivado/2021.1/bin/vivado.bat}
        set pack_status [catch {exec cmd /c $vivado_bin -mode batch -source run_ippack.tcl} pack_msg]
        cd $saved_pack_dir
        if {$pack_status != 0} {
            puts $pack_msg
            error "IP packager retry failed for $name"
        }
    }
    close_project
    cd $saved_dir

    puts "HLS_EXPORT_${name}=PASS"
}

export_hls_ip \
    qwen25_rope_bf16 \
    qwen25_rope_bf16 \
    [file join $jxp_root qwen25_rope] \
    rope.cpp \
    rope.h \
    {rope_test.cpp rope_test_BF16_00_00.h rope_test_BF16_07_00.h}

export_hls_ip \
    qwen25_attn_bf16 \
    qwen25_attn_bf16 \
    [file join $jxp_root qwen25_attn] \
    attn.cpp \
    attn.h \
    {attn_test.cpp ../qwen25_attn_prefill/attn_test_BF16_00_00.h ../qwen25_attn_decode/attn_test_BF16_07_00.h}

puts "HLS_EXPORT_QWEN25_JXP_0508=PASS"
