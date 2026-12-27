# Builds the program without MounRiver Studio:  powershell -ExecutionPolicy Bypass -File build.ps1
# Result: obj\CH591R-USB.hex. Pass -Define NAME to define a symbol, -Keep NAME to keep an unused function.
param([string]$Gcc, [string[]]$Define = @(), [string]$Out = "obj", [string]$Keep)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
if (-not $Gcc) {
    $places = @("$env:LOCALAPPDATA\wch-tools\RISC-V Embedded GCC12\bin", "C:\MounRiver\MounRiver_Studio*\resources\app\resources\win32\components\WCH\Toolchain\RISC-V Embedded GCC12\bin")
    $Gcc = Get-Item ($places | ForEach-Object { "$_\riscv-wch-elf-gcc.exe" }) -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName
    if (-not $Gcc) { throw "riscv-wch-elf-gcc.exe was not found. Unpack 'RISC-V Embedded GCC12.7z' from MounRiver Studio, or pass its path with -Gcc." }
}
$bin = Split-Path $Gcc
New-Item -ItemType Directory -Force $Out | Out-Null
$name = "CH591R-USB"
if ($Keep) { $options_keep = @("-Wl,-u,$Keep") } else { $options_keep = @() }
$sources = Get-ChildItem User\*.c, StdPeriphDriver\*.c, RVMSIS\*.c, Startup\*.S | Resolve-Path -Relative
$options = "-march=rv32imac_zicsr -mabi=ilp32 -mcmodel=medany -msmall-data-limit=8 -mno-save-restore -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -std=gnu99 -g".Split(" ")
$options += @("-IUser", "-IStdPeriphDriver/inc", "-IRVMSIS") + ($Define | ForEach-Object { "-D$_" })
& $Gcc @options @options_keep -Wall -Wno-comment -T Ld/Link.ld -nostartfiles "-Wl,--gc-sections,-Map=$Out/$name.map,--print-memory-usage" --specs=nano.specs --specs=nosys.specs -o "$Out/$name.elf" $sources -LStdPeriphDriver -lISP592
if ($LASTEXITCODE) { exit 1 }
& "$bin\riscv-wch-elf-objcopy.exe" -O ihex "$Out/$name.elf" "$Out/$name.hex"
& "$bin\riscv-wch-elf-objdump.exe" -d "$Out/$name.elf" | Out-File -Encoding ascii "$Out/$name.lst"
"Built $Out\$name.hex"
