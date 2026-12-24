# Packs the launcher's channel WAD from a template channel WAD.
#   pack_channel.ps1 -Template <wad> -Art <folder> -Dol ..\forwarder-<pack>.dol -Out <wad> -Sharpii <folder with Sharpii.exe> [-HardwareAccess]
# From the template come the WAD's certificates, ticket and TMD, the small loader that runs first (content 1) and the banner's layout and
# animations, all untouched. New are the banner's and icon's pictures (the template's sizes, in the template's own texture headers), the sound, the
# names, and the program that the loader starts (content 2: the forwarder).
#   -Template <wad>      a channel made from the Virtual Console Super Nintendo template (textures SnesBG, SnesLogo, SnesConL, SnesConR, SnesIcon1,
#                        SnesIcon2), with the loader for the console the WAD is for. Retro Rewind's two channel WADs are such: RetroRewind.wad has the
#                        loader for a Wii (138,752 bytes), RetroRewindVWii.wad the one for a Wii U (4,800 bytes); nothing else differs between them
#   -Art <folder>        bg.png, logo.png, conl.png, conr.png, icon1.png, icon2.png and sound.wav (make_art.py; luminous/ has the pictures)
#   -Place <list>        panes of the template's layout that go somewhere else, with spaces between: "banner:SnesLogo=0,120 banner:SnesConL=0,20" (bnrpack.py --place)
#   -PaneSize <list>     the same for their sizes: "banner:SnesLogo=276,128"        -Wide <list>  those that keep their proportions on 16:9: "banner:SnesLogo"
#   -Resize              the banner's pictures may have other sizes than the template's
#   -Title, -Id          the channel's name and its four letters (Luminous Launcher, ULUM)
#   -HardwareAccess      the title may use the hardware's registers (TMD access rights 1). The forwarder doesn't need it
#   -Direct              no loader: the forwarder itself is the content the channel starts with (content 1; dolboot.py gives it the start a console
#                        expects there), and content 2 is a few unused bytes. For a Wii: nothing then ran before the forwarder (the template's loader
#                        for a Wii hands over without closing what it had opened in the system software: dolboot.py says more)
#   -Sharpii <folder>    Sharpii 1.7.3 (https://github.com/mogzol/sharpii): it unpacks and packs the WAD itself, which needs what a WAD's encryption needs.
#                        It is built for .NET 2.0; where only .NET 4 is there, a Sharpii.exe.config next to it makes it run (written here if missing)
#   -KeepBanner <file>   a copy of the banner file that went in, to compare with the one a console or an emulator has after installing the WAD
#   -Banner <file>       another channel's banner file (its content 0, 00000000.app): its banner, icon and sound, with their layouts, animations and
#                        pictures, go in as they are, with -Title as the names (bnrpack.py --from). -Art is not needed then. CTGP Classic's channel
#                        has the old CTGP-R Classic channel's (2026-12-21)
# NOT used: Sharpii's "U8 -p" and its -title. Its archive packer writes each folder's parent wrong, and the Wii Menu never gets past such a channel
# (black screen after "Press A"): the banner file is built by bnrpack.py, which rebuilds a known-good one byte for byte (bnrpack.py --check).
# Sharpii's WAD packing leaves a banner file it is given as it is. Its -f makes a signature no console looks at: truchasign.py does that part.
# A program that lies on 0x81000000..0x8100007F is refused: built with libogc 3 it stops on a console before it has drawn anything (..\Makefile says why).
param([Parameter(Mandatory = $true)][string]$Template, [string]$Art = '', [Parameter(Mandatory = $true)][string]$Dol,
    [Parameter(Mandatory = $true)][string]$Out, [Parameter(Mandatory = $true)][string]$Sharpii, [string]$Title = 'Luminous Launcher', [string]$Id = 'ULUM',
    [switch]$HardwareAccess, [switch]$Direct, [string]$KeepBanner = '', [string]$Python = 'python', [string]$Work = '', [string]$Banner = '', [string]$Place = '', [string]$PaneSize = '', [string]$Wide = '', [switch]$Resize)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
