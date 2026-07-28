param(
    [string]$VitisHls = "D:\Vitis_HLS\2021.1\bin\vitis_hls.bat",
    [string]$Vivado = "D:\Vivado\2021.1\bin\vivado.bat"
)
$ErrorActionPreference = "Stop"
$Impl = Join-Path $PSScriptRoot "m10u\f\impl\ip"
$PackTcl = Join-Path $Impl "run_ippack.tcl"
$Generated = Join-Path $Impl "user_org_llm_attention_output_projection_3_0.zip"
$Export = Join-Path $PSScriptRoot "export_axu9eg_full_2021"
$Output = Join-Path $Export "attention_output_projection_axu9eg_ip.zip"
$Repo = Join-Path $Export "attention_output_projection_ip"

Push-Location $PSScriptRoot
try { & $VitisHls -f export_ip_axu9eg_full_2021.tcl } finally { Pop-Location }
if (-not (Test-Path $PackTcl)) { throw "Missing $PackTcl" }
$Text = Get-Content $PackTcl -Raw
$Text = $Text -replace 'set Revision\s+"[0-9]+"', 'set Revision    "1"'
Set-Content $PackTcl $Text -Encoding ASCII
Push-Location $Impl
try {
    & $Vivado -notrace -mode batch -source run_ippack.tcl
    if ($LASTEXITCODE -ne 0) { throw "Vivado packaging failed: $LASTEXITCODE" }
} finally { Pop-Location }
if (-not (Test-Path $Generated)) { throw "Missing $Generated" }
New-Item -ItemType Directory -Path $Export -Force | Out-Null
Copy-Item $Generated $Output -Force
if (Test-Path $Repo) { Remove-Item $Repo -Recurse -Force }
Expand-Archive $Output $Repo
Write-Host "Exported AXU9EGB IP: $Output"
