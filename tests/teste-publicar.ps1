# Teste do scripts/publicar-versao.ps1 numa raiz falsa (arquivos de mentira, numa pasta temporaria), com um gh falso na
# frente do PATH e o -Repo de um repositorio que nao existe: nenhum caso chega ao GitHub. So roda o -Ensaio e as travas
# (o caminho que publica nunca e testado).
# Uso (no PowerShell do Windows):  powershell -NoProfile -File tests\teste-publicar.ps1 [-Script <outro publicar-versao.ps1>]
param([string]$Script)
$ErrorActionPreference = "Continue"
if (-not $Script) { $Script = Join-Path (Split-Path $PSScriptRoot) "scripts\publicar-versao.ps1" }
if (-not $env:TEMP) { Write-Host "PARADO: sem a pasta temporaria (TEMP)"; exit 2 }
$R = Join-Path $env:TEMP "scrapcade-teste-publicar"
if (Test-Path $R) { Remove-Item -Recurse -Force $R }
$v = "0.26.0-beta"; $b = "202612310500"
function Escreve($rel, $texto) {
  $p = Join-Path $R $rel
  New-Item -ItemType Directory -Force (Split-Path $p) | Out-Null
  [IO.File]::WriteAllText($p, $texto)
}
$P64 = "output\x86_64\images\atualizacao"; $P32 = "output\i686\images\atualizacao"; $PA = "output\arm64\images\atualizacao"
$IMG = "output\arm64\images\scrapcade-os-v$v-raspberry-pi.img.xz"
$A64 = "tos.squashfs", "bzImage", "initrd.gz", "BUILD_ID", "SHA256SUMS", "scrapcade-os-v$v-pc-64bits.iso"
$A32 = "tos-32.squashfs", "bzImage-32", "initrd-32.gz", "SHA256SUMS-32", "scrapcade-os-v$v-pc-32bits.iso"
$AA = "tos-arm64.squashfs", "partida-arm64-rpi.tar.gz", "SHA256SUMS-arm64", "scrapcade-os-v$v-raspberry-pi.img.xz"
Escreve "VERSION" "$v`n"
Escreve "CHANGELOG.md" "# Changelog`n`n## [$v] - 2026-12-31`n`n- teste`n`n## [0.25.1-beta] - 2026-12-30`n`n- antes`n"
Escreve "teste\aprovado" "$b`n"
Escreve "teste\aprovado-32" "$b`n"
foreach ($p in $P64, $P32) { Escreve "$p\BUILD_ID" "$b`n"; Escreve "$p\VERSION" "$v`n" }
foreach ($f in $A64) { if ($f -ne "BUILD_ID") { Escreve "$P64\$f" "x" } }
foreach ($f in $A32) { Escreve "$P32\$f" "x" }
foreach ($f in $AA) { if ($f -notlike "*.img.xz") { Escreve "$PA\$f" "x" } }
Escreve $IMG "x"
Escreve "bin\gh.cmd" "@echo off`r`necho %* >> `"%~dp0gh-chamadas.txt`"`r`nexit /b 1`r`n"
New-Item -ItemType Directory -Force (Join-Path $R "scripts") | Out-Null
Copy-Item $Script (Join-Path $R "scripts\publicar-versao.ps1")
$env:PATH = (Join-Path $R "bin") + ";" + $env:PATH
$gh = (Get-Command gh -ErrorAction SilentlyContinue).Source
if ($gh -ne (Join-Path $R "bin\gh.cmd")) { Write-Host "PARADO: o gh deste teste nao e o falso ($gh)"; exit 2 }
$ps1 = Join-Path $R "scripts\publicar-versao.ps1"
$log = Join-Path $R "bin\gh-chamadas.txt"
$falhas = 0

# Caso <nome> <argumentos> <saida esperada> <texto que tem de aparecer, ou ""> <nomes dos arquivos listados, ou $null>
function Caso($nome, $argumentos, $saida, $tem, $nomes) {
  if (Test-Path $log) { Remove-Item $log }
  $o = (& powershell -NoProfile -File $ps1 -Repo "exemplo/nao-existe" @argumentos 2>&1 | Out-String)
  $e = $LASTEXITCODE
  $erros = @()
  if ($e -ne $saida) { $erros += "saida $e (esperada $saida)" }
  if ($tem -and -not $o.Contains($tem)) { $erros += "sem o texto '$tem'" }
  if (Test-Path $log) { $erros += "chamou o gh: $((Get-Content $log) -join ' / ')" }
  if ($null -ne $nomes) {
    $lista = @([regex]::Matches($o, "(?m)^  (\S.*?)\s*$") | ForEach-Object { Split-Path -Leaf $_.Groups[1].Value })
    $m = [regex]::Match($o, "ENSAIO: (\d+) arquivos")
    if (-not $m.Success -or [int]$m.Groups[1].Value -ne $nomes.Count) { $erros += "a contagem nao e $($nomes.Count)" }
    $dif = @(Compare-Object ($nomes | Sort-Object) ($lista | Sort-Object))
    if ($dif.Count) { $erros += "lista diferente: $(($dif | ForEach-Object { $_.SideIndicator + $_.InputObject }) -join ' ')" }
  }
  if ($erros.Count) {
    $script:falhas++
    Write-Host "FALHOU  $nome : $($erros -join '; ')"
    Write-Host ("        " + (($o.Trim() -split "`r?`n") | Select-Object -First 4) -join "`n        ")
  } else { Write-Host "ok      $nome" }
}

