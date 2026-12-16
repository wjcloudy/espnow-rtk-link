param([Parameter(Mandatory=$true)][string]$Sdk,[Parameter(Mandatory=$true)][string]$Keystore,
      [string]$Work="$PSScriptRoot\build")
$ErrorActionPreference='Stop'
$Work=(New-Item -ItemType Directory -Force -Path $Work).FullName
$bt="$Sdk\android-15"; $jar="$Sdk\android-35\android.jar"
if(!(Test-Path "$bt\aapt2.exe")){$bt="$Sdk\build-tools\35.0.0";$jar="$Sdk\platforms\android-35\android.jar"}
function Assert-Step {if($LASTEXITCODE -ne 0){throw "Build step failed: $LASTEXITCODE"}}
$utf=[Text.UTF8Encoding]::new($false)
$html=((Get-Content "$PSScriptRoot\..\src\dashboard.h" -Raw -Encoding utf8) -split 'R"RP\(')[1].Split(')RP";',[StringSplitOptions]::None)[0]
$html=$html.Replace('</head>','<link rel="stylesheet" href="map.css"><link rel="stylesheet" href="pages.css"></head>').Replace('href="#live" class="active"','href="#live"').Replace('<nav>','<nav><a href="#gps" class="active">GPS</a>').Replace('<main>','<main>'+(Get-Content "$PSScriptRoot\gps.html" -Raw -Encoding utf8))
$html=$html.Replace('async function request(path,init){','async function request(path,init){if(path==="/state"){const s=Phone.state();if(!s)throw Error("offline");return s}if(path==="/cmd"){if(!Phone.command(init.body))throw Error("Command unavailable");return "OK"}')
$html=$html.Replace('</body>','<script src="map.js"></script><script src="align.js"></script><script src="station.js"></script><script>document.getElementById("csv").onclick=e=>{e.preventDefault();Phone.export("rover.csv")}</script><script src="pages.js"></script></body>')
$rtk=Get-Content "$PSScriptRoot\rtk.html" -Raw -Encoding utf8
$panel=($rtk -split '<!-- PANEL -->')[1].Split('<!-- END PANEL -->',[StringSplitOptions]::None)[0]
$script=($rtk -split '/\* RTK SCRIPT \*/')[1].Split('/* END SCRIPT */',[StringSplitOptions]::None)[0]
$html=$html.Replace('</main>',$panel+'</main>').Replace('</body>','<script>'+$script+'</script></body>')
[xml]$manifest=Get-Content "$PSScriptRoot\AndroidManifest.xml" -Raw -Encoding utf8
$version=$manifest.DocumentElement.GetAttribute('versionName','http://schemas.android.com/apk/res/android')
if($version -notmatch '^\d+(\.\d+)*$'){throw 'Missing or invalid Android version name'}
$html=$html.Replace('RangePair</strong>',('RangePair</strong><small class="appVersion">Android v'+$version+'</small>'))
$html=$html -replace '<footer>RangePair [\d.]+ ·',("<footer>RangePair Android v$version ·")
$html=$html.Replace('<title>RangePair · Rover</title>',"<title>RangePair Android v$version</title>")
if(!$html.Contains("RangePair Android v$version ·") -or !$html.Contains("Android v$version</small>")){throw 'Version missing from Android dashboard'}
$usb=Get-Content "$PSScriptRoot\usb.html" -Raw -Encoding utf8
$html=$html.Replace('<section id="gps">','<section id="gps">'+(Get-Content "$PSScriptRoot\connect.html" -Raw -Encoding utf8))
$html=$html.Replace('<article><h2>Diagnostics</h2>', $usb+'<article><h2>Diagnostics</h2>')
if(!$html.Contains('id="usbFlash"')){throw 'Missing USB update control'}
$html=$html.Replace("IPv4 routing enabled. Stop it before a radio change or update.","Encrypted routing is active.").Replace("Transport for TCP, UDP and ping between the two local networks.","Connect both local networks over ESP-NOW.")
$html=$html.Replace("s.tunnel?'Encrypted routing is active.'","(s.ap===0&&!s.usbLan)?'Enable the rover hotspot under Menu → USB & hotspot.':s.tunnel?'Encrypted routing is active.'")
$html=$html.Replace("s.fw!==6||upgrading||s.busy","s.fw!==6||(s.ap===0&&!s.usbLan)||upgrading||s.busy")
$binary="$PSScriptRoot\assets\range.bin"
$manifestBytes=[IO.File]::ReadAllBytes("$PSScriptRoot\assets\range.sig")
if($manifestBytes.Length -ne 108){throw 'Invalid OTA signature file'}
$hash=(Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash
if([BitConverter]::ToString($manifestBytes,12,32).Replace('-','') -ne $hash){throw 'OTA manifest and firmware differ'}
[IO.File]::WriteAllText("$PSScriptRoot\assets\range.sha256",$hash,[Text.Encoding]::ASCII)
[IO.File]::WriteAllText("$PSScriptRoot\assets\index.html",$html,$utf)
New-Item -ItemType Directory -Force -Path "$Work\classes","$Work\dex" | Out-Null
& "$bt\aapt2.exe" compile --dir "$PSScriptRoot\res" -o "$Work\res.zip"
Assert-Step
& "$bt\aapt2.exe" link -I $jar --manifest "$PSScriptRoot\AndroidManifest.xml" -A "$PSScriptRoot\assets" -o "$Work\base.apk" "$Work\res.zip"
Assert-Step
$files=(Get-ChildItem "$PSScriptRoot\src\*.java").FullName
& javac -encoding UTF-8 -source 8 -target 8 -bootclasspath "$bt\core-lambda-stubs.jar;$jar" -d "$Work\classes" $files
Assert-Step
& jar cf "$Work\app.jar" -C "$Work\classes" .
Assert-Step
& java -cp "$bt\lib\d8.jar" com.android.tools.r8.D8 --release --min-api 26 --lib $jar --output "$Work\dex" "$Work\app.jar"
Assert-Step
& jar uf "$Work\base.apk" -C "$Work\dex" classes.dex
Assert-Step
& "$bt\zipalign.exe" -f 4 "$Work\base.apk" "$Work\aligned.apk"
Assert-Step
& java -jar "$bt\lib\apksigner.jar" sign --ks $Keystore --ks-pass env:RANGEPAIR_STORE_PASS --out "$Work\RangePair.apk" "$Work\aligned.apk"
Assert-Step
& java -jar "$bt\lib\apksigner.jar" verify --verbose "$Work\RangePair.apk"
Assert-Step
Copy-Item -LiteralPath "$Work\RangePair.apk" -Destination "$PSScriptRoot\..\RangePair.apk" -Force
