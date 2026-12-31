<#
Builds, packages and checks the game (Development, Win64, SC_MenuMap and SC_Demo). Run it with
  pwsh -File Scripts\Package-PangeaGame.ps1
It waits until you have saved and closed the Unreal Editor, because the cook uses the compiled Editor code
and 32 GB of memory is not enough for the cook, the Editor and another game together.
It never closes the Editor or another program itself. Output, logs and status.txt are in Saved\Yarin\Package.
#>
[CmdletBinding()]
param([switch]$NoPrompt)

$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$project = "$root\Pangea_Dawn.uproject"
$out = "$root\Saved\Yarin\Package"
$status = "$out\status.txt"
$null = New-Item -ItemType Directory -Force $out
$Host.UI.RawUI.WindowTitle = 'Pangea Dawn packaging'

function Set-Status([string]$Text) {
    "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') $Text" | Tee-Object -FilePath $status -Append | Write-Host -ForegroundColor Cyan
}

# Runs a program, shows its log, and stops only that program when the PC is about to run out of memory.
function Invoke-Step([string]$Name, [string]$Program, [string]$Arguments) {
    Set-Status "RUNNING $Name"
    $log = "$out\$Name.log"
    Remove-Item $log -ErrorAction Ignore
    $process = Start-Process cmd.exe -ArgumentList "/d /s /c `"`"$Program`" $Arguments > `"$log`" 2>&1`"" -PassThru -WindowStyle Hidden
    $null = $process.Handle # Without this the exit code is empty.
    $reader = $null; $low = 0; $next = Get-Date
    try {
        do {
            $done = $process.HasExited
            if (-not $reader -and (Test-Path $log)) {
                $reader = [IO.StreamReader]::new([IO.FileStream]::new($log, 'Open', 'Read', 'ReadWrite'))
            }
            while ($reader -and $null -ne ($line = $reader.ReadLine())) {
                $color = if ($line -match 'Error:|ERROR|Fatal|error C\d') { 'Red' } elseif ($line -match 'Warning:') { 'DarkYellow' } else { 'Gray' }
                Write-Host $line -ForegroundColor $color
            }
            if (-not $done -and (Get-Date) -ge $next) {
                $next = (Get-Date).AddSeconds(1)
                $os = Get-CimInstance Win32_OperatingSystem
                $low = if ($os.FreePhysicalMemory / 1MB -lt 1.0 -or $os.FreeVirtualMemory / 1MB -lt 0.5) { $low + 1 } else { 0 }
                if ($low -ge 4) {
                    taskkill /T /F /PID $process.Id | Out-Null
                    throw "$Name stopped: the PC was almost out of memory. Close other programs and start again; finished work is kept."
                }
            }
            if (-not $done) { Start-Sleep -Milliseconds 300 }
        } while (-not $done)
    }
    finally {
        if ($reader) { $reader.Dispose() }
    }
    if ($process.ExitCode -ne 0) { throw "$Name failed with exit code $($process.ExitCode). See $log" }
}

$failed = $false
try {
    Set-Content $status ''
    $version = (Get-Content $project -Raw | ConvertFrom-Json).EngineAssociation
    # The first key holds engines registered by hand, the second the ones the Epic launcher installed.
    $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction Ignore).$version
    if (-not $engine) { $engine = (Get-ItemProperty "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version" -ErrorAction Ignore).InstalledDirectory }
    if (-not $engine) { throw "Unreal Engine $version was not found." }
    $build = "$engine\Engine\Build\BatchFiles\Build.bat"

    & pwsh -NoProfile -File "$PSScriptRoot\Test-PangeaPackage.ps1" -PathsOnly
    if ($LASTEXITCODE -ne 0) { throw 'An asset path in C++ or config is wrong. See the red lines above.' }

    if (Get-Process UnrealEditor -ErrorAction Ignore) {
        Set-Status 'WAITING for you to save your assets and close the Unreal Editor. Packaging then starts by itself.'
        while (Get-Process UnrealEditor -ErrorAction Ignore) { Start-Sleep 2 }
    }

    Invoke-Step 'build_editor' $build "Pangea_DawnEditor Win64 Development -Project=`"$project`" -WaitMutex"
    Invoke-Step 'build_game' $build "Pangea_Dawn Win64 Development -Project=`"$project`" -WaitMutex"

    Invoke-Step 'tests' "$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ("`"$project`" -ExecCmds=`"Automation RunTests Pangea.ACF.Base; Quit`" " +
        '-unattended -nullrhi -nosound -nosplash -nopause -stdout -FullStdOutLogOutput')
    $results = Select-String -Path "$out\tests.log" -Pattern 'Test Completed\. Result=\{(\w+)\}'
    $bad = @($results | Where-Object { $_.Matches[0].Groups[1].Value -ne 'Success' })
    if (-not $results -or $bad) { throw "Tests: $(@($results).Count) ran, $($bad.Count) failed. See $out\tests.log" }

    # The limits keep the cook inside 32 GB: 3 shader workers, and one 8K texture at a time.
    $cook = '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=29 ' +
        '-ini:Editor:[CookSettings]:MemoryMinFreePhysical=5120,[CookSettings]:MaxConcurrentShaderJobs=512 ' +
        '-asynctexturecompilationmaxconcurrency=1 -asyncstaticmeshcompilationmaxconcurrency=1 -asyncassetcompilationmaxconcurrency=2 ' +
        '-dpcvars=Editor.AsyncAssetCompilationMaxMemoryUsage=3'
    Invoke-Step 'package' "$engine\Engine\Build\BatchFiles\RunUAT.bat" ('BuildCookRun -nop4 -utf8output -unattended -installed -skipbuild -skipbuildeditor ' +
        "-project=`"$project`" -target=Pangea_Dawn -platform=Win64 -clientconfig=Development -cook -MapsToCook=/Game/Maps/SC_MenuMap+/Game/Maps/SC_Demo " +
        "-AdditionalCookerOptions=`"$cook`" -stage -pak -iostore -archive -archivedirectory=`"$out\Game`"")

    Set-Status 'RUNNING checks: the game opens three times in its own window. You can keep working.'
    & pwsh -NoProfile -File "$PSScriptRoot\Test-PangeaPackage.ps1" 2>&1 | Tee-Object "$out\checks.log"
    if ($LASTEXITCODE -ne 0) { throw "The package was made, but a check failed. See $out\checks.log" }
    Set-Status "DONE. The game is in $out\Game\Windows. You can open the Editor again."
}
catch {
    $failed = $true
    Set-Status "FAILED: $_"
}
if (-not $NoPrompt) { Read-Host 'Finished. Press Enter to close' }
exit [int]$failed
