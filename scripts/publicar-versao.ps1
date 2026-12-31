# ScrapCade OS: publica a versao compilada nas GitHub Releases (precisa do gh logado: gh auth login).
# Uso (no PowerShell do Windows):  powershell -File scripts\publicar-versao.ps1 [-So64] [-SemArm] [-Ensaio]
# Sobe para a tag v<VERSION> (SemVer, do arquivo VERSION na raiz), como versao normal (Latest: o atualizador so le essa):
#   - scrapcade-os-v<versao>-pc-64bits.iso       para instalar do zero (Rufus em qualquer modo, balenaEtcher, DVD)
#   - tos.squashfs, bzImage, initrd.gz           usados pela atualizacao automatica (Sistema > Atualizar o ScrapCade OS)
#   - BUILD_ID                                   numero da compilacao: o atualizador compara com o do PC
#   - SHA256SUMS                                 confere todos
#   - os mesmos de 32 bits (-32 no nome): a compilacao de 32 bits da mesma versao, aprovada no teste dela (ou -So64)
#   - tos-arm64.squashfs, partida-arm64-rpi.tar.gz, SHA256SUMS-arm64 e scrapcade-os-v<versao>-raspberry-pi.img.xz:
#     o ARM (Raspberry Pi), com o mesmo BUILD_ID, aprovado na bateria dele (ou -SemArm)
# Travas: so publica o que passou nos testes automaticos, com a versao no CHANGELOG e sem tag repetida.
# -Ensaio: confere tudo e mostra os arquivos, o comando e as notas, sem chamar o gh nem o git (nao confere a tag).
# [CmdletBinding()]: um parametro escrito errado (-Ensaoi) para com erro. Sem ele, o PowerShell ignora o parametro e
# o script publica de verdade.
[CmdletBinding()]
param([string]$Repo = "thiagotechmaker/scrapcade.os", [switch]$So64, [switch]$SemArm, [switch]$Ensaio, [string]$Pasta)
# "Continue": no PowerShell 5.1, com "Stop" qualquer texto que o gh escreve no stderr vira erro.
# Cada passo e conferido (arquivos com Test-Path, comandos pelo $LASTEXITCODE).
$ErrorActionPreference = "Continue"
$raiz = Split-Path $PSScriptRoot
# o padrao do -Pasta fica aqui: com o [CmdletBinding()], o $PSScriptRoot chega vazio no param (PowerShell 5.1)
if (-not $Pasta) { $Pasta = Join-Path $raiz "output\x86_64\images\atualizacao" }
function Para($m) { Write-Host "PARADO: $m"; exit 1 }
foreach ($f in "BUILD_ID", "VERSION") { if (-not (Test-Path "$Pasta\$f")) { Para "falta $Pasta\$f (compile antes: bash build-x86_64.sh)" } }

$b = (Get-Content "$Pasta\BUILD_ID").Trim()
$v = (Get-Content "$Pasta\VERSION").Trim()
if ($v -ne (Get-Content (Join-Path $raiz "VERSION")).Trim()) { Para "a compilacao e da versao $v, mas o arquivo VERSION diz outra: compile de novo" }
$ap = Join-Path $raiz "teste/aprovado"
if (-not (Test-Path $ap) -or (Get-Content $ap).Trim() -ne $b) { Para "a compilacao $b nao passou nos testes automaticos. Rode: bash tests/testar.sh" }

# notas da versao: a secao dela no CHANGELOG
$cl = Get-Content (Join-Path $raiz "CHANGELOG.md") -Encoding UTF8
$ini = ($cl | Select-String -Pattern ("^## \[" + [regex]::Escape($v) + "\]")).LineNumber
if (-not $ini) { Para "falta a secao [$v] no CHANGELOG.md" }
$fim = ($cl | Select-Object -Skip $ini | Select-String -Pattern "^## \[" | Select-Object -First 1).LineNumber
$secao = if ($fim) { $cl[$ini..($ini + $fim - 2)] } else { $cl[$ini..($cl.Count - 1)] }

if (-not $Ensaio) {
  gh release view "v$v" -R $Repo *> $null
  if ($LASTEXITCODE -eq 0) { Para "a tag v$v ja existe no GitHub: suba o numero no VERSION" }
}

$iso64 = "scrapcade-os-v$v-pc-64bits.iso"
$arq = "tos.squashfs","bzImage","initrd.gz","BUILD_ID","SHA256SUMS",$iso64 | ForEach-Object { Join-Path $Pasta $_ }
$notas = "**ScrapCade OS v$v** para PC de 64 bits (BIOS antigo e UEFI).`n`n" +
  "**Instalar do zero:** baixe ``$iso64`` e grave num pen drive de 4 GB ou mais com o Rufus (modo ISO ou DD, tanto faz) ou o balenaEtcher. " +
  "No primeiro boot o ScrapCade arruma o pen drive sozinho (sistema + partição SCRAP-DADOS para os jogos). Para ligar sem o pen drive: *Sistema > Instalar no disco do computador*.`n`n" +
  "**Já tem o ScrapCade:** ele avisa sozinho e atualiza em *Sistema > Atualizar o ScrapCade OS*, sem perder jogos nem saves. Se a versão nova não ligar, volta sozinho para a anterior. " +
  "Quem está na v0.19.0-beta ou antes precisa gravar o ``.iso`` uma vez (o atualizador antigo só reconhece tags de data)."

