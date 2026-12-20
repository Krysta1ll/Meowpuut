# Smoke check of the candidate window on a real Windows desktop. Start smoke.cmd from the disc made by
# scripts/windows-parallels.sh, or let that script start this one. Writes only to the results folder and TEMP.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
# Before anything asks for the screen: otherwise a scaled display reports and copies shrunken pixels.
Add-Type -Namespace Meow -Name Native -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern int GetSystemMetrics(int index);
[DllImport("user32.dll")] public static extern uint GetDpiForSystem();
'@
[void][Meow.Native]::SetProcessDPIAware()

$out = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Meowpuut-Smoke'
$app = Join-Path $env:TEMP 'meowpuut-smoke'
New-Item $out, $app -ItemType Directory -Force | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'preview\*') $app -Recurse -Force

$scale = [Meow.Native]::GetDpiForSystem() / 96
$os = Get-CimInstance Win32_OperatingSystem
$report = [Collections.Generic.List[string]]@(
    "$($os.Caption) $($os.Version) $($os.OSArchitecture)", "scale $($scale * 100) %",
    "screen $([Meow.Native]::GetSystemMetrics(0)) x $([Meow.Native]::GetSystemMetrics(1))")
$failed = 0

# A program started outside the signed-in desktop has no visible windows, so its pictures would show nothing.
$session = (Get-Process -Id $PID).SessionId
if (-not (Get-Process explorer -ErrorAction SilentlyContinue | Where-Object SessionId -eq $session)) {
    Write-Output "FAIL not in the signed-in desktop (session $session): open the disc in Windows and run smoke.cmd"
    exit 3
}

$test = & (Join-Path $app 'meowpuut_layout_test.exe')
if ($LASTEXITCODE -eq 0) { $report.Add('PASS layout test') } else { $failed++; $report.Add("FAIL layout test: $test") }

$words = '蘇軾,素食,速食,宿舍,訴說,塑身,ja:寿司,素什,蘇,素,速,宿,訴,塑,俗,酥,肅,粟'
$x = [int](160 * $scale); $y = [int](200 * $scale)
$states = [ordered]@{
    'paper-light'      = "--skin paper --tone light --candidates $words --preedit sushi"
    'paper-dark'       = "--skin paper --tone dark --candidates $words --preedit sushi"
    'paper-open'       = "--skin paper --tone light --candidates $words --preedit sushi --expanded"
    'paper-pixel'      = "--skin paper --pixel --tone light --candidates $words --preedit sushi"
    'paper-vertical'   = "--skin paper --vertical --tone light --candidates $words --preedit sushi"
    'paper-large'      = "--skin paper --text-size large --tone light --candidates $words --preedit sushi"
    'paper-hint'       = "--skin paper --tone light --hint"
    'glass-light'      = "--skin glass --shape capsule --tone light --candidates $words --preedit sushi"
    'glass-dark-open'  = "--skin glass --shape cloud --tone dark --candidates $words --preedit sushi --expanded"
    'christmas'        = "--skin christmas --tone light --candidates $words --preedit sushi"
    'christmas-open'   = "--skin christmas --tone light --candidates $words --preedit sushi --expanded"
    'home'             = "--skin home --tone dark --candidates $words --preedit sushi"
    'home-open'        = "--skin home --tone dark --candidates $words --preedit sushi --expanded"
    'typed-pinyin'     = "--skin paper --tone light --type nihao"
}
foreach ($name in $states.Keys) {
    $p = Start-Process (Join-Path $app 'MeowpuutCandidatePreview.exe') "--at $x,$y --seconds 60 $($states[$name])" -PassThru
    [void]$p.WaitForInputIdle(15000)
    Start-Sleep -Milliseconds 1500  # the opening animation
    if ($p.HasExited) { $failed++; $report.Add("FAIL $name exited with $($p.ExitCode)"); continue }
    $left = [Math]::Max(0, $x - [int](90 * $scale)); $top = [Math]::Max(0, $y - [int](50 * $scale))
    $width = [Math]::Min([int](860 * $scale), [Meow.Native]::GetSystemMetrics(0) - $left)
    $height = [Math]::Min([int](420 * $scale), [Meow.Native]::GetSystemMetrics(1) - $top)
    $bitmap = New-Object Drawing.Bitmap $width, $height
    $canvas = [Drawing.Graphics]::FromImage($bitmap)
    # CaptureBlt: without it layered windows, which the candidate window is, are left out.
    $canvas.CopyFromScreen($left, $top, 0, 0, $bitmap.Size, [Drawing.CopyPixelOperation]'SourceCopy, CaptureBlt')
    $bitmap.Save((Join-Path $out "$name.png")); $canvas.Dispose(); $bitmap.Dispose()
    $line = "SHOT $name"
    if ($name -in 'paper-light', 'christmas', 'home') {
        Start-Sleep -Seconds 4  # a window left alone stops drawing after 3 s
        $p.Refresh(); $before = $p.TotalProcessorTime
        Start-Sleep -Seconds 5
        $p.Refresh(); $line += "; CPU while left alone: $([int](($p.TotalProcessorTime - $before).TotalMilliseconds)) ms in 5 s"
    }
    $report.Add($line)
    Stop-Process -Id $p.Id -Force
    $p.WaitForExit()
}
$report.Add("$failed failed; look at the pictures")
$report | Set-Content (Join-Path $out 'report.txt') -Encoding UTF8
$report
exit [int]($failed -gt 0)
