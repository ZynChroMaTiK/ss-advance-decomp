param(
    [ValidateRange(1,16)][int]$Players=2,
    [ValidateRange(0,3)][int]$Arena=0,
    [ValidateRange(120,3600)][int]$Frames=180,
    [ValidateRange(1024,65535)][int]$Port=24681,
    [switch]$MixedRenderers
)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$exe=Join-Path $root 'build/native-windows/Release/ssa_native_game.exe'
$output=Join-Path $root 'build/multiplayer-check'
New-Item -ItemType Directory -Path $output -Force | Out-Null
$processes=@()
try {
    for($peer=0;$peer -lt $Players;$peer++) {
        $role=if($peer -eq 0) { "--host $Players --arena $Arena" } else { '--join 127.0.0.1' }
        $renderer=if($MixedRenderers -and $peer -eq 0) { '--vulkan' } else { '--original-renderer' }
        $arguments="orig/SSA.gba $role --name Sam$peer --color $peer --port $Port --net-frames $Frames $renderer --resolution 320x240 --mute --save-file build/multiplayer-check/peer-$peer-save.dat --snapshot build/multiplayer-check/peer-$peer.bmp"
        $process=Start-Process -FilePath $exe -WorkingDirectory $root -WindowStyle Hidden -ArgumentList $arguments `
            -RedirectStandardOutput (Join-Path $output "peer-$peer.out") -RedirectStandardError (Join-Path $output "peer-$peer.err") -PassThru
        $null=$process.Handle # Retain the handle so ExitCode survives a fast exit.
        $processes+= $process
    }
    $deadline=[DateTime]::UtcNow.AddSeconds(30+$Frames/30)
    do {
        $active=@($processes | Where-Object { -not $_.HasExited })
        if(!$active.Count) { break }
        if([DateTime]::UtcNow -gt $deadline) { throw 'UDP frontend test timed out.' }
        Start-Sleep -Milliseconds 100
    } while($true)
    for($peer=0;$peer -lt $Players;$peer++) {
        $processes[$peer].WaitForExit()
        $out=Get-Content -LiteralPath (Join-Path $output "peer-$peer.out") -Raw
        $err=Get-Content -LiteralPath (Join-Path $output "peer-$peer.err") -Raw
        if($processes[$peer].ExitCode -ne 0 -or $out -notmatch "Arena peer\d+: $Frames synchronized simulation ticks" -or
           $err -match 'failed|mismatch|timed out|connection closed') {
            throw "Peer $peer failed (exit $($processes[$peer].ExitCode))`n$out`n$err"
        }
    }
    [ordered]@{ result='pass'; players=$Players; arena=$Arena; ticks_per_peer=$Frames;
        transport='UDP IPv4, localhost, separate Windows game processes'; mixed_renderers=[bool]$MixedRenderers;
        limits='No physical LAN, router/port-forwarding or Internet test.' } |
        ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'result.json') -Encoding UTF8
    Write-Output "PASS: $Players native Windows peers, arena $Arena, $Frames ticks each; captures in build/multiplayer-check."
} finally {
    foreach($process in $processes) { if(!$process.HasExited) { Stop-Process -Id $process.Id }; $process.Dispose() }
}