if ($Id -notmatch '^[A-Z0-9]{4}$') { throw 'the id has to be 4 capital letters or digits' }
$parts = if ($Banner) { @($Banner) } elseif ($Art) { @("$Art\bg.png", "$Art\logo.png", "$Art\conl.png", "$Art\conr.png", "$Art\icon1.png", "$Art\icon2.png", "$Art\sound.wav") } else { throw 'either -Art or -Banner' }
foreach ($f in @($Template, $Dol, "$Sharpii\Sharpii.exe") + $parts) { if (-not (Test-Path -LiteralPath $f)) { throw "not found: $f" } }
if (-not (Test-Path -LiteralPath "$Sharpii\Sharpii.exe.config")) {
    [IO.File]::WriteAllText("$Sharpii\Sharpii.exe.config", "<?xml version=`"1.0`"?>`r`n<configuration>`r`n  <startup useLegacyV2RuntimeActivationPolicy=`"true`">`r`n    <supportedRuntime version=`"v4.0`" sku=`".NETFramework,Version=v4.0`"/>`r`n  </startup>`r`n</configuration>`r`n")
    "   (wrote $Sharpii\Sharpii.exe.config, so that Sharpii runs on .NET 4)"
}
# the program's sections (a DOL: 18 file offsets, 18 addresses, 18 sizes, all big-endian)
$image = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Dol).ProviderPath)
function Get-Word([int]$at) { return [long]$image[$at] * 16777216 + [long]$image[$at + 1] * 65536 + [long]$image[$at + 2] * 256 + [long]$image[$at + 3] }
foreach ($i in 0..17) {
    $address = Get-Word (72 + 4 * $i); $size = Get-Word (144 + 4 * $i)
    if ($size -gt 0 -and $address -lt 2164260992 -and ($address + $size) -gt 2164260864) { # 0x81000080, 0x81000000
        throw ("{0} has a section at 0x{1:X8}, {2} bytes: it lies on 0x81000000..0x8100007F, which a program's start-up overwrites for a moment. Link it somewhere else (..\Makefile says why)." -f (Split-Path $Dol -Leaf), $address, $size)
    }
}
if (-not $Work) { $Work = Join-Path ([IO.Path]::GetTempPath()) ('channel-pack-' + [Guid]::NewGuid().ToString('N').Substring(0, 8)) }
if (Test-Path -LiteralPath $Work) { [IO.Directory]::Delete($Work, $true) }; New-Item -ItemType Directory $Work | Out-Null
function Invoke-Sharpii([string[]]$a) {
    $line = ($a | ForEach-Object { if ($_ -match '[\s"]') { '"' + $_.Replace('"', '\"') + '"' } else { $_ } }) -join ' '
    $p = Start-Process -FilePath "$Sharpii\Sharpii.exe" -ArgumentList $line -WorkingDirectory $Sharpii -NoNewWindow -PassThru -RedirectStandardOutput "$Work\sharpii.out" -RedirectStandardError "$Work\sharpii.err"
    $null = $p.Handle
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force -Confirm:$false; throw "Sharpii did not end: $line" }
    $said = @(Get-Content "$Work\sharpii.out", "$Work\sharpii.err" -ErrorAction SilentlyContinue)
    if (-not ($said -match 'completed succesfully')) { $said | ForEach-Object { "   sharpii: $_" }; throw "Sharpii did not do it: $line" }
}
function Invoke-Python([string[]]$a) {
    $before = $ErrorActionPreference; $ErrorActionPreference = 'Continue' # (or what the script writes to its error output ends this one before it is shown)
    $said = & $Python -B @a 2>&1 | ForEach-Object { "$_" }; $code = $LASTEXITCODE
    $ErrorActionPreference = $before
    if ($code -ne 0) { $said | ForEach-Object { "   $_" }; throw "failed: $($a[0]): $($said -join " | ")" }
    return $said
}
function Get-Sha([string]$p) { return (Get-FileHash -LiteralPath $p -Algorithm SHA1).Hash.ToLower() }
try {
    # the template, taken apart; the banner file built anew from its parts
    Invoke-Sharpii 'WAD', '-u', $Template, "$Work\wad"
    $pictures = [ordered]@{ 'banner:arc/timg/SnesBG.tpl' = 'bg'; 'banner:arc/timg/SnesLogo.tpl' = 'logo'; 'banner:arc/timg/SnesConL.tpl' = 'conl'; 'banner:arc/timg/SnesConR.tpl' = 'conr'
        'icon:arc/timg/SnesIcon1.tpl' = 'icon1'; 'icon:arc/timg/SnesIcon2.tpl' = 'icon2' }
    $more = @(); foreach ($p in @($Place -split '\s+' | Where-Object { $_ })) { $more += @('--place', $p) }
    foreach ($p in @($PaneSize -split '\s+' | Where-Object { $_ })) { $more += @('--size', $p) }
    foreach ($p in @($Wide -split '\s+' | Where-Object { $_ })) { $more += @('--wide', $p) }
    if ($Resize) { $more += '--resize' }
    foreach ($k in $pictures.Keys) { $more += @('--picture', "$k=$Art\$($pictures[$k]).png") }
    if ($Banner) { "   banner: $(Invoke-Python @("$here\bnrpack.py", '--from', $Banner, "$Work\00000000.app", '--title', $Title))" }
    else { "   banner: $(Invoke-Python (@("$here\bnrpack.py", "$Work\wad\00000000.app", "$Work\00000000.app", '--title', $Title, '--sound', "$Art\sound.wav") + $more))" }
    Copy-Item -LiteralPath "$Work\00000000.app" "$Work\wad\00000000.app" -Force
    if ($Direct) {
        "   $(Invoke-Python @("$here\dolboot.py", $Dol, "$Work\boot.dol"))"
        Copy-Item -LiteralPath "$Work\boot.dol" "$Work\wad\00000001.app" -Force
        [IO.File]::WriteAllBytes("$Work\wad\00000002.app", [Text.Encoding]::ASCII.GetBytes('Not used: this channel starts with its own program (content 1).'.PadRight(64)))
    }
    else { Copy-Item -LiteralPath $Dol "$Work\wad\00000002.app" -Force }
    $tmd = @(Get-ChildItem "$Work\wad" -Filter *.tmd)[0].FullName
    if ($HardwareAccess) { $b = [IO.File]::ReadAllBytes($tmd); $b[0x1D8] = 0; $b[0x1D9] = 0; $b[0x1DA] = 0; $b[0x1DB] = ($b[0x1DB] -bor 1); [IO.File]::WriteAllBytes($tmd, $b) }
    $loader = Get-Sha "$Work\wad\00000001.app"

    # packed with the new id (no -title: the names are in the banner file, and Sharpii would write that file anew to change them), then signed
    if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Confirm:$false }
    Invoke-Sharpii 'WAD', '-p', "$Work\wad", $Out, '-id', $Id, '-f'
    "$(Split-Path $Out -Leaf): $((Get-Item -LiteralPath $Out).Length) bytes, $(if ($Direct) { 'no loader, the program' } else { 'loader' }) $((Get-Item "$Work\wad\00000001.app").Length) bytes$(if ($HardwareAccess) { ', hardware access' })"
    Invoke-Python @("$here\truchasign.py", $Out)

    # taken apart again: the loader and the forwarder have to be what went in. (The banner file can't be judged this way: Sharpii writes it out with
    # one field emptied. Compare -KeepBanner's copy with the installed title's content 0 instead.)
    Invoke-Sharpii 'WAD', '-u', $Out, "$Work\again"
    $bad = @()
    if ((Get-Sha "$Work\again\00000001.app") -ne $loader) { $bad += 'content 1' }
    if (-not $Direct -and (Get-Sha "$Work\again\00000002.app") -ne (Get-Sha $Dol)) { $bad += 'the forwarder' }
    if ($bad.Count) { throw "taken apart again, these are not what went in: $($bad -join ', ')" }
    if ($KeepBanner) { Copy-Item -LiteralPath "$Work\00000000.app" $KeepBanner -Force }
    "   taken apart again: $(if ($Direct) { 'the program is' } else { 'the loader and the forwarder are' }) as it went in"
}
finally { if (Test-Path -LiteralPath $Work) { [IO.Directory]::Delete($Work, $true) } }
