# 
# Usage: To re-create this platform project launch xsct with below options.
# xsct D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_wrapper\platform.tcl
# 
# OR launch xsct and run below command.
# source D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_wrapper\platform.tcl
# 
# To create the platform in a different location, modify the -out option of "platform create" command.
# -out option specifies the output directory of the platform project.

platform create -name {llm_wrapper}\
-hw {D:\FPGA_PRO\llme_SDWeight_proj\rmsnorm_axu9egkv_gqa_lmhead\llm_wrapper.xsa}\
-arch {64-bit} -fsbl-target {psu_cortexa53_0} -out {D:/FPGA_PRO/llme_SDWeight_proj/llm_sd_workspace}

platform write
domain create -name {standalone_psu_cortexa53_0} -display-name {standalone_psu_cortexa53_0} -os {standalone} -proc {psu_cortexa53_0} -runtime {cpp} -arch {64-bit} -support-app {empty_application}
platform generate -domains 
platform active {llm_wrapper}
domain active {zynqmp_fsbl}
domain active {zynqmp_pmufw}
domain active {standalone_psu_cortexa53_0}
platform generate -quick
domain active {zynqmp_pmufw}
bsp reload
bsp reload
domain active {zynqmp_fsbl}
bsp reload
domain active {standalone_psu_cortexa53_0}
bsp reload
bsp setlib -name lwip211 -ver 1.5
bsp setlib -name xilffs -ver 4.5
bsp write
bsp reload
catch {bsp regenerate}
domain active {zynqmp_pmufw}
bsp reload
platform clean
platform generate
platform active {llm_wrapper}
domain active {standalone_psu_cortexa53_0}
bsp reload
bsp reload
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform active {llm_wrapper}
platform clean
platform generate
platform active {llm_wrapper}
platform clean
platform generate
platform active {llm_wrapper}
platform clean
platform generate
platform active {llm_wrapper}
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform active {llm_wrapper}
platform config -updatehw {D:/FPGA_PRO/llme_SDWeight_proj/rmsnorm_axu9egkv_gqa_lmhead/llm_wrapper.xsa}
platform clean
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform clean
platform generate
platform active {llm_wrapper}
platform config -updatehw {D:/FPGA_PRO/llme_SDWeight_proj/rmsnorm_axu9egkv_gqa_lmhead/llm_wrapper.xsa}
platform clean
platform generate
platform clean
platform generate
