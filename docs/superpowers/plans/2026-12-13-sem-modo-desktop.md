# Tirar o modo desktop: plano de construção

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O ScrapCade OS v0.23.0-beta sai sem o modo desktop (opção do painel, scripts e programas). O X continua no 64 bits, só para o Xbox e o PS3.

**Architecture:** A mudança passa por três lugares. O menu (`scrapcade.cpp`) perde a opção e o caminho de volta. O overlay perde os scripts e os arquivos do desktop. As duas defconfigs perdem os pacotes, e os pacotes locais do Gnumeric e do L3afpad saem do `external`. O RPCS3 passa a declarar no `Config.in` as bibliotecas que hoje recebe de carona dos pacotes do desktop. As duas arquiteturas compilam do zero e passam pela conferência de bibliotecas. A bateria ganha um teste próprio do X com o xemu e o RPCS3.

**Tech Stack:** Buildroot (BR2_EXTERNAL em `external/`), C++17 com SDL2 (menu), shell (overlay e bateria), QEMU com KVM (bateria), Python 3 com Pillow (conferência).

**Spec:** `docs/superpowers/specs/2026-12-13-sem-modo-desktop-design.md`

Este é o primeiro dos dois planos da v0.23.0-beta. O segundo (`2026-12-13-consoles-3d.md`) parte do código como este plano deixa, inclusive a numeração das opções do painel.

## Global Constraints

- Repositório `~/t-os` no WSL (Ubuntu-24.04), ramo `dev`. Os comandos rodam dentro do WSL, na raiz do t-os (do Git Bash: `MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -- bash -lc 'cd ~/t-os && ...'`).
- Commit sempre por caminho, com o autor na linha de comando: `git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit -m "<tipo>: <assunto>" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- <caminhos>`. Mensagens no estilo Conventional Commits, em português.
- Nada de editar arquivo do WSL pelo Windows (`\\wsl.localhost`) com uma compilação rodando: perde o +x.
- Nunca duas QEMUs de teste ao mesmo tempo: `bash tests/testar-32.sh` e só depois `bash tests/testar.sh`. Não usar o `testar-rapido.sh`.
- O sistema não apaga nada da SCRAP-DADOS: a pasta `system/desktop` de quem usou o desktop fica como está.
- Fica no 64 bits: `BR2_PACKAGE_XORG7`, `BR2_PACKAGE_XSERVER_XORG_SERVER` (e o `_MODULAR`), `BR2_PACKAGE_XDRIVER_XF86_INPUT_LIBINPUT`, `BR2_PACKAGE_XAPP_XINIT`, `BR2_PACKAGE_MESA3D_OPENGL_GLX` e o `etc/X11/xorg.conf.d/00-teclado.conf` do overlay. Fica nas duas: `BR2_PACKAGE_NANO` e a DejaVu Sans (o menu usa `DejaVuSans.ttf` e `DejaVuSans-Bold.ttf`).
- Os arquivos de teste do Xbox e do PS3 são bytes aleatórios criados na hora em `teste/`. Nenhuma BIOS, firmware ou jogo de verdade entra no teste.
- Publicar não faz parte deste plano: só com o ok do usuário, depois dos dois planos.

## Review Focus

1. **PC que atualiza (OTA) com a pref `voltar=desktop` gravada.** O esperado é o menu abrir normal, sem tentar abrir nada. Teste (Tarefa 1): nenhum código lê `prefs["voltar"]` depois da mudança.
2. **Biblioteca do Xbox ou do PS3 que só chegava pelos pacotes do desktop** (GTK, WebKit, xterm). Se ela sumir, o jogo volta na hora com "Esse jogo não abriu". Testes: conferência de bibliotecas do 64 bits (Tarefa 2) e o teste do X na bateria (Tarefa 3).
3. **32 bits sem X, com algum pacote que fica ainda pedindo a libX11.** Se isso acontecer, o RetroArch ou o menu não abrem. Testes (Tarefa 2): nenhum arquivo do X no `target` do 32 bits e conferência de bibliotecas do 32 bits. Na Tarefa 3, a bateria de 32 bits abre um jogo.
4. **Texto velho.** README, site, docs ou a tradução ainda falam do modo desktop. Teste (Tarefa 4): a busca por "modo desktop", "desktop mode", `tos-desktop` e pelos programas que saíram só acha o histórico do CHANGELOG e os documentos de desenho e plano.
5. **Número de opção errado na bateria depois da remoção.** A bateria abriria a opção vizinha (Reiniciar, Desligar, Instalar no HD) no lugar da que queria. Teste (Tarefa 3): as fotos `p_motor`, `p_comojogar` e `p_info` batem com as referências de hoje.

