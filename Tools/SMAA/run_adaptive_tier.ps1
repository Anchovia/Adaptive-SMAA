param(
    [ValidateSet('Capture','Diagnostic','Smoke','Benchmark','Profile','Sample')][string]$Phase='Capture',
    [ValidateSet('bistro','minecraft')][string]$Scene='bistro',
    [ValidatePattern('^(core|sweep|all|file:\S+)$')][string]$Set='core',
    [Parameter(Mandatory=$true)][string]$Label,
    [string]$OutputRoot='D:\SMAAResearchCaptures\c24-adaptive-tier-20261115',
    [string]$RetryReason='',
    [int]$TimeoutSeconds=1800
)
# One clean CMAA2 process per command for the Adaptive tier-validation harness
# (Projects/CMAA2/AdaptiveTierValidation.inl). Records executable, renderer source and report
# hashes for every completed run. Timing phases (Smoke/Benchmark/Profile) run only with the
# user's permission; a Benchmark or Profile needs a same-binary Smoke first.
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$exe=Join-Path $root 'Projects/CMAA2/CMAA2.exe'
$receipt=Join-Path $root 'tmp/adaptive-tier-runs.json'
if(!(Test-Path -LiteralPath (Split-Path $receipt))){New-Item -ItemType Directory -Path (Split-Path $receipt)|Out-Null}
$hash=(Get-FileHash -LiteralPath $exe).Hash
$sources=@{}
foreach($file in Get-ChildItem -LiteralPath (Join-Path $root 'Projects/CMAA2/SMAA') -File | Where-Object {$_.Extension -in '.cpp','.h','.hlsl','.hlsli'}){
    $sources['Projects/CMAA2/SMAA/'+$file.Name]=(Get-FileHash -LiteralPath $file.FullName).Hash
}
$harnessHash=(Get-FileHash -LiteralPath (Join-Path $root 'Projects/CMAA2/AdaptiveTierValidation.inl')).Hash
$gitOptions=@('-c','gc.auto=0','-c',"safe.directory=$($root.Replace('\','/'))",'-C',$root)
$commitLines=@(& git @gitOptions rev-parse HEAD)
if($LASTEXITCODE -ne 0 -or $commitLines.Count -ne 1){throw 'Cannot identify worktree commit'}
$commit=$commitLines[0].Trim()
$dirtyLines=@(& git @gitOptions status --porcelain --untracked-files=all -- Projects/CMAA2/SMAA Projects/CMAA2/AdaptiveTierValidation.inl Projects/CMAA2/CMAA2Sample.cpp)
if($LASTEXITCODE -ne 0){throw 'Cannot identify renderer working-tree state'}
$dirty=$dirtyLines.Count -ne 0
$records=@()
if(Test-Path -LiteralPath $receipt){$records=@(Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json)}
if(@($records | Where-Object {$_.scene -eq $Scene -and $_.phase -eq $Phase -and $_.label -eq $Label}).Count -and !$RetryReason){throw 'Label already recorded; explicit retry reason required'}
if($Phase -in 'Benchmark','Profile' -and !@($records | Where-Object {$_.scene -eq $Scene -and $_.phase -eq 'Smoke' -and $_.set -eq $Set -and $_.executable_sha256 -eq $hash}).Count){throw 'Same-binary smoke of this mode set required before benchmark/profile'}
if(@(Get-Process CMAA2 -ErrorAction SilentlyContinue).Count){throw 'Existing CMAA2 process; no new run started'}
$gpuBefore=@(& nvidia-smi --query-gpu=name,driver_version,pstate,utilization.gpu,memory.used --format=csv,noheader)
if($LASTEXITCODE -ne 0){throw 'Cannot verify GPU state before execution'}
$gpuProcessesBefore=@(& nvidia-smi)
if($LASTEXITCODE -ne 0){throw 'Cannot inspect GPU processes before execution'}
$settings=Join-Path $root 'Projects/CMAA2/ApplicationSettings.xml'
$content=[System.IO.File]::ReadAllText($settings)
# Fixed capture geometry (windowed 1920x1061); the in-process size check still guards changes.
$windowSettings=[ordered]@{WindowPositionX=-1;WindowPositionY=-1;WindowClientSizeX=1920;WindowClientSizeY=1061;FullscreenState=1}
foreach($entry in $windowSettings.GetEnumerator()){
    $pattern="<$($entry.Key)>-?\d+</$($entry.Key)>"
    if(([regex]::Matches($content,$pattern)).Count -ne 1){throw "Unexpected window setting: $($entry.Key)"}
    $content=[regex]::Replace($content,$pattern,"<$($entry.Key)>$($entry.Value)</$($entry.Key)>")
}
if(([regex]::Matches($content,'<SceneChoice>\d+</SceneChoice>')).Count -ne 1){throw 'Unexpected initial scene settings'}
$sceneIndex=if($Scene -eq 'bistro'){0}else{2}
$content=[regex]::Replace($content,'<SceneChoice>\d+</SceneChoice>',"<SceneChoice>$sceneIndex</SceneChoice>")
$content=[regex]::Replace($content,'<CurrentAAOption>\d+</CurrentAAOption>','<CurrentAAOption>0</CurrentAAOption>')
[System.IO.File]::WriteAllText($settings,$content)
$output=Join-Path $OutputRoot $Label
New-Item -ItemType Directory -Force -Path $output | Out-Null
$started=[DateTime]::UtcNow.ToString('o')
$arguments=@("-smaaAdaptiveTier$Phase",$Scene,$output,$Set)
$autoBench=Join-Path $root 'Projects/CMAA2/AutoBench'
$reportsBefore=@(Get-ChildItem -LiteralPath $autoBench -Recurse -File -Filter '*_results.csv' -ErrorAction SilentlyContinue | ForEach-Object {$_.FullName})
$cleanRunner=Join-Path $root 'Tools/SMAA/run_clean_cmaa2.ps1'
$result=& $cleanRunner -CMAA2Arguments $arguments -Hidden -TimeoutSeconds $TimeoutSeconds
$pass=$result | Where-Object {$_ -match 'PASS:.*report='} | Select-Object -Last 1
if(!$pass -and $Phase -in 'Diagnostic','Profile','Sample'){
    # run_clean_cmaa2 only collects reports for *Test/*Capture/*Smoke/*Benchmark commands.
    $pass=$result | Where-Object {$_ -match '^PASS: clean CMAA2 process exited normally'} | Select-Object -Last 1
    $new=@(Get-ChildItem -LiteralPath $autoBench -Recurse -File -Filter '*_results.csv' | Where-Object {$reportsBefore -notcontains $_.FullName})
    if(!$pass -or $new.Count -ne 1){throw "No single new $Phase report"}
    $pass="$pass; report=$($new[0].FullName)"
}
if(!$pass){throw 'No completed result'}
$report=($pass -split 'report=',2)[1].Trim()
$text=Get-Content -LiteralPath $report -Raw
if($text -notmatch 'Aggregate: PASS'){throw 'Aggregate PASS missing'}
if($text -match '(?im)^\s*Aggregate[^\r\n]*\bFAIL\b' -or $text -match '(?im),\s*FAIL\s*(?:,|$)'){throw "Report contains a failed check: $report"}
if($text -notmatch 'Resolution:\s*1920\s*x\s*1061\b'){throw "Report does not have the fixed output resolution: $report"}
if((Get-FileHash -LiteralPath $exe).Hash -ne $hash){throw 'Executable changed during execution'}
$captureRoot=([regex]::Match($text,'capture_root,\s*([^,\r\n]+)')).Groups[1].Value.Trim()
$setHash=if($Set -like 'file:*'){(Get-FileHash -LiteralPath $Set.Substring(5)).Hash}else{''}
$records += [pscustomobject]@{harness='AdaptiveTierValidation';label=$Label;scene=$Scene;phase=$Phase;set=$Set;set_sha256=$setHash;window='hidden';expected_resolution=@(1920,1061);arguments=$arguments;scene_bootstrap=$sceneIndex;retry_reason=$RetryReason;
    worktree_root=$root;gpu_before=$gpuBefore;gpu_processes_before=$gpuProcessesBefore;
    git_head=$commit;renderer_dirty=$dirty;started_utc=$started;completed_utc=[DateTime]::UtcNow.ToString('o');executable_sha256=$hash;harness_sha256=$harnessHash;
    renderer_sha256=$sources;report=$report;report_sha256=(Get-FileHash -LiteralPath $report).Hash;capture_root=$captureRoot}
ConvertTo-Json -InputObject @($records) -Depth 5 | Set-Content -LiteralPath $receipt -Encoding utf8
Write-Output $pass
