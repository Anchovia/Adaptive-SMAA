param(
    [ValidateSet('Capture','Showcase','Screens','S2x','Micro','Smoke','Benchmark')][string]$Mode='Capture',
    [ValidateSet('bistro','minecraft','bistro-object','bistro-object-cam')][string]$Scene='bistro',
    [Parameter(Mandatory=$true)][string]$Label,
    [string]$OutputRoot='D:\SMAAResearchCaptures\c39',
    [int]$TimeoutSeconds=1800,
    [int]$MinIdleSeconds=60,
    [int]$WaitForIdleMinutes=30,
    # Output captures only (fixed tick, deterministic): skip the idle-input and idle-GPU conditions. Never for timing.
    [switch]$QualityOnly
)
# One clean CMAA2 process per command for the improved SMAA demo validation harness
# (Projects/CMAA2/ImprovedSmaaValidation.inl). Capture runs in a hidden window, Showcase and Screens in a
# visible one, Smoke and Benchmark (timing) in a visible borderless 1920x1080 fullscreen window at (0, 0). Preconditions: no CMAA2 process, idle GPU (P8), no user input for MinIdleSeconds.
# Postconditions: exit code 0, no CMAA2 process left, and a new AutoBench report with Aggregate PASS and no
# FAIL row (Capture, Showcase) or the three saved screens (Screens, which runs without AutoBench).
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$exe=Join-Path $root 'Projects\CMAA2\CMAA2.exe'
$output=Join-Path $OutputRoot $Label
if(Test-Path -LiteralPath $output){throw "Output already exists: $output"}

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ImpIdle {
    [StructLayout(LayoutKind.Sequential)] struct LASTINPUTINFO { public uint cbSize; public uint dwTime; }
    [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUTINFO info);
    [DllImport("kernel32.dll")] static extern uint GetTickCount();
    public static double Seconds() { var i = new LASTINPUTINFO(); i.cbSize = (uint)Marshal.SizeOf(i); GetLastInputInfo(ref i); return (GetTickCount() - i.dwTime) / 1000.0; }
}
'@

if(@(Get-Process CMAA2 -ErrorAction SilentlyContinue).Count){throw 'Existing CMAA2 process; no new run started'}
$deadline=(Get-Date).AddMinutes($WaitForIdleMinutes)
while(!$QualityOnly -and ($idle=[ImpIdle]::Seconds()) -lt $MinIdleSeconds){
    if((Get-Date) -gt $deadline){throw "User input $([math]::Round($idle,1)) s ago; not starting"}
    Start-Sleep -Seconds 10
}
# The GPU stays in P0 for a while after the previous run: wait up to two minutes for P8 before refusing.
$gpuDeadline=(Get-Date).AddMinutes(2)
do{
    $gpu=@(& nvidia-smi --query-gpu=name,driver_version,pstate,utilization.gpu,memory.used --format=csv,noheader)
    if($QualityOnly -or ($LASTEXITCODE -eq 0 -and $gpu[0] -match ', P8,') -or (Get-Date) -gt $gpuDeadline){break}
    Start-Sleep -Seconds 5
}while($true)
$timing=$Mode -eq 'Smoke' -or $Mode -eq 'Benchmark'
if($timing -and $QualityOnly){throw 'QualityOnly is not for timing'}
if($QualityOnly){$idle=[ImpIdle]::Seconds()}
elseif($LASTEXITCODE -ne 0 -or $gpu[0] -notmatch ', P8,'){throw "GPU is not idle (P8): $gpu"}
$gpuProcesses=@(& nvidia-smi)

# Window and start scene: windowed 1920x1061 client area, AA None until the harness selects modes.
$settings=Join-Path $root 'Projects\CMAA2\ApplicationSettings.xml'
if(!(Test-Path -LiteralPath $settings)){throw "Missing $settings (start the demo once or copy one in)"}
$content=[System.IO.File]::ReadAllText($settings)
$sceneIndex=if($Scene -eq 'minecraft'){2}else{0}
# Timing: vaFullscreenState 3 (borderless) at (0, 0), 1920x1080 (the screen; a 1920x1061 window does not fit with the taskbar).
$window=if($timing){[ordered]@{WindowPositionX=0;WindowPositionY=0;WindowClientSizeX=1920;WindowClientSizeY=1080;FullscreenState=3}}else{[ordered]@{WindowPositionX=-1;WindowPositionY=-1;WindowClientSizeX=1920;WindowClientSizeY=1061;FullscreenState=1}}
$window.SceneChoice=$sceneIndex;$window.CurrentAAOption=0
foreach($entry in $window.GetEnumerator()){
    $pattern="<$($entry.Key)>-?\d+</$($entry.Key)>"
    if(([regex]::Matches($content,$pattern)).Count -ne 1){throw "Unexpected setting: $($entry.Key)"}
    $content=[regex]::Replace($content,$pattern,"<$($entry.Key)>$($entry.Value)</$($entry.Key)>")
}
[System.IO.File]::WriteAllText($settings,$content)