---

### Tarefa 1: Menu e overlay sem o desktop

**Files:**
- Modify: `external/package/scrapcade/src/scrapcade.cpp`
- Modify: `external/package/scrapcade/data/en.txt`
- Modify: `external/board/x86_64/post-build.sh` (comentário das linhas 17 a 19)
- Delete: `external/board/common/rootfs-overlay/usr/bin/tos-desktop`, `tos-desktop-sessao` e `tos-navegador`, e as pastas `external/board/common/rootfs-overlay/usr/share/tos-desktop/` e `.../usr/share/applications/`
- Modify: `tests/testar.sh`, `tests/testar-32.sh`, `tests/testar-extra.sh`
- Delete: `tests/referencias/p_desktop.png`

**Interfaces:**
- Produces: o painel com 54 opções (0 a 53). As de 0 a 45 não mudam. SISTEMA fica com 42 IDIOMA, 43 ATUALIZAR, 44 AUTOUPD, 45 INSTALL, 46 ENGINE, 47 DESEMPENHO, 48 HELP, 49 INFO, 50 PADRAO, 51 SUSPENDER, 52 REBOOT e 53 OFF. O plano das miniaturas parte desta numeração.

- [ ] **Step 1: Busca que acha o desktop (falha esperada)**

```bash
grep -nE 'OPT_DESKTOP|\bDESKTOP\b|prefs\["voltar"\]|tos-desktop|modo desktop' external/package/scrapcade/src/scrapcade.cpp
grep -nE 'modo desktop|Modo desktop|área de trabalho' external/package/scrapcade/data/en.txt
ls -d external/board/common/rootfs-overlay/usr/bin/tos-desktop* external/board/common/rootfs-overlay/usr/bin/tos-navegador \
      external/board/common/rootfs-overlay/usr/share/tos-desktop external/board/common/rootfs-overlay/usr/share/applications
grep -n 'p_desktop' tests/testar.sh
```
Expected: todas acham algo. No `scrapcade.cpp`, por volta das linhas 1238, 1252, 1283, 1414, 1532, 3188 a 3196, 4349 e 4703 a 4707. No `en.txt`, as linhas 165, 341 e 473. No `testar.sh`, a linha 140.

- [ ] **Step 2: Tirar a opção do menu**

No `scrapcade.cpp`:
- tirar `OPT_DESKTOP` do enum e da seção SISTEMA em `SECOES`;
- tirar os `case OPT_DESKTOP` de `optLabel`, `optAjuda` e `optAction`;
- tirar a constante `DESKTOP`;
- tirar o bloco `if (prefs["voltar"] == "desktop") { ... execl(DESKTOP ...) }` antes do `execl` que reabre o menu;
- tirar a menção ao desktop no comentário perto da linha 4349.

Quem tiver `voltar=desktop` gravado de uma versão antiga fica com a chave no arquivo, sem nenhum código que a leia.

No `en.txt`, tirar as três linhas do desktop: "Abre uma área de trabalho…", "O modo desktop entra numa próxima versão do ScrapCade" e "Modo desktop".

- [ ] **Step 3: Tirar do overlay**

```bash
git rm -r -q external/board/common/rootfs-overlay/usr/bin/tos-desktop external/board/common/rootfs-overlay/usr/bin/tos-desktop-sessao \
  external/board/common/rootfs-overlay/usr/bin/tos-navegador external/board/common/rootfs-overlay/usr/share/tos-desktop \
  external/board/common/rootfs-overlay/usr/share/applications
```
No `post-build.sh`, o comentário passa a dizer que o X só abre pelo `tos-jogar`, para o Xbox e o PS3. O `rm -f "$TARGET_DIR/etc/init.d/S40xorg"` continua: o X não pode ligar no boot.