$apA = Join-Path $R "teste\aprovado-arm64"
# um -Ensaio escrito errado tem de parar com erro: sem isso, o script ignora o parametro e publica de verdade
# (o erro tem de citar o parametro: um script que nem compila tambem sai com 1)
Caso "parametro escrito errado (-Ensaoi): para" @("-Ensaoi") 1 "Ensaoi" $null
Caso "sem a bateria do ARM: para" @("-Ensaio") 1 "falta a bateria do ARM (bash tests/testar-arm64.sh). Para subir sem o ARM: -SemArm" $null
Caso "sem a bateria do ARM, com -SemArm: os 11 de hoje" @("-Ensaio", "-SemArm") 0 "" ($A64 + $A32)
[IO.File]::WriteAllText($apA, "$b`n")
Caso "com a bateria do ARM: 15 arquivos, e as notas do Raspberry Pi" @("-Ensaio") 0 "Raspberry Pi Imager" ($A64 + $A32 + $AA)
Caso "so 64 bits, com o ARM: 10 arquivos" @("-Ensaio", "-So64") 0 "" ($A64 + $AA)
Caso "so 64 bits, sem o ARM: 6 arquivos" @("-Ensaio", "-So64", "-SemArm") 0 "" $A64
# o ARM compilado de novo depois da bateria: o mesmo numero no aprovado-arm64, mas um arquivo mais novo que ele
$sq = Join-Path $R "$PA\tos-arm64.squashfs"
(Get-Item $sq).LastWriteTime = (Get-Date).AddMinutes(10)
Caso "ARM compilado de novo depois da bateria: para" @("-Ensaio") 1 "depois da bateria" $null
(Get-Item $sq).LastWriteTime = (Get-Date).AddMinutes(-10)
[IO.File]::WriteAllText($apA, "202612300000`n")
Caso "bateria do ARM de outra compilacao: para" @("-Ensaio") 1 "bash build-arm64.sh $b" $null
[IO.File]::WriteAllText($apA, "$b`n")
Remove-Item (Join-Path $R $IMG)
Caso "sem o cartao: para" @("-Ensaio") 1 "raspberry-pi.img.xz" $null
Write-Host "teste-publicar: $falhas falha(s)"
if (-not $falhas) { Remove-Item -Recurse -Force $R }
exit ([int]($falhas -gt 0))
