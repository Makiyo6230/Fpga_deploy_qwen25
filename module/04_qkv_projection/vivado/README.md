# Vivado integration

`integrate_m4_m10.tcl` creates the verified unified AXU9EGB design containing
Modules 4, 10 and 11. The script expects all three module IP repositories.

```powershell
vivado -mode batch -source integrate_m4_m10.tcl -tclargs `
  <base_project.xpr> <target_project_dir> <Fpga_deploy_qwen25_root>
```

Generated `.xpr`, `.runs`, `.cache`, `.gen`, bitstream and XSA are deliberately
not part of this module PR drop. Use the separate hardware release bundle for
the validated binary artifacts.
