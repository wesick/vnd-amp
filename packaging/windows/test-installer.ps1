# Installs over an older copy, loads the plugin, tries again while it is open, and uninstalls. For a disposable machine (CI).
param([Parameter(Mandatory)][string]$Installer, [Parameter(Mandatory)][string]$Payload)
$ErrorActionPreference = 'Stop'
function Check($ok, $what) { if ($ok) { "ok    $what" } else { throw "FAIL  $what" } }
function Run($exe, $a) { (Start-Process $exe $a -Wait -PassThru).ExitCode }
$all = "$env:CommonProgramFiles\VST3\VND AMPS.vst3"; $own = "$env:LOCALAPPDATA\Programs\Common\VST3\VND AMPS.vst3"
$dll = 'Contents\x86_64-win\VND AMPS.vst3'; $key = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\VND AMPS'
$want = (Get-FileHash "$Payload\VND AMPS.vst3\$dll").Hash
foreach ($d in $all, $own) { New-Item -ItemType Directory -Force "$d\Contents\x86_64-win" | Out-Null; Set-Content "$d\$dll" 'old'; Set-Content "$d\stale.txt" 'old' }
Check ((Run $Installer '/S') -eq 0) 'installs'
foreach ($d in $all, $own) {
    Check ((Get-FileHash "$d\$dll").Hash -eq $want) "the new plugin is in $d"
    Check (!(Test-Path "$d\stale.txt") -and !(Test-Path "$d.old")) 'nothing of the older copy is left'
}
$app = Get-ItemProperty $key
Check ($app.DisplayName -eq 'VND AMPS' -and $app.Publisher -eq 'Phase3 Audio') "Windows lists: $($app.DisplayName) $($app.DisplayVersion), $($app.Publisher)"
Add-Type -Namespace W -Name K -MemberDefinition '[DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] public static extern IntPtr LoadLibrary(string f); [DllImport("kernel32",CharSet=CharSet.Ansi)] public static extern IntPtr GetProcAddress(IntPtr m,string n); [DllImport("kernel32")] public static extern bool FreeLibrary(IntPtr m);'
$m = [W.K]::LoadLibrary("$all\$dll")
Check ($m -ne [IntPtr]::Zero -and [W.K]::GetProcAddress($m, 'GetPluginFactory') -ne [IntPtr]::Zero) 'the plugin loads'
$code = Run $Installer '/S'
Check ($code -ne 0) "while it is open, setup stops (code $code)"
Check ((Get-FileHash "$all\$dll").Hash -eq $want -and !(Test-Path "$all.old")) 'and the plugin stays whole'
[void][W.K]::FreeLibrary($m)
Check ((Run $Installer '/S') -eq 0) 'installs again over itself'
Check ((Run "$env:ProgramFiles\VND AMPS\Uninstall.exe" "/S _?=$env:ProgramFiles\VND AMPS") -eq 0) 'uninstalls'
Check (!(Test-Path $all) -and !(Test-Path $key) -and (Test-Path "$own\$dll")) 'the plugin and its entry are gone, and the copy of Phase3 stays'
