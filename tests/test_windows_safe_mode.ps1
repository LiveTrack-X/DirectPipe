# Exercise the host's isolated startup using disposable settings and no helper.
param([Parameter(Mandatory=$true)][string]$Candidate, [switch]$ExpectOffline)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$candidatePath = (Resolve-Path -LiteralPath $Candidate).Path
$folder = Split-Path -Parent $candidatePath
$otherApps = @(Get-ChildItem -LiteralPath $folder -File -Filter '*.exe' |
    Where-Object { $_.FullName -ne $candidatePath })
if ($otherApps.Count) { throw "Unexpected companion app in Release output" }

$temp = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$testName = 'DirectPipe-SafeMode-' + [guid]::NewGuid().ToString('N')
$work = Join-Path $temp $testName
$profiles = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'DirectPipe-Recovery'
$originalProfiles = @()
if (Test-Path -LiteralPath $profiles) {
    $originalProfiles = @(Get-ChildItem -LiteralPath $profiles -Directory | ForEach-Object FullName)
}
$session = $null
$process = $null
$log = ''
$offlineEvent = 'Recovery mode: no audio device available. Output remains muted.'
$offlineSave = 'Idle audio settings merged with preserved complete plugin chain'
$fullSave = 'Saved: settings.dppreset'
$saveEvent = $fullSave
$events = @('startup ready (window)', 'Chain: (empty)', 'external controls disabled')
function Assert-IsolatedSettings([string]$Directory) {
    $settings = Get-Content -LiteralPath (Join-Path $Directory 'config\settings.dppreset') -Raw | ConvertFrom-Json
    if ($settings.outputMuted -ne $true -or $settings.ipcEnabled -ne $false -or
        $settings.outputs.monitorEnabled -ne $false -or $settings.activeSlot -ne -1 -or
        $settings.plugins -isnot [array] -or $settings.plugins.Count -ne 0) {
        throw 'Expected a detached, empty, muted chain with monitoring and IPC disabled'
    }
}
$null = New-Item -ItemType Directory -Path $work
try {
    $exe = Join-Path $work 'DirectPipe.exe'
    Copy-Item -LiteralPath $candidatePath -Destination $exe
    $config = Join-Path $work 'config'
    $null = New-Item -ItemType Directory -Path (Join-Path $config 'Slots') -Force
    $fixtures = @{
        'portable.flag' = ''
        'config\settings.dppreset' = '{"version":4,"plugins":[],"activeSlot":0,"outputMuted":true,"ipcEnabled":false}'
        'config\Slots\slot_A.dppreset' = '{"version":4,"type":"chain","plugins":[{"type":"builtin_filter"}]}'
        '_updated.flag' = 'Preserve the original update receipt'
    }
    foreach ($pair in $fixtures.GetEnumerator()) {
        [IO.File]::WriteAllText((Join-Path $work $pair.Key), $pair.Value)
    }
    $info = [Diagnostics.ProcessStartInfo]::new($exe, '--recovery-safe-mode')
    $info.WorkingDirectory = $work
    $info.UseShellExecute = $false
    $process = [Diagnostics.Process]::Start($info)
    $elapsed = [Diagnostics.Stopwatch]::StartNew()
    while ($elapsed.Elapsed.TotalSeconds -lt 45 -and !$process.HasExited) {
        Start-Sleep -Milliseconds 200
        $process.Refresh()
        if (!(Test-Path -LiteralPath $profiles)) { continue }
        $matchesForPid = @(Get-ChildItem -LiteralPath $profiles -Directory -Filter "$($process.Id)-*" |
            Where-Object { $_.FullName -notin $originalProfiles })
        if ($matchesForPid.Count -ne 1) { continue }
        $session = $matchesForPid[0].FullName
        $path = Join-Path $session 'config\directpipe.log'
        if (!(Test-Path -LiteralPath $path)) { continue }
        $log = [string](Get-Content -LiteralPath $path -Raw)
        $saveEvent = if ($log.Contains($offlineEvent)) { $offlineSave } else { $fullSave }
        if ($process.MainWindowHandle -ne [IntPtr]::Zero -and $log.Contains('startup ready (window)') -and
            $log.Contains($saveEvent)) { break }
    }
    if ($process.HasExited -or !$session -or $process.MainModule.FileName -ne $exe -or
        $process.MainWindowHandle -eq [IntPtr]::Zero -or !$process.Responding -or
        $process.MainWindowTitle -notlike '*Recovery*') { throw 'Missing isolated host window' }
    $offline = $log.Contains($offlineEvent)
    if ($ExpectOffline -and !$offline) { throw 'Offline recovery path was not exercised' }
    if ($log.Contains('Initial settings or plug-in restore was incomplete')) { throw 'Recovery restore incomplete' }
    foreach ($event in ($events + $saveEvent)) {
        if (!$log.Contains($event)) { throw "Missing startup event $event" }
    }
    Assert-IsolatedSettings $session
    if (!$process.CloseMainWindow() -or !$process.WaitForExit(15000) -or $process.ExitCode -ne 0) {
        throw 'The isolated host must exit normally on close'
    }
    Assert-IsolatedSettings $session
    if (Get-ChildItem -LiteralPath $session -Recurse -Filter '*.exe' -File) { throw 'Executable found in profile' }
    foreach ($pair in $fixtures.GetEnumerator()) {
        if ([IO.File]::ReadAllText((Join-Path $work $pair.Key)) -cne $pair.Value) {
            throw "The isolated session modified $($pair.Key)"
        }
    }
    Write-Output "PASS Isolated host startup (offline=$offline), empty chain, muted output, monitor/IPC off, clean exit and unchanged portable profile"
} catch {
    # Keep useful, allow-listed evidence in CI without uploading paths,
    # device names, plug-in names or other contents of the disposable profile.
    $diagnostics = $events + @($offlineEvent, $offlineSave, $fullSave,
        'No audio device available for restore refresh', 'Startup restore incomplete',
        'Initial settings or plug-in restore was incomplete', 'Startup window/tray policy was not applied')
    foreach ($event in $diagnostics) {
        Write-Output "Recovery diagnostic [$event] $($log.Contains($event))"
    }
    throw
} finally {
    if ($process -and !$process.HasExited -and $process.MainModule.FileName -eq $exe) {
        $process.Kill()
        $null = $process.WaitForExit(10000)
    }
    # Remove only directories created for this exact process and test run.
    if ($session -and $process -and $session -notin $originalProfiles) {
        $owned = Get-Item -LiteralPath $session
        if ($owned.Parent.FullName -eq $profiles -and $owned.Name -match "^$($process.Id)-[a-f0-9]{32}$" -and
            !($owned.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            Remove-Item -LiteralPath $owned.FullName -Recurse -Force
        }
    }
    $fixture = Get-Item -LiteralPath $work
    if ($fixture.Parent.FullName.TrimEnd('\') -eq $temp.TrimEnd('\') -and $fixture.Name -eq $testName -and
        !($fixture.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        Remove-Item -LiteralPath $fixture.FullName -Recurse -Force
    }
    if ($process) { $process.Dispose() }
}
