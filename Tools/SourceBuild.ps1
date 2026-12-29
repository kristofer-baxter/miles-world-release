param([string]$Engine = $env:UE_ROOT, [switch]$Play, [switch]$Smoke)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
if (!(Test-Path "$root\Source\MilesWorld\SourceEdition.txt")) { throw 'Run from the exported source edition.' }
if (!$Engine) {
    $Engine = @("$env:ProgramFiles\Epic Games\UE_5.9", "$env:USERPROFILE\Epic Games\UE_5.9") |
        Where-Object { Test-Path "$_\Engine\Build\BatchFiles\Build.bat" } | Select-Object -First 1
}
if (!$Engine) { throw 'Supply -Engine with the UE_5.9 installation directory.' }
if (Test-Path "$Engine\Engine") { $Engine = "$Engine\Engine" }
$project = "$root\MilesWorld.uproject"
$editor = "$Engine\Binaries\Win64\UnrealEditor"
New-Item -ItemType Directory -Force "$root\Content","$root\Saved" | Out-Null
& "$Engine\Build\BatchFiles\Build.bat" MilesWorldEditor Win64 Development "-Project=$project" -MaxParallelActions=6 -NoUBA -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE) { throw 'Editor build failed.' }
function Test-MissingMaterial {
    foreach ($name in 'M_Cedar','M_ValeSurface','M_ValeWater','M_FortSight') {
        if (!(Test-Path "$root\Content\$name.uasset")) { return $true }
    }
    return $false
}
if (Test-MissingMaterial) {
    & "$editor-Cmd.exe" $project -run=pythonscript "-script=$root\Tools\SourceMaterials.py" '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' -AllowCommandletRendering -unattended -nosplash -nosound -nop4
    if ($LASTEXITCODE -or (Test-MissingMaterial)) { throw 'Material generation failed. See Saved\Logs.' }
}
if ($Smoke) {
    $start = [datetime]::UtcNow
    $p = Start-Process "$editor.exe" -WindowStyle Hidden -PassThru -ArgumentList ('"'+$project+'" -game -ValeTest -ValeLantern -RenderOffscreen -nosound -windowed -ResX=1280 -ResY=720 -unattended -nosplash')
    if (!$p.WaitForExit(240000)) { throw "Smoke test timed out (PID $($p.Id))." }
    if ($p.ExitCode) { throw "Game exited with $($p.ExitCode)" }
    foreach ($view in 'Start','HUD','Trials','Guide','Council') {
        $image = Get-Item "$root\Saved\Lantern$view.png"
        if (!$image.Length -or $image.LastWriteTimeUtc -lt $start) { throw "Missing fresh $view capture." }
    }
    if (!(Select-String -Quiet -SimpleMatch 'ALPHA checks=1' -Path "$root\Saved\Logs\MilesWorld.log")) { throw 'First steps or treaty test failed.' }
    Write-Host 'Smoke test passed. See Saved for screenshots.'
}
if ($Play) { Start-Process "$editor.exe" -ArgumentList ('"'+$project+'" -game') }
