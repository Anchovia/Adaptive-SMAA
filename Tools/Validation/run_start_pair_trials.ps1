param(
    [Parameter(Mandatory=$true)][string]$Tag,
    [int]$Pairs=20,
    [int]$GapSeconds=3,
    [int]$TimeoutSeconds=120,
    [Parameter(Mandatory=$true)][string]$OutputRoot
)
# Repeats the sequence that preceded both failed starts: a Bistro harness run that exits normally, then a
# Minecraft harness run a few seconds later. Both use the quick harness mode (one mode, 12 frames). Settings
# are rewritten before each start as the validation runner does. Records each exit code and keeps
# abort_stack.txt when a run wrote one.
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$exe=Join-Path $root 'Projects\CMAA2\CMAA2.exe'
$work=Split-Path $exe
$settings=Join-Path $work 'ApplicationSettings.xml'
$stack=Join-Path $work 'abort_stack.txt'
$scratch=$OutputRoot
New-Item -ItemType Directory -Force -Path $scratch | Out-Null
$env:IMPROVED_SMAA_QUICK='1'
$exeHash=(Get-FileHash -LiteralPath $exe).Hash.Substring(0,16)
function Start-One([string]$scene,[string]$out){
    if(@(Get-Process CMAA2 -ErrorAction SilentlyContinue).Count){throw 'Existing CMAA2 process; no new run started'}
    $content=[System.IO.File]::ReadAllText($settings)
    $sceneIndex=if($scene -eq 'bistro'){0}else{2}
    foreach($entry in ([ordered]@{WindowPositionX=-1;WindowPositionY=-1;WindowClientSizeX=1920;WindowClientSizeY=1061;FullscreenState=1;SceneChoice=$sceneIndex;CurrentAAOption=0}).GetEnumerator()){
        $pattern="<$($entry.Key)>-?\d+</$($entry.Key)>"
        if(([regex]::Matches($content,$pattern)).Count -ne 1){throw "Unexpected setting: $($entry.Key)"}
        $content=[regex]::Replace($content,$pattern,"<$($entry.Key)>$($entry.Value)</$($entry.Key)>")
    }
    [System.IO.File]::WriteAllText($settings,$content)
    $p=Start-Process -FilePath $exe -ArgumentList @('-improvedSmaaCapture',$scene,$out) -WorkingDirectory $work -WindowStyle Hidden -PassThru
    $exited=$p.WaitForExit($TimeoutSeconds*1000)
    if(!$exited){Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue;$p.WaitForExit()}
    Start-Sleep -Milliseconds 300
    return [pscustomobject]@{scene=$scene;timed_out=(-not $exited);exit_code=if($exited){'0x{0:X8}' -f ($p.ExitCode -band 0xFFFFFFFF)}else{''};seconds=[math]::Round(($p.ExitTime-$p.StartTime).TotalSeconds,1)}
}
$rows=@()
for($i=1;$i -le $Pairs;$i++){
    $b=Start-One 'bistro' (Join-Path $scratch "$Tag-$i-b")
    Start-Sleep -Seconds $GapSeconds
    $m=Start-One 'minecraft' (Join-Path $scratch "$Tag-$i-m")
    $kept=''
    if(Test-Path -LiteralPath $stack){$kept=Join-Path $scratch "abort_stack_$Tag-$i.txt";Move-Item -LiteralPath $stack -Destination $kept -Force}
    $row=[pscustomobject]@{tag=$Tag;pair=$i;exe=$exeHash;bistro_exit=$b.exit_code;bistro_seconds=$b.seconds;minecraft_exit=$m.exit_code;minecraft_seconds=$m.seconds;timed_out=($b.timed_out -or $m.timed_out);stack=$kept;remaining=@(Get-Process CMAA2 -ErrorAction SilentlyContinue).Count}
    $rows+=$row
    Write-Output ($row | ConvertTo-Json -Compress)
    Start-Sleep -Seconds 1
}
$rows | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $scratch "$Tag.json") -Encoding utf8