$exeHash=(Get-FileHash -LiteralPath $exe).Hash
$git=@('-c','gc.auto=0','-c',"safe.directory=$($root.Replace('\','/'))",'-C',$root)
$head=(& git @git rev-parse HEAD).Trim()
$dirty=@(& git @git status --porcelain --untracked-files=no -- Projects).Count -ne 0
$autoBench=Join-Path $root 'Projects\CMAA2\AutoBench'
$before=@(Get-ChildItem -LiteralPath $autoBench -Recurse -File -Filter '*_results.csv' -ErrorAction SilentlyContinue | ForEach-Object {$_.FullName})
New-Item -ItemType Directory -Path $output | Out-Null
$started=[DateTime]::UtcNow.ToString('o')
$style=if($Mode -eq 'Capture' -or $Mode -eq 'S2x' -or $Mode -eq 'Micro'){'Hidden'}else{'Normal'}
$process=Start-Process -FilePath $exe -ArgumentList @("-improvedSmaa$Mode",$Scene,$output) -WorkingDirectory (Split-Path $exe) -WindowStyle $style -PassThru
$timedOut=-not $process.WaitForExit($TimeoutSeconds*1000)
if($timedOut){Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue;$process.WaitForExit()}
Start-Sleep -Milliseconds 500
$remaining=@(Get-Process CMAA2 -ErrorAction SilentlyContinue).Count
$failure=''
if($remaining -ne 0){$failure='CMAA2 process still running'}
elseif($timedOut){$failure="Timeout after $TimeoutSeconds s"}
elseif($process.ExitCode -ne 0){$failure="Exit code $($process.ExitCode)"}
$reports=@(Get-ChildItem -LiteralPath $autoBench -Recurse -File -Filter '*_results.csv' -ErrorAction SilentlyContinue | Where-Object {$before -notcontains $_.FullName})
$report=$null;$captureRoot=$null
if(!$failure -and $Mode -eq 'Screens'){
    $captureRoot=$output
    $missing=@(300,330,360 | Where-Object {!(Test-Path -LiteralPath (Join-Path $output ('screen_{0:D3}.png' -f $_)))})
    $missing+=@(520,521,522,523,6000,6001,6002,6003 | Where-Object {!(Test-Path -LiteralPath (Join-Path $output ('still_{0:D4}.png' -f $_)))})
    if($missing.Count){$failure="Missing screens: $($missing -join ', ')"}
    # After the stop the demo must be in the settled still phase: every saved still frame replaced with the colour check.
    $state=Join-Path $output 'still_state.txt'
    if(!$failure -and (!(Test-Path -LiteralPath $state) -or @(Get-Content -LiteralPath $state | Where-Object {$_ -match 'velocity_skipped, jittered, variant 1$'}).Count -ne 8)){$failure="Still-phase state is not 8 x (velocity_skipped, jittered, variant 1): $state"}
    # The Temporal setting changed while running: the state 30 frames after each change.
    $expected=@('a_t2x: adaptive 1, temporal 1, jittered 1, velocity_skipped 0, variant 0, presented_history 0',
        'a_t2x_r: adaptive 1, temporal 1, jittered 1, velocity_skipped 0, variant 0, presented_history 0',
        'a_off: adaptive 1, temporal 0, jittered 0, velocity_skipped 0, variant 0, presented_history 0',
        'o_selected_still: adaptive 0, temporal 1, jittered 1, velocity_skipped 1, variant 1, presented_history 1',
        'o_t2x_r_moving: adaptive 0, temporal 1, jittered 1, velocity_skipped 0, variant 0, presented_history 0')
    $switch=Join-Path $output 'switch_state.txt'
    if(!$failure -and (!(Test-Path -LiteralPath $switch) -or (@(Get-Content -LiteralPath $switch) -join '|') -ne ($expected -join '|'))){$failure="Temporal switch states differ from the expected five: $switch"}
    $missing=@('a_t2x','a_t2x_r','a_off','o_selected_still','o_t2x_r_moving' | Where-Object {!(Test-Path -LiteralPath (Join-Path $output "switch_$_.png"))})
    if(!$failure -and $missing.Count){$failure="Missing switch screens: $($missing -join ', ')"}
    if($reports.Count -ne 0){$failure="Unexpected AutoBench report in Screens mode"}
}
elseif(!$failure){
    if($reports.Count -ne 1){$failure="Expected one new report, found $($reports.Count)"}
    else{
        $report=$reports[0].FullName
        $text=[System.IO.File]::ReadAllText($report)
        if($text -notmatch 'Aggregate: PASS' -or $text -match '(?im),\s*FAIL\s*(?:,|$)'){$failure="Report is not PASS: $report"}
        elseif($timing -and ($text -notmatch 'Resolution:\s*1920\s*x\s*1080\b' -or $text -notmatch '(?m)^Fullscreen:\s*Fullscreen Borderless\s*$')){$failure="Report does not have 1920x1080 borderless fullscreen: $report"}
        $captureRoot=([regex]::Match($text,'capture_root,\s*([^,\r\n]+)')).Groups[1].Value.Trim()
    }
}
$record=[pscustomobject]@{mode=$Mode;scene=$Scene;label=$Label;result=if($failure){'FAIL'}else{'PASS'};failure=$failure;git_head=$head;renderer_dirty=$dirty;
    executable_sha256=$exeHash;idle_seconds_at_start=$idle;gpu_before=$gpu;gpu_processes_before=$gpuProcesses;started_utc=$started;completed_utc=[DateTime]::UtcNow.ToString('o');
    quality_only=[bool]$QualityOnly;idle_seconds_at_end=[ImpIdle]::Seconds();exit_code=$process.ExitCode;remaining_cmaa2=$remaining;report=$report;report_sha256=if($report){(Get-FileHash -LiteralPath $report).Hash}else{$null};capture_root=$captureRoot}
ConvertTo-Json -InputObject $record -Depth 4 | Set-Content -LiteralPath (Join-Path $output 'run.json') -Encoding utf8
if($failure){throw "Run failed: $failure"}
Write-Output "PASS: $captureRoot"
