param([Parameter(Mandatory=$true)][string]$Exe)
$ErrorActionPreference="Stop"
$dashboard=[Reflection.Assembly]::LoadFrom((Resolve-Path $Exe).Path).GetType("Dashboard")
$label=$dashboard.GetMethod("FirmwareLabel",[Reflection.BindingFlags]"NonPublic,Static")
foreach($revision in @(609,610,611,612,613,614,615,616,617,618,619,620,621,622,623,624,625,626,627,628,629,630,631,632,633,634,635,636,637,638)){
    $expected="v6." + ($revision % 100)
    if($label.Invoke($null,@("build=6 rev=$revision")) -ne $expected){throw "Wrong revision $revision"}
}
if($label.Invoke($null,@("build=6")) -ne "v6"){throw "Missing legacy fallback"}
Write-Output "Windows diagnostics firmware labels passed"

# Construct the actual dashboard without opening any serial port.
$form=[Activator]::CreateInstance($dashboard)
try{
    $header=@($form.Controls | Where-Object {$_.Top -lt 60} | Sort-Object Left)
    if('Connection guide' -notin $header.Text -or 'Tunnel + OTA' -notin $header.Text){throw "Missing navigation"}
    for($i=1;$i -lt $header.Count;$i++){
        if($header[$i-1].Right -gt $header[$i].Left){throw "Overlap before $($header[$i].Text)"}
    }
    Write-Output "Windows header bounds passed"
    $flags=[Reflection.BindingFlags]"NonPublic,Instance"
    $dashboard.GetField("ready",$flags).SetValue($form,$true)
    $state=$dashboard.GetMethod("ControlsState",$flags)
    foreach($medium in @("espnow","wifi","espnow")){
        $dashboard.GetField("lastStatus",$flags).SetValue($form,"build=6 rev=631 transport=$medium RANGEPAIR_BOARD=s3-n16r8 expanded=1")
        $state.Invoke($form,$null)
        if($medium -eq "wifi"){
            $button=$dashboard.GetField("channelButton",$flags).GetValue($form)
            if(!$button.Enabled -or $button.Text -ne "Wi-Fi maximum"){throw "Missing maximum selector"}
        }
        foreach($key in @("rate","all","run","pwr")){
            $enabled=$medium -eq "espnow" -or $key -in "pwr","run"
            if($dashboard.GetField($key,$flags).GetValue($form).Enabled -ne $enabled){
                throw "Unexpected $key state for $medium"
            }
        }
    }
    Write-Output "Windows rate controls follow the active link"
}finally{$form.Dispose()}