# 32 bits: sempre vai junto, a menos que -So64. Vale a compilacao de 32 bits da mesma versao, aprovada no teste dela
# (teste/aprovado-32 com o BUILD_ID dela). O numero pode ser outro, desde que nao seja menor que o de 64 bits: o
# atualizador compara o PC com o BUILD_ID publicado (o de 64 bits), e um 32 bits menor pediria a mesma versao de novo.
if (-not $So64) {
  $P32 = $Pasta -replace "x86_64", "i686"
  $sem32 = "Para subir so a de 64 bits: -So64"
  foreach ($f in "BUILD_ID", "VERSION") { if (-not (Test-Path "$P32\$f")) { Para "falta $P32\$f (compile: bash build-i686.sh $b). $sem32" } }
  $b32 = (Get-Content "$P32\BUILD_ID").Trim()
  if ((Get-Content "$P32\VERSION").Trim() -ne $v) { Para "a compilacao de 32 bits $b32 e de outra versao: compile de novo (bash build-i686.sh $b). $sem32" }
  $ap32 = Join-Path $raiz "teste/aprovado-32"
  if (-not (Test-Path $ap32) -or (Get-Content $ap32).Trim() -ne $b32) { Para "a compilacao de 32 bits $b32 nao passou no teste dela (bash tests/testar-32.sh). $sem32" }
  if ([int64]$b32 -lt [int64]$b) { Para "a compilacao de 32 bits ($b32) e mais velha que a de 64 bits ($b): o atualizador ofereceria a mesma versao de novo. Compile com o mesmo numero: bash build-i686.sh $b" }
  if ($b32 -ne $b) { Write-Host "32 bits: compilacao $b32 (a de 64 bits e $b), aprovada no teste dela" }
  $iso32 = "scrapcade-os-v$v-pc-32bits.iso"
  $arq += "tos-32.squashfs","bzImage-32","initrd-32.gz","SHA256SUMS-32",$iso32 | ForEach-Object { Join-Path $P32 $_ }
  $notas += "`n`n**PC de 32 bits** (Pentium 4, Pentium M, Atom): ``$iso32``. Leva os emuladores leves (sem PS2, GameCube, Wii, 3DS, PSP, Saturn e Dreamcast)."
}

# ARM (Raspberry Pi 4 e 5): sempre vai junto, a menos que -SemArm. As tres compilacoes saem com o mesmo BUILD_ID (o
# atualizador do Pi compara o dele com o publicado), e a do ARM precisa da bateria dela (teste/aprovado-arm64).
if (-not $SemArm) {
  $PA = $Pasta -replace "x86_64", "arm64"
  $dicaArm = "Para subir sem o ARM: -SemArm"   # nunca $semArm: o PowerShell nao separa maiusculas, e seria o -SemArm
  $apA = Join-Path $raiz "teste/aprovado-arm64"
  if (-not (Test-Path $apA)) { Para "falta a bateria do ARM (bash tests/testar-arm64.sh). $dicaArm" }
  $bA = (Get-Content $apA).Trim()
  if ($bA -ne $b) { Para "a bateria do ARM aprovou a compilacao $bA, e a de 64 bits e a $b. Compile com o mesmo numero (bash build-arm64.sh $b) e rode bash tests/testar-arm64.sh. $dicaArm" }
  $img = "scrapcade-os-v$v-raspberry-pi.img.xz"
  $arqA = @("tos-arm64.squashfs", "partida-arm64-rpi.tar.gz", "SHA256SUMS-arm64" | ForEach-Object { Join-Path $PA $_ }) + (Join-Path (Split-Path $PA) $img)
  foreach ($f in $arqA) { if (-not (Test-Path $f)) { Para "falta o arquivo $f (compile: bash build-arm64.sh $b). $dicaArm" } }
  # a pasta do ARM nao guarda o BUILD_ID: um arquivo mais novo que a aprovacao e de uma compilacao que a bateria nao viu
  $tA = (Get-Item $apA).LastWriteTime
  foreach ($f in $arqA) { if ((Get-Item $f).LastWriteTime -gt $tA) { Para "o ARM foi compilado de novo depois da bateria ($f): rode bash tests/testar-arm64.sh. $dicaArm" } }
  $arq += $arqA
  $notas += "`n`n**Raspberry Pi 4 e 5:** ``$img``. Grave com o Raspberry Pi Imager ou o balenaEtcher num cartão SD, pen drive ou SSD de 4 GB ou mais. " +
    "No primeiro boot, o espaço que sobra vira a partição SCRAP-DADOS, para os jogos."
}
$notas += "`n`nJogos, BIOS e ROMs não acompanham o sistema.`n`n### O que mudou`n" + ($secao -join "`n").Trim()
foreach ($f in $arq) { if (-not (Test-Path $f)) { Para "falta o arquivo $f" } }

if ($Ensaio) {   # para antes do git e do gh: nada sai do computador
  Write-Host "ENSAIO: $($arq.Count) arquivos (nada foi enviado, e a tag v$v nao foi conferida no GitHub)"
  foreach ($f in $arq) { Write-Host "  $f" }
  Write-Host "Comando: gh release create v$v -R $Repo --target <commit do HEAD> --title `"ScrapCade OS v$v`" --notes-file <notas> --latest <os $($arq.Count) arquivos>"
  Write-Host "Notas:"
  foreach ($l in ($notas -split "`n")) { Write-Host "> $l" }
  exit 0
}

$commit = (git -C $raiz -c safe.directory=* rev-parse HEAD).Trim()
$tmp = New-TemporaryFile
[IO.File]::WriteAllText($tmp, $notas, (New-Object Text.UTF8Encoding $false))   # UTF-8 sem BOM
gh release create "v$v" -R $Repo --target $commit --title "ScrapCade OS v$v" --notes-file $tmp --latest @arq
$ok = $LASTEXITCODE
Remove-Item $tmp
if ($ok) { Para "gh release create falhou" }