- [ ] **Step 4: Bateria renumerada**

No `tests/testar.sh`:
- apagar a linha `opt 46; k ret; sleep 40; shot p_desktop`;
- `opt 47` (p_motor) vira `opt 46`;
- `opt 49` (p_comojogar) vira `opt 48`;
- `opt 50` (p_info) vira `opt 49`.

No `tests/testar-32.sh` (linha 47), `opt 50` vira `opt 49`. Depois, `git rm tests/referencias/p_desktop.png`.

No `tests/testar-extra.sh` (linha 185), `opt 51` (Padrão de fábrica) vira `opt 50`. As outras opções dele (3, 22, 0, 43, 1, 11, 4, 5, 13, 6 e 35) vêm antes do desktop e não mudam.

- [ ] **Step 5: Repetir o Step 1**

Expected: os greps não acham nada. O `ls` responde "No such file or directory" para os quatro caminhos.

- [ ] **Step 6: O menu compila**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 scrapcade-dirclean scrapcade 2>&1 | tail -5
```
Expected: termina sem erro e sem aviso novo do `scrapcade.cpp` (variável ou função sem uso).

- [ ] **Step 7: Commit**

```bash
git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit \
  -m "feat(menu)!: tira o modo desktop do painel e do overlay" \
  -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" \
  -- external/package/scrapcade external/board/common/rootfs-overlay external/board/x86_64/post-build.sh tests
