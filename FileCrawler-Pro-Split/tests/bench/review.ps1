param(
    [Parameter(Mandatory)][string]$Exe,
    [Parameter(Mandatory)][string]$Folder,
    [int]$Seconds = 60,
    [switch]$Operations
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Folder).Path
if (-not (Test-Path -LiteralPath $root -PathType Container)) { throw "Expected a folder" }
$timer = [Diagnostics.Stopwatch]::StartNew()
$app = Start-Process -FilePath (Resolve-Path -LiteralPath $Exe).Path -ArgumentList ('"' + $root + '"') -PassThru
try {
    if (-not $app.WaitForInputIdle(30000)) { throw "No input idle within 30 seconds" }
    $startup = $timer.Elapsed.TotalMilliseconds
    function Measure-FileCrawlerProcess([string]$Label) {
        $app.Refresh()
        [pscustomobject]@{
            Sample = $Label
            StartupInputIdleMs = [Math]::Round($startup,2)
            ElapsedMs = $timer.Elapsed.TotalMilliseconds
            CpuMs = $app.TotalProcessorTime.TotalMilliseconds
            PrivateBytes = $app.PrivateMemorySize64
            WorkingSetBytes = $app.WorkingSet64
            Handles = $app.HandleCount
        }
    }
    Start-Sleep -Seconds 5
    $a = Measure-FileCrawlerProcess 'Settled'
    $a
    Start-Sleep -Seconds $Seconds
    $b = Measure-FileCrawlerProcess 'Idle'
    $b
    Write-Host ('Idle CPU (% of one core) {0:F3}' -f (100 * ($b.CpuMs-$a.CpuMs) / ($b.ElapsedMs-$a.ElapsedMs)))
    if ($Operations) {
        foreach ($n in 1,2) {
            [void](Read-Host "Complete 100 identical operations in the launched window, return to the initial view and press Enter")
            Start-Sleep -Seconds 5
            Measure-FileCrawlerProcess "After $($n*100)"
        }
    }
} finally {
    if (-not $app.HasExited) { [void]$app.CloseMainWindow() }
    $app.Dispose()
}
