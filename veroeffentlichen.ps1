# Shuttered v1.4.12 · Build 48 · 2026-12-30 · Veröffentlichen auf GitHub (UTF-8 mit BOM)
# Prüft alles, legt das Release an, vergleicht die SHA-256 und löscht erst danach alte Releases.
# Auf GitHub bleiben das neueste und das vorletzte Release, die Tags bleiben alle (Rules P60).
#
#   Probelauf (ändert nichts):  powershell -ExecutionPolicy Bypass -File veroeffentlichen.ps1 -Probelauf
#   Echt (fragt vorher nach):   powershell -ExecutionPolicy Bypass -File veroeffentlichen.ps1
#   Echt ohne Nachfrage:        ... -File veroeffentlichen.ps1 -OhneNachfrage
#
# Vorher nötig: build.bat, Releases\Release-Notes-vX.Y.Z.md, alles committet und gepusht.
param([switch]$Probelauf, [switch]$OhneNachfrage)

$ErrorActionPreference = 'Stop'
$repo = 'housi666/Shuttered'
$behalten = 2
Set-Location -LiteralPath $PSScriptRoot
try { [Console]::OutputEncoding = New-Object System.Text.UTF8Encoding $false } catch {}
$fehler = New-Object System.Collections.ArrayList

# Echter Lauf: sofort abbrechen. Probelauf: merken und weiter zeigen.
function Add-Fehler([string]$text) {
    if ($Probelauf) { [void]$fehler.Add($text); Write-Host "  [X]  $text" -ForegroundColor Red }
    else { throw $text }
}
function Write-Ok([string]$text) { Write-Host "  [OK] $text" -ForegroundColor Green }

# Programm aufrufen und bei Fehlercode abbrechen
function Invoke-Prog([string]$prog, [string[]]$argumente) {
    $alt = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    try { $aus = & $prog @argumente; $code = $LASTEXITCODE } finally { $ErrorActionPreference = $alt }
    if ($code -ne 0) { throw "$prog $($argumente -join ' ') ist fehlgeschlagen (Code $code)" }
    return $aus
}
function Get-Releases {
    $json = (Invoke-Prog 'gh' @('api', "repos/$repo/releases?per_page=100")) -join "`n"
    $liste = ConvertFrom-Json $json
    return @($liste | ForEach-Object { $_ })
}
function Get-RemoteTags {
    return @(Invoke-Prog 'git' @('ls-remote', '--tags', "https://github.com/$repo.git") | Where-Object { $_ })
}
function ConvertTo-Version([string]$tag) {
    if ($tag -match '^v(\d+\.\d+\.\d+)$') { return [version]$Matches[1] }
    return $null
}

