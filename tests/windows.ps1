param([Parameter(Mandatory=$true)][string]$Exe)
$ErrorActionPreference="Stop"
$dashboard=[Reflection.Assembly]::LoadFrom((Resolve-Path $Exe).Path).GetType("Dashboard")
$label=$dashboard.GetMethod("FirmwareLabel",[Reflection.BindingFlags]"NonPublic,Static")
foreach($revision in @(609,610,611,612,613,614,615,616,617,618,619,620,621,622,623,624,625,626,627)){
    $expected="v6." + ($revision % 100)
    if($label.Invoke($null,@("build=6 rev=$revision")) -ne $expected){throw "Wrong revision $revision"}
}
if($label.Invoke($null,@("build=6")) -ne "v6"){throw "Missing legacy fallback"}
Write-Output "Windows diagnostics firmware labels passed"
