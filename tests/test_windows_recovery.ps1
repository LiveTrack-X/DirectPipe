param(
    [Parameter(Mandatory=$true)][string]$Candidate,
    [switch]$Desktop,
    [string[]]$LegacyCandidate = @()
)
$ErrorActionPreference = 'Stop'
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$source = (Resolve-Path "$PSScriptRoot\..\host\Recovery\Recovery.cs").Path
$tests = Join-Path $PSScriptRoot 'test_windows_recovery.cs'
$runner = Join-Path ([IO.Path]::GetTempPath()) ("DPRecoveryTests-" + [guid]::NewGuid().ToString('N') + ".exe")
try {
    & $compiler /nologo /target:exe /platform:x64 /codepage:65001 /main:TestRecovery "/out:$runner" $source $tests /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Runtime.Serialization.dll /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll
    if ($LASTEXITCODE) { throw "Could not compile the recovery tests" }
    $params = @((Resolve-Path -LiteralPath $Candidate).Path)
    if ($Desktop) { $params += '--desktop' }
    foreach ($old in $LegacyCandidate) { $params += (Resolve-Path -LiteralPath $old).Path }
    & $runner @params
    if ($LASTEXITCODE) { throw "Recovery tests failed" }
} finally {
    if (Test-Path -LiteralPath $runner) { Remove-Item -LiteralPath $runner }
}