try {
    if ($Probelauf) { Write-Host "PROBELAUF: es wird nichts veröffentlicht und nichts gelöscht.`n" -ForegroundColor Yellow }

    # ---------------------------------------------------------------- 1. Version und Setup
    Write-Host '1. Version und Setup'
    $cm = Get-Content -Raw -Encoding UTF8 -LiteralPath 'CMakeLists.txt'
    if ($cm -notmatch 'project\(HousiShutter VERSION (\d+\.\d+\.\d+)\)') { throw 'Version in CMakeLists.txt nicht gefunden' }
    $version = $Matches[1]
    if ($cm -notmatch 'set\(HOUSI_BUILD (\d+)\)') { throw 'HOUSI_BUILD in CMakeLists.txt nicht gefunden' }
    $build = $Matches[1]
    if ($cm -notmatch 'set\(HOUSI_PHASE (\w+)\)') { throw 'HOUSI_PHASE in CMakeLists.txt nicht gefunden' }
    $phase = $Matches[1]
    $tag = "v$version"
    $titel = if ($phase -eq 'Release') { "Shuttered $tag" } else { "Shuttered $tag ($phase)" }
    $name = "Shuttered-Setup-v$version-Build$build.exe"
    $notizen = "Releases\Release-Notes-v$version.md"
    Write-Ok "$titel, Build $build"

    $setup = $null; $sha = ''
    $setups = @(Get-ChildItem -Path 'installer\Output\*.exe' -ErrorAction SilentlyContinue)
    if ($setups.Count -eq 1 -and $setups[0].Name -eq $name) {
        $setup = $setups[0]
        $sha = (Get-FileHash -LiteralPath $setup.FullName -Algorithm SHA256).Hash.ToLower()
        Write-Ok "$name  SHA-256 $sha"
        # Quellen, die nach dem Bauen geändert wurden, stecken nicht im Setup
        $quellen = @(Get-ChildItem -Path 'Source', 'Resources' -Recurse -File) + @(Get-Item 'CMakeLists.txt', 'Rechtstexte.txt', 'Rechtstexte_EN.txt', 'installer\HousiShutter.iss')
        $neuer = @($quellen | Where-Object { $_.LastWriteTime -gt $setup.LastWriteTime })
        if ($neuer.Count -gt 0) { Add-Fehler "Nach dem Bauen geändert, zuerst build.bat: $($neuer.Name -join ', ')" } else { Write-Ok 'Setup ist neuer als alle Quellen' }
    }
    else { Add-Fehler "In installer\Output muss genau $name liegen, gefunden: $(if ($setups.Count) { $setups.Name -join ', ' } else { 'nichts' })" }
    if (Test-Path -LiteralPath $notizen) { Write-Ok $notizen } else { Add-Fehler "$notizen fehlt" }

    # ---------------------------------------------------------------- 2. Git
    Write-Host '2. Git'
    $zweig = "$(Invoke-Prog 'git' @('rev-parse', '--abbrev-ref', 'HEAD'))"
    if ($zweig -ne 'main') { Add-Fehler "Zweig ist $zweig statt main" }
    $url = "$(Invoke-Prog 'git' @('remote', 'get-url', 'origin'))"
    if ($url -notmatch "github\.com[:/]$([regex]::Escape($repo))(\.git)?$") { Add-Fehler "origin zeigt nicht auf $repo" }
    $offen = @(Invoke-Prog 'git' @('-c', 'core.safecrlf=false', 'status', '--porcelain') | Where-Object { $_ })
    if ($offen.Count -gt 0) { Add-Fehler "$($offen.Count) Dateien sind nicht committet" } else { Write-Ok 'alles committet' }
    [void](Invoke-Prog 'git' @('fetch', '--quiet', 'origin'))
    $kopf = "$(Invoke-Prog 'git' @('rev-parse', 'HEAD'))"
    $fern = "$(Invoke-Prog 'git' @('rev-parse', 'origin/main'))"
    if ($kopf -ne $fern) { Add-Fehler 'main und origin/main sind nicht gleich, zuerst pushen' } else { Write-Ok "gepusht ($($kopf.Substring(0,7)))" }

    # ---------------------------------------------------------------- 3. GitHub
    Write-Host '3. GitHub'
    $releases = Get-Releases
    $vorhanden = @($releases | Where-Object { $_.tag_name -eq $tag })
    $schonDa = $false
    if ($vorhanden.Count -gt 0) {
        $a = @($vorhanden[0].assets)
        if ($sha -and $a.Count -eq 1 -and $a[0].name -eq $name -and $a[0].digest -eq "sha256:$sha") {
            $schonDa = $true; Write-Ok "$tag ist schon veröffentlicht und identisch, nur das Aufräumen folgt"
        }
        else { Add-Fehler "Release $tag gibt es schon, mit anderer Datei. Version erhöhen." }
    }
    else {
        $tagZeile = @(Get-RemoteTags | Where-Object { $_ -match "refs/tags/$([regex]::Escape($tag))$" })
        if ($tagZeile.Count -gt 0 -and -not $tagZeile[0].StartsWith($kopf)) { Add-Fehler "Tag $tag gibt es schon und zeigt auf einen anderen Commit" }
        else { Write-Ok "$tag ist noch frei" }
    }
    $hoehere = @($releases | Where-Object { $v = ConvertTo-Version $_.tag_name; $v -and $v -gt [version]$version })
    if ($hoehere.Count -gt 0) { Add-Fehler "Es gibt schon eine höhere Version: $($hoehere.tag_name -join ', ')" }

    # ---------------------------------------------------------------- 4. Defender
    Write-Host '4. Defender'
    if ($setup) {
        $mp = Get-ChildItem "$env:ProgramData\Microsoft\Windows Defender\Platform\*\MpCmdRun.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1 -ExpandProperty FullName
        if (-not $mp) { $mp = "$env:ProgramFiles\Windows Defender\MpCmdRun.exe" }
        if (Test-Path -LiteralPath $mp) {
            & $mp -Scan -ScanType 3 -File $setup.FullName -DisableRemediation | Out-Null
            if ($LASTEXITCODE -eq 0) { Write-Ok 'keine Bedrohung gefunden' } else { Add-Fehler "Defender meldet einen Fund oder Fehler (Code $LASTEXITCODE)" }
        }
        else { Add-Fehler 'MpCmdRun.exe nicht gefunden, Setup nicht geprüft' }
    }
    else { Write-Host '  übersprungen, kein passendes Setup' }

    # ---------------------------------------------------------------- 5. Plan
    # Nach Versionsnummer sortiert. Entwürfe und fremde Tag-Namen werden nie gelöscht.
    Write-Host '5. Plan'
    $tags = @($releases | Where-Object { -not $_.draft -and (ConvertTo-Version $_.tag_name) } | ForEach-Object { $_.tag_name })
    $alle = @(@($tags) + $tag | Select-Object -Unique | Sort-Object { ConvertTo-Version $_ } -Descending)
    $bleibt = @($alle | Select-Object -First $behalten)
    $weg = @($alle | Select-Object -Skip $behalten)
    if (-not $schonDa) { Write-Host "  Neu:     $titel mit $name" }
    Write-Host "  Bleibt:  $($bleibt -join ', ')"
    Write-Host "  Löschen: $(if ($weg.Count) { $weg -join ', ' } else { 'nichts' }) (Tags bleiben)"

    if ($Probelauf) {
        Write-Host ''
        if ($fehler.Count) { Write-Host "PROBELAUF ENDE: Ein echter Lauf würde abbrechen, $($fehler.Count) Punkt(e) offen. Nichts geändert." -ForegroundColor Yellow; exit 2 }
        Write-Host 'PROBELAUF ENDE: Alles bereit. Nichts geändert.' -ForegroundColor Green; exit 0
    }
    if ($schonDa -and $weg.Count -eq 0) { Write-Host "`nNichts zu tun." -ForegroundColor Green; exit 0 }
    if (-not $OhneNachfrage) {
        $antwort = Read-Host "`nSo ausführen? Zum Bestätigen ja eintippen"
        if ($antwort -ne 'ja') { Write-Host 'Abgebrochen, nichts geändert.'; exit 1 }
    }

    # ---------------------------------------------------------------- 6. Veröffentlichen
    if (-not $schonDa) {
        Write-Host '6. Veröffentlichen'
        [void](Invoke-Prog 'gh' @('release', 'create', $tag, $setup.FullName, '--repo', $repo, '--target', $kopf, '--title', $titel, '--notes-file', $notizen, '--latest'))
        Write-Ok 'Release angelegt'
    }

    # ---------------------------------------------------------------- 7. Prüfen
    Write-Host '7. Prüfen'
    $neu = ConvertFrom-Json ((Invoke-Prog 'gh' @('api', "repos/$repo/releases/latest")) -join "`n")
    $datei = @($neu.assets)
    if ($neu.tag_name -ne $tag -or $neu.draft -or $neu.prerelease) { throw "$tag ist nicht das neueste normale Release. Nichts gelöscht." }
    if ($datei.Count -ne 1 -or $datei[0].name -ne $name -or $datei[0].digest -ne "sha256:$sha") { throw 'SHA-256 auf GitHub stimmt nicht mit der lokalen Datei überein. Nichts gelöscht.' }
    Write-Ok "SHA-256 stimmt, $($neu.html_url)"

    # ---------------------------------------------------------------- 8. Aufräumen
    Write-Host '8. Aufräumen'
    if ($weg.Count -eq 0) { Write-Ok 'nichts zu löschen' }
    else {
        $vorher = Get-RemoteTags
        foreach ($t in $weg) {
            if ($bleibt -contains $t) { throw "Schutz: $t darf nicht gelöscht werden" }
            [void](Invoke-Prog 'gh' @('release', 'delete', $t, '--repo', $repo, '--yes'))   # ohne --cleanup-tag: der Tag bleibt
            Write-Ok "Release $t gelöscht"
        }
        $nachher = Get-RemoteTags
        $fehlt = @($vorher | Where-Object { $nachher -notcontains $_ })
        if ($fehlt.Count -gt 0) { throw "Diese Tags fehlen: $($fehlt -join '; ')" }
        Write-Ok "alle $($vorher.Count) Tags sind noch da"
    }
    Write-Host "`nFERTIG: $titel ist veröffentlicht." -ForegroundColor Green
    exit 0
}
catch {
    Write-Host "`nABBRUCH: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