```

### Tarefa 2: Pacotes fora das duas versões

**Files:**
- Modify: `external/configs/tos_x86_64_defconfig`, `external/configs/tos_i686_defconfig`
- Modify: `external/Config.in` (as linhas `source` de fribidi, libgsf, goffice, gnumeric e l3afpad)
- Delete: `external/package/fribidi/`, `external/package/libgsf/`, `external/package/goffice/`, `external/package/gnumeric/`, `external/package/l3afpad/`
- Modify: `external/package/rpcs3-bin/Config.in`

**Interfaces:**
- Consumes: Tarefa 1 (o overlay já não chama nenhum programa que sai).
- Produces: `output/x86_64` e `output/i686` compilados do zero com o mesmo `TOS_BUILD_ID`, prontos para a bateria da Tarefa 3.

- [ ] **Step 1: Medir antes (falha esperada)**

```bash
ls -l output/x86_64/images/atualizacao/*.iso output/i686/images/atualizacao/*.iso
grep -cE '^BR2_PACKAGE_(FLUXBOX|XTERM|FEH|DEJAVU_MONO|LIBGTK3|NETSURF|PCMANFM|MPV|MUPDF|ADWAITA_ICON_THEME|HICOLOR_ICON_THEME|GNUMERIC|L3AFPAD|WEBKITGTK|XAPP_XRANDR)' \
  external/configs/tos_x86_64_defconfig external/configs/tos_i686_defconfig
grep -cE '^BR2_PACKAGE_X' external/configs/tos_i686_defconfig
```
Expected: os tamanhos de hoje (o .iso da v0.22.3 tem 856.686.592 bytes no 64 e 580.911.104 no 32; anotar os que aparecerem) e contagens maiores que zero nos três greps.

- [ ] **Step 2: Defconfigs**

- **Nas duas:** tirar toda linha que comece por `BR2_PACKAGE_` seguido de FLUXBOX, XTERM, FEH, DEJAVU_MONO, LIBGTK3 (e os `LIBGTK3_*`), NETSURF (e os `NETSURF_*`), PCMANFM, MPV, MUPDF, ADWAITA_ICON_THEME, HICOLOR_ICON_THEME, GNUMERIC, L3AFPAD, WEBKITGTK (e os `WEBKITGTK_*`) ou XAPP_XRANDR. O `xrandr` só era chamado pelo menu do Fluxbox.
- **Só no i686:** tirar também todo o X, isto é, cada linha `BR2_PACKAGE_X*` (XORG7, XSERVER_*, XDRIVER_*, XAPP_*, XLIB_*, XFONT_*, XUTIL_*) e `BR2_PACKAGE_MESA3D_OPENGL_GLX`, mais qualquer opção `*_X11` que ainda estiver escrita (`grep -nE 'X11|XORG|GLX' external/configs/tos_i686_defconfig` não acha nada no fim).

- [ ] **Step 3: Pacotes locais**

Tirar de `external/Config.in` as cinco linhas `source` (fribidi, libgsf, goffice, gnumeric, l3afpad) e apagar as cinco pastas com `git rm -r -q`.

O fribidi local pode sair: só o `gnumeric` faz `select BR2_PACKAGE_FRIBIDI`. O libass do ffmpeg usa o `BR2_PACKAGE_LIBFRIBIDI` do próprio Buildroot (conferido em 13/12).

- [ ] **Step 4: O RPCS3 declara o que usa**

Em `external/package/rpcs3-bin/Config.in`, junto do `depends on BR2_x86_64`, acrescentar `depends on BR2_PACKAGE_XORG7`. Acrescentar também um `select` para cada pacote que dá biblioteca pedida pelo RPCS3 e que não está garantido pelo menu: `BR2_PACKAGE_E2FSPROGS`, `BR2_PACKAGE_FONTCONFIG`, `BR2_PACKAGE_GMP`, `BR2_PACKAGE_LIBGPG_ERROR`, `BR2_PACKAGE_LIBXCB`, `BR2_PACKAGE_VULKAN_LOADER`, `BR2_PACKAGE_WAYLAND`, `BR2_PACKAGE_XLIB_LIBICE`, `BR2_PACKAGE_XLIB_LIBSM` e `BR2_PACKAGE_XLIB_LIBX11`. A lista saiu do `readelf` dos arquivos do `rpcs3-bin`, cruzado com o `packages-file-list.txt` da compilação 202612122031. O menu já garante alsa-lib, freetype, libdrm, mesa3d e zlib.

O xemu é uma AppImage aberta com as bibliotecas dentro e não pediu nada de fora. Quem confere o xemu é o teste da Tarefa 3.

- [ ] **Step 5: Compilar as duas do zero**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 clean
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 clean
export TOS_BUILD_ID=$(date +%Y%m%d%H%M)
bash build-x86_64.sh & bash build-i686.sh $TOS_BUILD_ID; wait
```
Rodar em segundo plano: leva horas, e o ccache ajuda. Expected: `tail -3 output/x86_64/build.log` e `tail -3 output/i686/build.log` mostram `EXIT=0`.

Se algum pacote que fica pedir X ou GTK no i686, a compilação ou o Step 6 mostram. O conserto é tirar o X daquele pacote (opção do pacote ou `select` condicional), nunca devolver o X.

- [ ] **Step 6: Conferir (passa)**

```bash
python3 tests/conferir-bibliotecas.py output/x86_64/target && python3 tests/conferir-bibliotecas.py output/i686/target
find output/i686/target \( -name 'libX11.so*' -o -name Xorg -o -name xinit -o -name 'libgtk-3*' \) | wc -l
find output/x86_64/target \( -name 'libgtk-3*' -o -name 'libwebkit*' -o -name fluxbox -o -name pcmanfm -o -name 'mupdf*' \
  -o -name 'netsurf*' -o -name xterm -o -name feh -o -name mpv -o -name gnumeric -o -name l3afpad -o -name xrandr \) | wc -l
ls output/x86_64/target/usr/bin/Xorg output/x86_64/target/usr/bin/xinit output/x86_64/target/usr/bin/nano output/i686/target/usr/bin/nano
ls -l output/x86_64/images/atualizacao/*.iso output/i686/images/atualizacao/*.iso
```
Expected:
- as duas conferências saem com 0 e "0 problemas";
- os dois `find` dão `0`;
- os quatro programas do `ls` existem;
- cada .iso fica uns 50 MB menor que no Step 1. Anotar os dois números para o CHANGELOG.

- [ ] **Step 7: Commit**

```bash
git add -A external/configs external/Config.in external/package
git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit \
  -m "build!: tira os programas do modo desktop das duas versões" \
  -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- external/configs external/Config.in external/package
```

### Tarefa 3: Teste do X com o xemu e o RPCS3, e as duas baterias

**Files:**
- Modify: `tests/testar.sh` (bloco novo depois do bloco do som, antes do `log "fim: ..."`)
- Modify: `tests/conferir.py` (duas linhas em `ESPERADO`)

**Interfaces:**
- Consumes: as imagens da Tarefa 2. Os ajudantes do `testar.sh` (`k`, `up`, `enc`, `senha`, `log`, `$Q`, `$EFI`, `$I`). A página do menu: `PUT /fs/enviar?a=<pasta>&n=<nome>` grava um arquivo, e `GET /fs/baixar?p=Registros/<arquivo>` lê `/userdata/system/logs`.
- Produces: as linhas de registro `ps3: X abriu, sem biblioteca faltando` e `xbox: X abriu, sem biblioteca faltando` no resumo, e as fotos `teste/emu_ps3.ppm` e `teste/emu_xbox.ppm`. As fotos ficam fora do `z_*` de propósito: com BIOS falsa a tela do emulador muda de uma vez para outra, e quem olha é uma pessoa, não o `conferir.py`.

- [ ] **Step 1: A conferência espera o teste novo (falha esperada)**

Acrescentar ao `ESPERADO` do `conferir.py`:
```python
(r"ps3: X abriu, sem biblioteca faltando", "PS3: o tos-jogar abre o X e o RPCS3 sem o desktop"),
(r"xbox: X abriu, sem biblioteca faltando", "Xbox: o tos-jogar abre o X e o xemu sem o desktop"),
```
Run: `python3 tests/conferir.py teste tests/referencias`. Expected: as duas verificações novas aparecem como falhadas (o resumo da última bateria não tem essas linhas).

- [ ] **Step 2: O bloco do teste no `testar.sh`**

O bloco usa três boots no mesmo disco novo (`teste/t-x.img`, cópia do `$I/disk.img` com `truncate -s 3G`, UEFI, `-nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080`):

1. **Boot 1:** primeiro boot e perfil, com as mesmas teclas do bloco principal (`sleep 30; senha; sleep 60; k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15`).
   - Envia pela página, com o `up`:
     - em `bios`: `mcpx_1.0.bin`, `Complex_4627.bin`, `xbox_hdd.qcow2` e `PS3UPDAT.PUP`, cada um com 1 MB de `/dev/urandom`. O HD falso também evita o download do HD do xemu;
     - em `roms/xbox`: `Teste Xbox.iso` (1 MB aleatório);
     - em `roms/ps3`: `Teste PS3.ps3`, que é só a linha `Teste PS3`.
   - `sleep 15`. O carrossel continua no PortMaster, que o S00dados cria e que já estava na tela antes dos envios (a foto `sc_carrossel` de hoje mostra isso).
   - `k e; sleep 3`: o RB vai para a lista do PS3, a primeira depois de Todos (o PS3 vem antes do Xbox no catálogo).
   - `k ret; sleep 60`, foto `echo "screendump $TOS/teste/emu_ps3.ppm"`, `echo quit`.
2. **Boot 2:** `sleep 30; senha; sleep 60; k ret; sleep 15` (escolhe o perfil). Registra `log "ps3: $(resumo_x ps3)"`. Depois `k right; sleep 2; k ret; sleep 60`, foto `emu_xbox.ppm`, `echo quit`.
3. **Boot 3:** `sleep 30; senha; sleep 60; k ret; sleep 10`, `log "xbox: $(resumo_x xbox)"` e `echo quit`.

Cada boot roda com `timeout 300 $Q $EFI ...` e saída em `teste/q-x1.log`, `q-x2.log` e `q-x3.log`.

O ajudante fica no começo do bloco. Ele lê o registro que o `tos-jogar` grava em `logs/<sistema>.log`, com a saída do `xinit`:
```bash
resumo_x() {
  local t; t=$(curl -s -m 20 "$W/fs/baixar?p=$(enc "Registros/$1.log")")
  if echo "$t" | grep -qE "error while loading shared libraries|cannot open shared object"; then echo "biblioteca faltando: $(echo "$t" | grep -m1 -oE '[^ ]+\.so[^ :]*')"
  elif echo "$t" | grep -q "X.Org X Server"; then echo "X abriu, sem biblioteca faltando"
  else echo "X nao abriu: $(echo "$t" | tail -2 | tr '\n' ' ' | cut -c1-120)"; fi; }
```

- [ ] **Step 3: Bateria de 32 bits**

Run: `bash tests/testar-32.sh`. Expected: grava `teste/aprovado-32` com o BUILD_ID novo. As telas `carrossel`, `jogando`, `voltou` e `info` passam na conferência de cores. A tela `info` mostra as Informações, e não a opção vizinha.

- [ ] **Step 4: Bateria de 64 bits (passa)**

Run (só depois do Step 3 terminar): `bash tests/testar.sh`. Expected:
- `APROVADO`;
- em Telas, 0 com problema (`p_motor`, `p_comojogar`, `p_info` e `x_padrao_confirma` iguais às referências de hoje);
- as duas linhas novas de "X abriu" entre as verificações ok.

Olhar `teste/emu_ps3.ppm` e `teste/emu_xbox.ppm`. Elas mostram o que o emulador fez com os arquivos falsos: a tela ou a mensagem dele, ou a volta ao menu com "Esse jogo não abriu" se ele fechou sozinho. O que aprova é a linha do registro, não a foto.

Se uma linha vier com "biblioteca faltando", acrescentar ao `Config.in` do emulador o `select` do pacote que dá aquele `.so` e voltar à Tarefa 2, Step 5.

- [ ] **Step 5: Commit**

```bash
git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit \
  -m "test: confere o X do Xbox e do PS3 sem o modo desktop" \
  -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- tests/testar.sh tests/conferir.py
```

### Tarefa 4: Documentação

**Files:**
- Modify: `CHANGELOG.md`, `README.md`, `site/index.html`, `docs/COMPOSICAO.md`, `docs/DETALHES.md`, `docs/ROTEIRO.md`

**Interfaces:**
- Consumes: os tamanhos do .iso medidos na Tarefa 2, Step 6.

- [ ] **Step 1: Busca que acha o texto velho (falha esperada)**

```bash
grep -rniIE "modo desktop|desktop mode|tos-desktop|tos-navegador|fluxbox|pcmanfm|gnumeric|l3afpad|mupdf|netsurf|minibrowser|webkitgtk" \
  README.md site docs external tests | grep -v "^docs/superpowers/"
```
Expected: acha o README (linhas 47 e 98), o site, `docs/COMPOSICAO.md` e `docs/DETALHES.md` (linhas 94 e 96).

- [ ] **Step 2: Escrever**

- **CHANGELOG, em `## [Unreleased]`:** uma seção `### Removido` dizendo que o modo desktop saiu (navegador, gerenciador de arquivos, editor, planilha, leitor de PDF e imagens, player). Ela também diz:
  - que o .iso ficou X MB menor no 64 bits e Y MB no 32 bits (números do Step 6 da Tarefa 2);
  - que os arquivos da pasta `system/desktop` continuam na SCRAP-DADOS;
  - que tudo o que o menu faz continua (arquivos, página do celular, pasta na rede, downloads).
- **README:** tirar o item "Modo desktop" da lista (linha 47). No diagrama (linha 98), deixar só "xemu e RPCS3 (AppImages oficiais)".
- **Site:** tirar as menções ao desktop, nas duas línguas.
- **COMPOSICAO.md:** as camadas (linha 6), a tabela de scripts (linha 131), a seção 9 e os tamanhos.
- **DETALHES.md:** o painel Sistema e o parágrafo do modo desktop.
- **ROTEIRO.md:** o item da v0.23 marcado como feito.

- [ ] **Step 3: Repetir o Step 1 (passa)**

Expected: nada fora do `CHANGELOG.md` (que fica fora da busca de propósito, porque guarda o histórico) e dos documentos em `docs/superpowers/`.

- [ ] **Step 4: Commit**

```bash
git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit \
  -m "docs: tira o modo desktop do README, do site e da documentação" \
  -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" \
  -- CHANGELOG.md README.md site/index.html docs/COMPOSICAO.md docs/DETALHES.md docs/ROTEIRO.md
```
