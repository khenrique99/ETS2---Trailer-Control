<#
.SYNOPSIS
  Cria a release no GitHub no padrao do Kelvin (modelo portatil: ajuste so o bloco CONFIGURACAO).

.DESCRIPTION
  Confere antes de publicar: tag v<versao>+<alvo>.<jogo> (jogo = major.minor.x, ".x" obrigatorio), titulo
  "<NOME> <versao> — <ALVO> <jogo>", exatamente um zip <ZIP>-v<versao>-<ALVO>-<jogo>-plugins.zip em dist\,
  versao X.Y.Z (estavel => --latest = Atual) ou X.Y.Z-experimental (=> --prerelease = Experimental),
  corpo bilingue com a linha --- e os blocos "### Mudancas" / "### Changes" de 1 a 3 linhas.
  Nunca renomeie nem apague tag/asset de release publicada.

.EXAMPLE
  ./scripts/publish-release.ps1 -Game 1.62.x -NotesFile docs\release-notes-1.0.1.md
  ./scripts/publish-release.ps1 -Game 1.62.x -Branch dev -NotesFile docs\release-notes-1.1.0-experimental.md
#>
param(
    [Parameter(Mandatory)] [string]$Game,
    [Parameter(Mandatory)] [string]$NotesFile,
    [string]$Branch = 'main'
)

# ===== CONFIGURACAO (unico trecho a mudar de projeto para projeto) =====
$PluginName   = 'Trailer Control'                  # aparece no titulo da release
$ZipPrefix    = 'TrailerControl'                  # prefixo do zip gerado pelo build
$Target       = 'ETS2'                            # ETS2 | ATS ... (no titulo e no zip; minusculo na tag)
$VersionFile  = 'CMakeLists.txt'                  # project(... VERSION x.y.z) + set(TC_RELEASE_SUFFIX ...)
# =======================================================================

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if ($Game -notmatch '^\d+\.\d+\.x$') { throw "-Game deve ser major.minor + '.x' (ex.: 1.62.x): $Game" }

# Versao: numero do project(... VERSION x.y.z) + sufixo opcional de set(TC_RELEASE_SUFFIX "-experimental")
$cmake = Get-Content (Join-Path $root $VersionFile) -Raw
$numeric = ([regex]::Match($cmake, 'project\([^)]*VERSION\s+(\d+\.\d+\.\d+)')).Groups[1].Value
$suffix = ([regex]::Match($cmake, 'set\(TC_RELEASE_SUFFIX\s+"([^"]*)"')).Groups[1].Value
$version = "$numeric$suffix"
if ($version -notmatch '^\d+\.\d+\.\d+(-experimental)?$') { throw "Versao fora do padrao X.Y.Z ou X.Y.Z-experimental em ${VersionFile}: '$version'" }
$isExperimental = $version.EndsWith('-experimental')
$tag = "v$version+$($Target.ToLower()).$Game"
$zip = "dist\$ZipPrefix-v$version-$Target-$Game-plugins.zip"
if (-not (Test-Path $zip)) { throw "Zip nao encontrado: $zip. Rode o build com o mesmo jogo ($Game)." }
if (@(Get-ChildItem dist -Filter *.zip).Count -ne 1) { throw 'dist\ deve ter exatamente um .zip (o site usa o primeiro como botao Baixar).' }
if (-not (Test-Path $NotesFile)) { throw "Notas nao encontradas: $NotesFile" }
if ((git branch --show-current) -ne $Branch) { throw "Publique a release a partir da $Branch." }
if (git status --porcelain) { throw 'Working tree com alteracoes.' }
if ($isExperimental -and $Branch -eq 'main') { throw "Versao $version e experimental: publique a partir da dev, nunca da main." }

$notes = Get-Content $NotesFile -Raw -Encoding UTF8
if ($notes -match '<VERSAO>|<JOGO>') { throw 'Notas ainda com <VERSAO>/<JOGO> do modelo.' }
if ($notes -notmatch '(?m)^---\s*$') { throw 'Notas sem a linha --- entre a secao em portugues e a em ingles.' }
# (c-cedilha por codigo: o PowerShell 5.1 le .ps1 sem BOM como ANSI)
foreach ($h in @("### Mudan$([char]0x00E7)as", '### Changes')) {
    $m = [regex]::Match($notes, "(?ms)^$h[ \t]*\r?\n(.*?)(?=^#|^---|\z)")
    if (-not $m.Success) { throw "Notas sem o bloco '$h'." }
    $lines = @($m.Groups[1].Value -split '\r?\n' | Where-Object { $_.Trim() })
    if ($lines.Count -lt 1 -or $lines.Count -gt 3) { throw "O bloco '$h' deve ter de 1 a 3 linhas (tem $($lines.Count))." }
}

$dash = [char]0x2014
$title = "$PluginName $version $dash $Target $Game"
$ghArgs = @('release', 'create', $tag, $zip, '--title', $title, '--notes-file', $NotesFile, '--target', $Branch)
if ($isExperimental) { $ghArgs += '--prerelease' } else { $ghArgs += '--latest' }
gh @ghArgs
if ($LASTEXITCODE -ne 0) { throw 'gh release create falhou' }
Write-Host "Release $tag criada ($(if ($isExperimental) { 'Experimental' } else { 'Atual' }))."
