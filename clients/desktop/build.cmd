@echo off
cd /d "%~dp0"
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /codepage:65001 /target:winexe /out:..\RangePair.exe /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Core.dll /resource:..\android\assets\range.sig,RangePair.manifest /resource:receivers.tsv,RangePair.receivers Receiver.cs RangePair.cs Network.cs Corrections.cs Uplink.cs
