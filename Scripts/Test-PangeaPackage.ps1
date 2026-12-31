<#
Checks a packaged Pangea Dawn build for the faults that only show outside the Editor. Exit code 0 means all checks passed.
  -PathsOnly   checks only that asset paths written in C++ and config exist in the project. Needs no package.
  -SkipPlay    also checks the package contents, but does not start the game.
Uses background keys only, so it never takes the focus from another window.
#>
[CmdletBinding()]
param(
    [string]$PackageDir = (Join-Path $PSScriptRoot '..\Saved\Yarin\Package\Game\Windows'),
    [switch]$PathsOnly,
    [switch]$SkipPlay,
    [int]$MenuRuns = 3
)

$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$problems = [Collections.Generic.List[string]]::new()

# Paths that may be missing, each with the reason.
$allowed = @{
    '/Game/FullSample/Blueprints/GAS/ACF_SampleAttributesInit_DT'                           = 'old stats fallback, used only by a creature without a profile'
    '/Game/FullSample/UI/ACF_OnScreenMessage_WBP'                                           = 'property that no code or asset reads'
    '/Game/FullSample/Integrations/SharedAssets/Notifications/ACF_NotificationsList_WB'     = 'property that no code or asset reads'
}

# 1. Asset paths. The cook follows references between assets, but it cannot see a path that is only written in C++.
$mounts = @{ Game = 'Content' }
Get-ChildItem "$root\Plugins" -Recurse -Depth 3 -Filter *.uplugin | ForEach-Object {
    $mounts[$_.BaseName] = [IO.Path]::GetRelativePath($root, "$($_.DirectoryName)\Content").Replace('\', '/')
}
$pattern = '(?<![\w/])/(' + ($mounts.Keys -join '|') + ')(/[\w/]*\w)'
$sources = @(Get-ChildItem "$root\Source", "$root\Plugins\GameFeatures" -Recurse -File -Include *.h, *.cpp |
        Where-Object { $_.FullName -notmatch '\\(Tests|Intermediate|Binaries|\w*Editor)\\' })
$configs = @(Get-ChildItem "$root\Config\*.ini", "$root\Plugins\GameFeatures\*\Config\*.ini" | Where-Object Name -NotLike 'DefaultEditor*')
$paths = @{}
foreach ($match in $sources | Select-String -Pattern $pattern -AllMatches) {
    if ($match.Line -match '^\s*(//|\*|/\*|#include)') { continue }
    foreach ($m in $match.Matches) { $paths[$m.Value] = "$($match.Filename):$($match.LineNumber)" }
}
# Config also holds ACF's own settings, so only project assets are checked there.
foreach ($match in $configs | Select-String -Pattern '/Game/_Game/[\w/]*\w' -AllMatches) {
    foreach ($m in $match.Matches) { $paths[$m.Value] = "$($match.Filename):$($match.LineNumber)" }
}
if ($paths.Count -lt 10) { throw "Only $($paths.Count) asset paths found; the search is broken." }

$manifest = $null
if (-not $PathsOnly) {
    $PackageDir = [IO.Path]::GetFullPath($PackageDir)
    $manifest = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    Get-Content "$PackageDir\Manifest_UFSFiles_Win64.txt" | ForEach-Object { [void]$manifest.Add($_.Split("`t")[0]) }
}
foreach ($path in $paths.Keys | Sort-Object) {
    if ($allowed.ContainsKey($path)) { continue }
    $null, $mount, $rest = $path -split '/', 3
    $file = "$($mounts[$mount])/$rest"
    $extension = '.uasset', '.umap' | Where-Object { Test-Path -LiteralPath "$root\$file$_" } | Select-Object -First 1
    if (-not $extension) {
        if (-not (Test-Path -LiteralPath "$root\$file" -PathType Container)) { $problems.Add("Asset does not exist: $path ($($paths[$path]))") }
    }
    elseif ($manifest -and -not $manifest.Contains("Pangea_Dawn/$file$extension")) {
        $problems.Add("Asset is not in the package: $path ($($paths[$path])). Add its folder to DirectoriesToAlwaysCook in Config/DefaultGame.ini.")
    }
}
Write-Host "Asset paths checked: $($paths.Count)"

# 2. No loose project files next to the pak files.
if (-not $PathsOnly) {
    Get-ChildItem $PackageDir -Recurse -File -Include *.uasset, *.umap, *.uexp, *.cpp, *.h, *.cs |
        ForEach-Object { $problems.Add("Loose project file in the package: $($_.FullName)") }
}

# 3. Run 1 plays the player's route: main menu, New Game, Pause > Return to Menu. The other runs start in SC_Demo, where leaving once crashed.
if (-not $PathsOnly -and -not $SkipPlay) {
    Add-Type -Namespace Pangea -Name Keys -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr w, IntPtr l);
[DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
'@
    function Send-Key([IntPtr]$Window, [int]$Key) {
        $scan = [Pangea.Keys]::MapVirtualKey($Key, 0) -shl 16
        [void][Pangea.Keys]::PostMessage($Window, 0x100, [IntPtr]$Key, [IntPtr](1 -bor $scan))
        Start-Sleep -Milliseconds 80
        [void][Pangea.Keys]::PostMessage($Window, 0x101, [IntPtr]$Key, [IntPtr]([long](1 -bor $scan) -bor 0xC0000000L))
    }
    function Wait-Log([string]$Log, [string]$Text, [int]$Seconds, $Process, [int]$Count = 1) {
        $end = (Get-Date).AddSeconds($Seconds)
        while ((Get-Date) -lt $end -and -not ($Process -and $Process.HasExited)) {
            if ((Test-Path $Log) -and @(Select-String -Path $Log -Pattern $Text).Count -ge $Count) { return $true }
            Start-Sleep -Milliseconds 500
        }
        return $false
    }

    if (Get-Process Pangea_Dawn -ErrorAction Ignore) { throw 'The packaged game is already running. Close it first.' }
    $features = @(Get-ChildItem "$root\Plugins\GameFeatures\GF_Pangea*" -Directory).Name
    foreach ($run in 1..$MenuRuns) {
        $log = Join-Path (Split-Path $PackageDir) "check_run$run.log"
        Remove-Item $log -ErrorAction Ignore
        $launcher = Start-Process "$PackageDir\Pangea_Dawn.exe" -WorkingDirectory $PackageDir -PassThru -ArgumentList @(
            if ($run -gt 1) { '/Game/Maps/SC_Demo' }
            '-windowed', '-ResX=1280', '-ResY=720', "-abslog=`"$log`"", '-ExecCmds="obj list class=Actor"')
        $game = $null
        try {
            $first = if ($run -eq 1) { 'SC_MenuMap' } else { 'SC_Demo' }
            $loaded = Wait-Log $log "Load map complete /Game/Maps/$first" 90 $launcher
            $game = Get-Process Pangea_Dawn -ErrorAction Ignore | Where-Object Path -Like "$PackageDir\*Binaries*" | Select-Object -First 1
            if (-not $loaded -or -not $game) { $problems.Add("Run $run`: $first did not load."); continue }
            Start-Sleep 6
            $game.Refresh(); $window = $game.MainWindowHandle
            if ($run -eq 1) {
                Send-Key $window 0x0D; Start-Sleep 2; Send-Key $window 0x0D # New Game is the first button, then Yes.
                if (-not (Wait-Log $log 'Load map complete /Game/Maps/SC_Demo' 40 $game)) { $problems.Add("Run $run`: New Game did not load SC_Demo. Log: $log"); continue }
                Start-Sleep 6
            }
            Send-Key $window 0x1B; Start-Sleep 2
            1..3 | ForEach-Object { Send-Key $window 0x28; Start-Sleep -Milliseconds 400 }
            Send-Key $window 0x0D; Start-Sleep 2; Send-Key $window 0x0D
            $menu = Wait-Log $log 'Load map complete /Game/Maps/SC_MenuMap' 25 $game $(if ($run -eq 1) { 2 } else { 1 })
            Start-Sleep 3
            if (-not $menu -or $game.HasExited) { $problems.Add("Run $run`: Return to Menu failed (menu loaded: $menu, game closed: $($game.HasExited)). Log: $log") }
        }
        finally {
            if ($game -and -not $game.HasExited) { $game | Stop-Process -Force -Confirm:$false; $game.WaitForExit() }
        }

        $text = Get-Content $log -Raw
        foreach ($feature in $features) {
            if ($text -notmatch "'$feature' transitioned successfully\. Ending state: Active") { $problems.Add("Run $run`: game feature $feature is not active.") }
        }
        if ($text -match 'Unhandled Exception|Fatal error') { $problems.Add("Run $run`: crash in $log") }
        if ($text -notmatch 'Obj List: class=Actor') { $problems.Add("Run $run`: the actor list is missing, so previews were not checked.") }
        if ($text -match 'ActorPreview_\w+') { $problems.Add("Run $run`: an Editor preview is in the packaged game: $($Matches[0])") }
        Write-Host "Run $run done"
    }
}

if ($problems.Count) {
    $problems | ForEach-Object { Write-Host "FAILED: $_" -ForegroundColor Red }
    exit 1
}
Write-Host 'PASSED: no packaging problems found.' -ForegroundColor Green
exit 0
