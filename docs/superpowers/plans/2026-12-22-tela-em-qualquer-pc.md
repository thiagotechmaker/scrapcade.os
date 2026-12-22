# Tela em qualquer PC (v0.24.3-beta): plano de construção

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O menu aparece nas 7 placas de vídeo virtuais, no modo normal e no de compatibilidade, nas versões de 64 e de 32 bits. A v0.24.3-beta sai com isso, ainda no núcleo 6.12.47 e sem nada para baixar.

**Architecture:**
- **Com driver.** Um remendo no SDL declara ao driver o quadro do menu como XRGB8888 (sem transparência) antes de tentar o ARGB8888 de hoje. A superfície do EGL continua ARGB8888.
- **Sem driver.** O `SYSFB_SIMPLEFB` transforma a tela que a BIOS ou o UEFI montou na tela simples do núcleo (`simpledrm`). Os drivers de vídeo das máquinas virtuais viram módulos, e entra o da VMware.
- **Driver que falha, compatibilidade e VirtualBox.** O `/usr/bin/tos-tela` roda em dois momentos:
  - antes do `S10udevd` (pelo `S09tela`), decide quais drivers de vídeo ficam de lado, com um arquivo em `/run/modprobe.d`;
  - depois (pelo `S11tela`), confere se sobrou tela. Se o driver derrubou a tela simples e falhou, anota a placa na SCRAP-DADOS e reinicia uma vez.

  O resultado fica em `/run/tos-tela`, que o `diagnostico.txt` e o `tos-suspender` leem.
- **Testes.**
  - `tests/telas.py` liga cada placa virtual no QEMU e confere o menu, o jogo, a volta, a tela em uso e os reinícios.
  - `tests/teste-tela.sh` testa o `tos-tela` numa raiz falsa, sem QEMU, também no CI.

**Tech Stack:** POSIX sh (BusyBox ash no sistema; dash no teste e no CI), C (remendo do SDL 2.32.10), Linux 6.12.47 (Kconfig), Buildroot 2026.02.3, Python 3 com PIL (`/usr/bin/python3`), QEMU 8.2.2 com SeaBIOS e OVMF, QMP e HMP por sockets unix.

**Spec:** `docs/superpowers/specs/2026-12-19-drivers-pc-design.md`. Este plano cobre a decisão 1, a "Ordem" e a parte da tela dos testes. O resto do desenho fica para o plano da v0.25: núcleo 6.18, drivers, firmwares, 3D, som, controles e otimizações.

O plano parte do `dev` em `21965f7` (v0.24.2-beta mais os dois desenhos).

## Global Constraints

**Repositório e compilação**
- **Commit.** Repositório `~/t-os` no WSL, ramo `dev`, sem push. Commit por caminho: `git -c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com commit -m "<tipo>(<área>): <assunto>" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>" -- <caminhos>`. Tipos: `feat`, `fix`, `build`, `test`, `docs` e `chore`.
- **Editar.** Arquivo do WSL não se edita pelo Windows. O script fica no scratchpad, sem `\r`, e roda no WSL.
  - Arquivo executável novo sai de Python no WSL, com `os.chmod(caminho, 0o755)`.
  - `git ls-files -s <caminho>` começa com `100755`, e `git diff --summary` não mostra mudança de modo.
- Antes de qualquer `make`: `export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin`.
- **Compilar.** Em segundo plano: `ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh` e `bash build-i686.sh $ID`. Passou se o `output/<arq>/build.log` termina com `EXIT=0`.
  - A de 32 bits guarda pastas por pacote (`BR2_PER_PACKAGE_DIRECTORIES=y`). Pacote mudado recompila junto com todos os que dependem dele (`<pacote>-show-recursive-rdepends`). Senão, a cópia velha guardada num deles volta para a imagem.
- **Downloads.** Nada a baixar. O código do SDL e do núcleo já está em `output/`, e o QEMU, o OVMF e o PIL já estão no WSL.

**Testes**
- **Comandos.**
  - Sem QEMU: `sh tests/teste-tela.sh`.
  - Com QEMU: `/usr/bin/python3 tests/telas.py <x86_64|i686> [casos]`.
  - Baterias: `bash tests/testar-32.sh` e depois `bash tests/testar.sh`.
- **Regras.** Nunca o `testar-rapido.sh`. Nunca duas QEMUs ao mesmo tempo, nem QEMU durante uma compilação.
- **Disco para testar entre as tarefas** (a bateria fica para a Tarefa 7). Parte do disco da última bateria, com o sistema e o menu de partida da compilação nova:
  ```bash
  export PATH=$PWD/output/x86_64/host/bin:$PATH        # o mtools, como no testar.sh
  cp --sparse=always teste/t-sc.img teste/t-telas.img
  for f in tos.squashfs bzImage initrd.gz; do mcopy -o -i teste/t-telas.img@@1048576 output/x86_64/images/atualizacao/$f ::boot/$f; done
  mcopy -o -i teste/t-telas.img@@1048576 output/x86_64/images/tos-syslinux/syslinux.cfg ::syslinux/syslinux.cfg
  DISCO=teste/t-telas.img /usr/bin/python3 tests/telas.py x86_64 <casos>
  ```

**Tela**
- **Nenhuma tela nova.** O único efeito novo à vista é o "CARREGANDO..." logo que o driver de vídeo assume a tela. Hoje fica preto até o `S99scrapcade`.
- **Anotação do driver que falhou.** Fica em `/userdata/system/configs/tela-simples.txt`, uma linha por caso: `<BUILD_ID> <placas>`.
  - `<placas>`: os `fabricante:modelo` dos aparelhos PCI de classe `0x03`, sem `0x`, em ordem e separados por vírgula; sem nenhum, `sem-pci`.
  - Linha de outra versão é ignorada e fica no arquivo.
- **Estado da partida.** Fica em `/run/tos-tela`, com as linhas `antes=sim|nao`, `motivo=<m>` e `camada=driver|simples|nenhuma`. `<m>` pode ser:
  - `compatibilidade`;
  - `driver-falhou`;
  - `virtualbox`;
  - `falhou-sem-anotar`;
  - `falhou-de-novo`;
  - vazio.
- **Bloqueio.** O arquivo `/run/modprobe.d/tos-tela.conf` tem uma linha `blacklist <módulo>` por arquivo `*.ko*` de `/lib/modules/*/kernel/drivers/gpu/drm`. O nome vai sem a extensão, com `-` trocado por `_`. No VirtualBox, só `blacklist vmwgfx`.
- **Linha do `diagnostico.txt`,** impressa por `tos-tela descrever`:

  | camada | motivo | linha |
  |---|---|---|
  | driver | qualquer | `== tela: driver da placa de vídeo` |
  | simples | vazio | `== tela: tela simples, sem driver para esta placa` |
  | simples | compatibilidade | `== tela: tela simples, modo de compatibilidade` |
  | simples | driver-falhou | `== tela: tela simples, o driver da placa falhou e o PC reiniciou sem ele` |
  | simples | virtualbox | `== tela: tela simples, VirtualBox (o driver da VMware fica de lado)` |
  | nenhuma | falhou-sem-anotar | `== tela: nenhuma, o driver da placa falhou e não deu para anotar na SCRAP-DADOS` |
  | nenhuma | falhou-de-novo | `== tela: nenhuma, o driver da placa falhou mesmo depois de reiniciar sem ele` |
  | nenhuma | outro | `== tela: nenhuma, o PC não montou tela gráfica e a placa não tem driver` |

- **ARM.** O `tos-tela` não depende do x86, para a versão ARM aproveitar: sem aparelho PCI de vídeo, ele só não anota placa.

## Review Focus

1. **PC que liga com o monitor desligado ou desconectado.**
   - Esperado: o driver de verdade carrega, nada é anotado e o PC não reinicia; o 3D continua.
   - Teste: `sem_monitor` (Tarefa 4).
2. **Driver lento, que registra a placa depois do `udevadm settle`.**
   - Esperado: o PC não reinicia.
   - Teste: `driver_lento` (Tarefa 4).
3. **PC Intel no modo de compatibilidade, ou depois de um driver que falhou.**
   - Esperado: com som. O som da Intel espera o driver de vídeo, e o `gpu_bind=0` o solta.
   - Testes: `compatibilidade` e `som_intel` (Tarefa 4). Sem teste num PC Intel de verdade.
4. **Sem SCRAP-DADOS (dados só na memória), ou anotação que não ficou gravada.**
   - Esperado: o PC nunca reinicia sem parar; fica como hoje, e o modo de compatibilidade continua sendo a saída.
   - Testes: `dados_na_memoria` e `nunca_duas_vezes` (Tarefa 4).
5. **Suspender na tela simples.**
   - Esperado: a imagem volta ao acordar, com a suspensão leve.
   - Teste: `simples` (Tarefa 4). O QEMU não perde a imagem na suspensão funda, então o efeito em si fica sem teste.

## Pontos que esperam o usuário

- Este plano, com as frases do site e dos documentos (Tarefa 6) e o "CARREGANDO..." mais cedo.
- Depois das duas baterias, o ok para publicar a v0.24.3-beta.

## Fora deste plano (vai para o plano da v0.25)

- **Núcleo e drivers.** Núcleo 6.18, a lista de drivers, os firmwares (inclusive os da NVIDIA) e o `tests/cobertura.py`.
- **3D.** RADV, NVK e Zink; glamor e DRI3 no X; o `tos-video`.
- **Resto do sistema.** Som SOF, controles e as otimizações.
- **Testes do núcleo novo.** Núcleo quebrado que volta sozinho e pen drive de 1 GB.
- **Site.** O bloco do site com o que foi testado; bloco novo precisa da aprovação do usuário.
- **Drivers de vídeo de outras máquinas virtuais** (VirtualBox, Hyper-V, Cirrus). Aqui elas ficam na tela simples.

---

### Task 1: O teste das telas, que falha na v0.24.2

**Files:**
- Create: `tests/telas.py`
- Modify: `tests/testar.sh`, `tests/testar-32.sh`, `tests/conferir.py`

**Interfaces:**
- Produces:
  - Comando: `/usr/bin/python3 tests/telas.py <x86_64|i686> [caso ...]`. O disco vem da variável `DISCO` (padrão `teste/t-sc.img` ou `teste/t32-sc.img`) e roda sempre com `snapshot=on`.
  - Saída: uma linha por caso, `tela <caso>: <campo> <valor>, ... -> ok` ou `-> FALHA (<campos>)`, e no fim `telas: <ok> de <total>`. Sai com 0 só se todos passam.
  - Fotos: `teste/telas/<caso>_<passo>.png` (a pasta é limpa no começo) e a folha `teste/telas.png`. Ficam fora de `teste/z_*.ppm`, para o `conferir.py` não compará-las com as referências.
- Consumes: a tabela do `== tela:` (Global Constraints). Ela só aparece no sistema na Tarefa 4.

- [ ] **Step 1: Guardar o disco da v0.24.2, antes de qualquer compilação**

```bash
cat output/x86_64/images/atualizacao/BUILD_ID        # 202612170633, a publicada
cp --sparse=always output/x86_64/images/disk.img teste/anterior.img
```
A Tarefa 7 atualiza a partir dele.

- [ ] **Step 2: Escrever `tests/telas.py`**

A base são as provas de 19/12: QEMU com HMP por socket unix, fotos por `screendump` e registros pela página do celular (`/fs/baixar?p=Registros/<arquivo>`).

**Máquina**
- 64 bits: `qemu-system-x86_64 -accel kvm -accel tcg -m 2048 -smp 4 -cpu max`, página em `127.0.0.1:18080`.
- 32 bits: `qemu-system-i386 -accel kvm -accel tcg -cpu n270 -m 1024 -smp 2`, página em `127.0.0.1:18081`.
- Sempre:
  - `-display none`;
  - `-monitor unix:<hmp>,server,nowait` e `-qmp unix:<qmp>,server,nowait`;
  - `-nic user,model=e1000,hostfwd=tcp:127.0.0.1:<porta>-:8080`;
  - `-smbios type=1,serial=scrapcade-parado`;
  - o disco como `-drive file=<disco>,format=raw,if=none,id=d0,snapshot=on -device virtio-blk-pci,drive=d0,bootindex=0`. Sem o `bootindex`, o OVMF às vezes cai no shell.
- UEFI: `-bios /usr/share/ovmf/OVMF.fd`.
- Placas:
  - `std`, `qxl`, `virtio`, `vmware` e `cirrus`: `-vga <placa>`;
  - `ramfb`: `-vga none -device ramfb`;
  - `virtio3d`: `-vga none -device virtio-vga-gl -display sdl,gl=on`, com `SDL_VIDEODRIVER=offscreen` no ambiente do QEMU. Não dá para fotografar.
- VirtualBox: `-vga vmware`, e `-smbios "type=1,manufacturer=innotek GmbH,product=VirtualBox,serial=scrapcade-parado"` no lugar do outro `-smbios`.
- Não começa se já houver QEMU (`pgrep -f '^qemu-system'`).
- Cada caso fecha a QEMU com `quit` e tem um tempo máximo: a espera da página mais 5 min.

**Campos de cada caso**

A página do celular é servida pelo próprio menu (porta 8080, `external/package/scrapcade/src/envio.h`). Ela responder quer dizer que o menu está rodando, não que ele desenhou.

`claro` é a fração dos pixels da foto, reduzida a 160x100, com algum canal acima de 30. Ela fica entre 89 e 100% no menu e entre 3 e 6% no "CARREGANDO...".

- **`menu`.** A página responde (GET `/` com 200) em até 150 s, ou 300 s com reinício esperado; no 32 bits, o dobro. 6 s depois, a foto tem `claro > 0.5`.
  - **No `virtio3d`,** que não dá para fotografar, vale o registro. O `scrapcade.log` guarda as partidas anteriores, por isso o teste o lê duas vezes: 10 s depois de a página responder e mais 10 s depois.
  - Passa se o arquivo tem uma linha com `desenho` e nenhuma linha nova com `pageflip` (sem diferença de maiúsculas) entre as duas leituras. Na v0.24.2 esse erro aparece a cada quadro.
- **`jogo`, só nos UEFI do modo normal.** Três `ret` levam do menu aos consoles, dos consoles à lista e da lista ao primeiro jogo, como nas provas de 19/12. Depois de cada um dos dois primeiros, espera a tela mudar mais de 2%, até 8 s.
  - Passa se a primeira linha do `retroarch.log` mudou e a foto 20 s depois difere mais de 5% da foto da lista. A diferença é a média, em %, das fotos reduzidas a 160x100 em cinza, como no `tests/conferir.py`.
  - No `virtio3d`, só o registro.
- **`volta`.** Segura Esc (`sendkey esc 1000`). A página responde de novo em até 90 s, e a foto 4 s depois tem `claro > 0.5`. No `virtio3d`, a página e as duas leituras do `scrapcade.log`, como no `menu`.
- **`camada`.** O `diagnostico.txt` tem a linha `== tela:` com o texto esperado. Espera até 30 s por ela.
  - O disco de teste já traz um `diagnostico.txt` de outra partida.
  - A partir da Tarefa 4, o `S11tela` o reescreve antes de o menu abrir, e a página só mostra o desta partida.
- **`reinicios`.** Conta os eventos `RESET` do QMP que vêm depois dos primeiros 10 s, porque antes disso só o firmware reinicia. Um `RESET` a menos de 10 s do anterior conta junto com ele.
- **`eco`, só no `bios-std`.**
  - Espera o menu do SYSLINUX sumir. Daí até a página responder, aperta `down` a cada 0,5 s e tira uma foto a cada 2 s.
  - Só valem as fotos com cara de "CARREGANDO...", com `claro` entre 0,01 e 0,15.
  - Dá `sim` se alguma delas tem, no canto de cima à esquerda (160x40 da foto inteira), mais de 20 pixels com algum canal acima de 100.
  - Sem nenhuma foto que valha, o campo fica `?` e o caso falha.

**Menu de partida.** Só nos casos `compat-*` e `texto-*`.
- A detecção é a do `espera_menu` (`tests/testar.sh`, linhas 28 a 46), escrita em Python.
- Depois: `up up`, mais `down` (compatibilidade) ou `down down` (mensagens), e `ret`.
- A ordem das entradas é a mesma no SYSLINUX e no GRUB. A entrada do Windows, no GRUB, só aparece quando há Windows no PC.
- Nenhuma tecla antes de o menu aparecer: a SeaBIOS perde o teclado.

**Casos.** A camada vai pela palavra da tabela das Global Constraints. Onde não diz outra coisa, `reinicios 0`.

| Caso | Firmware e entrada | Campos | camada |
|---|---|---|---|
| `uefi-std`, `uefi-qxl`, `uefi-virtio` | UEFI, normal | menu, jogo, volta | driver |
| `uefi-vmware` | UEFI, normal | menu, jogo, volta; `reinicios 1` | driver-falhou |
| `uefi-cirrus`, `uefi-ramfb` | UEFI, normal | menu, jogo, volta | simples, sem driver |
| `uefi-virtio3d` | UEFI, normal | menu, jogo, volta, pelo registro | driver |
| `bios-std` | BIOS, normal | menu; `eco nao` | driver |
| `bios-qxl`, `bios-virtio` | BIOS, normal | menu | driver |
| `bios-vmware` | BIOS, normal | menu; `reinicios 1` | driver-falhou |
| `bios-cirrus` | BIOS, normal | menu | simples, sem driver |
| `compat-bios-std`, `compat-bios-qxl`, `compat-bios-virtio`, `compat-bios-vmware`, `compat-bios-cirrus` | BIOS, compatibilidade | menu | compatibilidade |
| `compat-uefi-std`, `compat-uefi-virtio`, `compat-uefi-ramfb` | UEFI, compatibilidade | menu | compatibilidade |
| `compat-uefi-virtio3d` | UEFI, compatibilidade | menu, pelo registro | compatibilidade |
| `virtualbox` | BIOS, normal, VirtualBox | menu | virtualbox |
| `texto-cirrus` | BIOS, mensagens | menu | simples, sem driver |

São 23 casos no 64 bits: as 7 placas no UEFI com menu, jogo e volta, e as 7 também no modo de compatibilidade. No 32 bits são 4: `bios-virtio`, `bios-vmware`, `bios-cirrus` e `compat-bios-virtio`, com as mesmas regras.

A `ramfb` e a virtio com 3D só entram no UEFI. *(Minha decisão: a `ramfb` imita o PC sem driver, que o UEFI já cobre. Na virtio com 3D, a BIOS não muda nada para o menu, que é o mesmo da `bios-virtio`.)*

**Placa sem tela no firmware.** Se uma placa virtual não montar tela no firmware, ela fica sem tela simples. Aí o modo de compatibilidade continua como hoje (`antes=nao`), e a camada esperada desse caso passa a ser `driver`. Essa troca vai para o ledger como decisão.

- [ ] **Step 3: Rodar na v0.24.2 e ver falhar**

Run:
```bash
/usr/bin/python3 tests/telas.py x86_64 > teste/telas-v0242.txt; echo saiu=$?; tail -1 teste/telas-v0242.txt
/usr/bin/python3 tests/telas.py i686 > teste/telas-v0242-32.txt; echo saiu=$?; tail -1 teste/telas-v0242-32.txt
```
Expected:
- **Resultado.** `saiu=1` nas duas rodadas, e todos os casos com `FALHA`, porque nenhum `diagnostico.txt` tem a linha `== tela:`.
- **Os outros campos repetem a medição de 19/12:**
  - `menu sim` em `uefi-std`, `uefi-qxl`, `bios-std`, `bios-qxl` e `compat-bios-std`;
  - `menu nao` em `uefi-virtio`, `uefi-vmware`, `uefi-cirrus`, `uefi-ramfb`, `bios-virtio`, `bios-vmware`, `bios-cirrus`, `compat-bios-virtio`, `compat-bios-vmware`, `virtualbox` e `texto-cirrus`;
  - linhas novas de `pageflip` no `uefi-virtio3d`;
  - `eco sim` no `bios-std`;
  - no 32 bits, `menu nao` nos quatro casos.
- **No ledger.** Anote os campos dos casos que ainda não tinham sido medidos: `compat-bios-qxl`, `compat-bios-cirrus` e os quatro `compat-uefi`.
- **Caso sem menu de partida.** Se o firmware não mostra tela naquela placa, o caso sai da tabela. O motivo vai num comentário em `telas.py` e no ledger, porque o desenho pede "onde a placa virtual permitir".

- [ ] **Step 4: Ligar o teste às baterias**

- `tests/testar.sh`, depois do bloco do processador (linha 250) e antes de `log "fim: ..."`:
  ```bash
  # ---------------------------------------------------------------- telas: as placas de video virtuais (tests/telas.py)
  /usr/bin/python3 "$TOS/tests/telas.py" x86_64 2>&1 | tee -a $R >&2
  ```
- `tests/conferir.py`, no `ESPERADO`: `(r"telas: (\d+) de \1\b", "o menu em todas as placas de video virtuais")`.
- `tests/testar-32.sh`, depois das conferências do disco (linha 70):
  ```bash
  /usr/bin/python3 "$TOS/tests/telas.py" i686 2>&1 | tee -a $R >&2
  grep -qE 'telas: ([0-9]+) de \1\b' $R || { log "FALHA: telas"; falhas=$((falhas+1)); }
  ```

- [ ] **Step 5: Conferir sem QEMU**

Run: `bash -n tests/testar.sh && bash -n tests/testar-32.sh && /usr/bin/python3 -c 'import ast,sys; [ast.parse(open(f).read()) for f in sys.argv[1:]]' tests/telas.py tests/conferir.py && echo ok`
Expected: `ok`.

- [ ] **Step 6: Commit**

`test(telas): o menu nas placas de vídeo virtuais, que falha na v0.24.2`, com os quatro caminhos.

---

### Task 2: O SDL pede o quadro do menu sem transparência

**Files:**
- Create: `external/board/x86_64/patches/sdl2/0001-kmsdrm-quadro-sem-transparencia.patch`. As duas versões leem a mesma pasta (`BR2_GLOBAL_PATCH_DIR`).

**Interfaces:**
- Produces: uma `libSDL2-2.0.so.0` que cria o quadro (framebuffer) do KMS como XRGB8888 quando o buffer do GBM é ARGB8888. Só se o driver recusar ela volta ao ARGB8888 e, depois, ao `drmModeAddFB` de hoje.

- [ ] **Step 1: O caso que falha**

Já visto no Step 3 da Tarefa 1: `uefi-virtio` com `menu nao`, e linhas de `pageflip` no `uefi-virtio3d`.

- [ ] **Step 2: Remendo**

O remendo é sobre `src/video/kmsdrm/SDL_kmsdrmvideo.c` do SDL 2.32.10, em `output/x86_64/build/sdl2-2.32.10/`, na `KMSDRM_FBFromBO()`:
- **Primeira tentativa.** Se `format == GBM_FORMAT_ARGB8888`, o `KMSDRM_drmModeAddFB2WithModifiers` usa `GBM_FORMAT_XRGB8888`, com os mesmos `handles`, `strides`, `offsets`, `modifiers` e `flags`. Quando dá certo, registra `SDL_LogDebug(SDL_LOG_CATEGORY_VIDEO, "KMSDRM_FBFromBO: ARGB8888 buffer scanned out as XRGB8888")`.
- **Se falhar:** a chamada de hoje com `format`. Se essa também falhar, o `KMSDRM_drmModeAddFB` de hoje.
- **O resto fica igual.** Nada muda em `KMSDRM_CreateSurfaces`: a superfície do GBM e do EGL continua ARGB8888. Assim, programa que pede transparência ao EGL (portas do PortMaster) não fica sem configuração.
- **Comentário no código.** O menu não mostra nada atrás da janela. Drivers como o virtio só põem XRGB8888 na tela principal e aceitam ARGB8888 só no cursor, e a troca de tela falha com -22.
- **Formato.** O remendo sai do `diff -u` entre uma cópia limpa e a editada, no formato do `git format-patch` (`From`, `Subject: [PATCH] kmsdrm: ...`, `Signed-off-by`, caminhos `a/` e `b/`).

- [ ] **Step 3: Compilar a de 64 bits**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 sdl2-dirclean
ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh   # em segundo plano
```
Expected: `EXIT=0`, e `grep -c 'scanned out as XRGB8888' output/x86_64/target/usr/lib/libSDL2-2.0.so.0.*` dá 1 ou mais. A de 32 bits recompila na Tarefa 7.

- [ ] **Step 4: Ver passar**

Com o disco de teste das Global Constraints: `telas.py x86_64 uefi-virtio uefi-virtio3d uefi-std bios-virtio`.
Expected:
- `menu sim` nos quatro.
- Nos UEFI, também `jogo sim` e `volta sim`.
- No `uefi-virtio3d`, nenhuma linha nova de `pageflip` entre as duas leituras.
- Só o campo `camada` falha, até a Tarefa 4.

- [ ] **Step 5: Commit**

`fix(tela): o menu pede ao driver o quadro sem transparência (SDL)`, com o remendo.

---

### Task 3: Núcleo: tela simples e drivers de vídeo em módulo

**Files:**
- Modify: `external/board/x86_64/linux.config` (linhas 64 a 66), `external/board/x86_64/linux-tos.fragment`

**Interfaces:**
- Produces, nas duas versões:
  - `CONFIG_SYSFB_SIMPLEFB=y`: a tela simples aparece como `/sys/class/drm/card*/device/driver`, apontando para `simple-framebuffer`.
  - Os módulos `bochs`, `qxl`, `virtio-gpu` e `vmwgfx` em `/lib/modules/*/kernel/drivers/gpu/drm`.

- [ ] **Step 1: Ver o estado de hoje**

```bash
for o in SYSFB_SIMPLEFB=y DRM_SIMPLEDRM=y DRM_BOCHS=m DRM_QXL=m DRM_VIRTIO_GPU=m DRM_VMWGFX=m; do
  echo "$o $(grep -h "^CONFIG_$o\$" output/x86_64/build/linux-6.12.47/.config output/i686/build/linux-6.12.47/.config | wc -l)"; done
```
Expected: `DRM_SIMPLEDRM=y 2`, e as outras com `0`.

- [ ] **Step 2: Configuração**

- `linux.config`: `CONFIG_DRM_QXL`, `CONFIG_DRM_BOCHS` e `CONFIG_DRM_VIRTIO_GPU` passam de `=y` a `=m`.
- `linux-tos.fragment`:
  - depois de `CONFIG_DRM_NOUVEAU=m`, entra `CONFIG_DRM_VMWGFX=m`;
  - depois de `CONFIG_DRM_SIMPLEDRM=y`, entra `CONFIG_SYSFB_SIMPLEFB=y`;
  - o comentário diz que a tela da BIOS ou do UEFI vira a tela simples, e que todo driver de placa de vídeo é módulo para o `tos-tela` poder deixá-lo de lado.

- [ ] **Step 3: Configurar a de 32 bits e compilar a de 64**

```bash
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 linux-dirclean linux-configure
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/x86_64 linux-dirclean
ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh   # em segundo plano
```
Expected:
- O comando do Step 1 dá `2` nas seis opções.
- `EXIT=0`.
- `find output/x86_64/target/lib/modules \( -name 'bochs.ko*' -o -name 'qxl.ko*' -o -name 'virtio-gpu.ko*' -o -name 'vmwgfx.ko*' \) | wc -l` dá `4`.

- [ ] **Step 4: Ver passar**

Com o disco de teste: `telas.py x86_64 uefi-cirrus uefi-ramfb bios-cirrus uefi-std bios-std uefi-qxl uefi-virtio`.
Expected:
- `menu sim` em todos, e `jogo sim` e `volta sim` nos UEFI.
- O `camada` ainda falha, e o `eco` do `bios-std` também.
- `uefi-vmware` continua com `menu nao`: o driver da VMware agora carrega, derruba a tela simples e falha, como o desenho prevê. O conserto vem na Tarefa 4.

- [ ] **Step 5: Commit**

`fix(tela): tela simples do firmware e drivers de vídeo em módulo (núcleo)`, com os dois caminhos.

---

### Task 4: `tos-tela`: driver que falha, compatibilidade e VirtualBox

**Files:**
- Create (os três primeiros com modo 755):
  - `external/board/common/rootfs-overlay/usr/bin/tos-tela`;
  - `external/board/common/rootfs-overlay/etc/init.d/S09tela`;
  - `external/board/common/rootfs-overlay/etc/init.d/S11tela`;
  - `tests/teste-tela.sh`.
- Modify:
  - `external/package/scrapcade/S99scrapcade`;
  - `external/board/common/rootfs-overlay/etc/init.d/S98diagnostico`;
  - `external/board/common/rootfs-overlay/usr/bin/tos-suspender`.

**Interfaces:**
- Produces:
  - `tos-tela antes`, chamado pelo `S09tela start`: grava `antes` e `motivo` em `/run/tos-tela`, o `/run/modprobe.d/tos-tela.conf` e o `gpu_bind`.
  - `tos-tela depois`, chamado pelo `S11tela start`. Ou anota e reinicia, ou grava a `camada` e põe o "CARREGANDO...".
  - `tos-tela descrever`: imprime a linha `== tela:` da tabela.
  - `tos-tela simples`: sai com 0 só quando `camada=simples`.
  - Todos os caminhos levam o prefixo `TOS_RAIZ` (vazio no sistema).
  - Os comandos vêm pelo `PATH`: `udevadm`, `sync`, `umount`, `mount`, `reboot`, `dmesg`, `sleep` e `tos-carregando`.
- Consumes: a tela simples e os módulos da Tarefa 3.

- [ ] **Step 1: Escrever `tests/teste-tela.sh`**

Roda com `sh tests/teste-tela.sh`, no estilo do `tests/teste-disco-saves.sh`: conta as falhas e termina com `echo "teste-tela: $falhas falhas"; exit $falhas`.

Cada caso monta uma raiz nova num `mktemp -d` e uma pasta de comandos falsos no começo do `PATH`:
- `reboot`, `umount`, `mount` e `tos-carregando` anotam a chamada, com os argumentos, em `$RAIZ/chamadas`;
- `udevadm` e `sync` não fazem nada;
- `dmesg` imprime uma linha;
- `sleep` volta na hora.

Ajudantes:

```sh
raiz        # raiz nova: proc/cmdline vazio; proc/mounts com "/dev/sda2 /userdata exfat rw 0 0"; etc/os-release com
            # BUILD_ID=202612220000; proc/sys/vm/; módulos falsos i915/i915.ko, amd/amdgpu/amdgpu.ko,
            # virtio/virtio-gpu.ko.xz e vmwgfx/vmwgfx.ko em lib/modules/6.12.47/kernel/drivers/gpu/drm
simples     # card0 da tela simples: sys/class/drm/card0/device/driver -> ../../../bus/platform/drivers/simple-framebuffer,
            # dev/dri/card0 e sys/class/drm/card0-Unknown-1/status com "connected"
placa       # placa <nome PCI> <classe> <fabricante> <modelo> [driver] [boot_vga]: sys/bus/pci/devices/<nome>/...
card        # card <n> <driver> <status...>: um cardN de driver de verdade, com dev/dri/cardN e uma saída por status
roda        # roda <antes|depois|descrever|simples>: TOS_RAIZ=$RAIZ sh external/board/common/rootfs-overlay/usr/bin/tos-tela "$@"
confere     # confere <nome> <condição>: se a condição falha, imprime o nome e soma uma falha
```

Nos casos, a placa Intel é `0000:00:02.0`, classe `0x030000`, `8086:46a6`, com `boot_vga` 1.

| Caso | Montagem | O que confere |
|---|---|---|
| `sem_tela_simples` | sem `simples`; cmdline `tos.seguro=1` | `antes=nao`; sem o `.conf` |
| `compatibilidade` | `simples`; cmdline `quiet tos.seguro=1`; `gpu_bind` com `-1` | o `.conf` tem `blacklist i915`, `blacklist amdgpu`, `blacklist virtio_gpu` e `blacklist vmwgfx`; `gpu_bind` com `0`; `motivo=compatibilidade` |
| `anotado` | `simples`; a Intel; anotação `202612220000 8086:46a6` | bloqueia tudo; `motivo=driver-falhou` |
| `anotado_outra_versao` | igual, com `202612170633 8086:46a6` | sem o `.conf`; `motivo=` vazio |
| `virtualbox` | `simples`; `sys/class/dmi/id/product_name` com `VirtualBox` | o `.conf` só com `blacklist vmwgfx`; `gpu_bind` sem mudar; `motivo=virtualbox` |
| `driver_falhou` | `antes` com `simples` e a Intel; depois some o card0 e a Intel fica sem driver; `depois` | anotação `202612220000 8086:46a6`; existe `userdata/system/logs/tela-driver-falhou.log`; `chamadas` com o `umount` de `var/lib/connman`, `var/lib/bluetooth` e `userdata`, e um `reboot -f` |
| `dados_na_memoria` | o `driver_falhou`, com `tmpfs /userdata tmpfs rw 0 0` | sem `reboot`; sem anotação; `camada=nenhuma`; `motivo=falhou-sem-anotar` |
| `nunca_duas_vezes` | o `driver_falhou`, com a anotação já lá | sem `reboot`; `motivo=falhou-de-novo` |
| `notebook_duas_placas` | `antes` com `simples` e a Intel; depois sem card0, a Intel sem driver e `card 1 nouveau disconnected` | `reboot -f` |
| `sem_monitor` | `antes` com `simples` e a Intel; depois `card 1 i915 disconnected`, com a Intel no `i915` | sem `reboot`; `camada=driver` |
| `driver_lento` | o `driver_falhou`, com o `sleep` falso criando `card 1 i915 connected` na primeira chamada | sem `reboot`; `camada=driver` |
| `driver_assumiu` | `antes` com `simples`; depois `card 1 bochs connected` | `camada=driver`; `chamadas` com `tos-carregando 60` |
| `som_intel` | o `compatibilidade`, mais `0000:00:1f.3`, classe `0x040300`, sem driver; `depois` com a tela simples | `sys/bus/pci/drivers_probe` contém `0000:00:1f.3`; `camada=simples` |
| `placas_em_ordem` | o `driver_falhou`, mais `0000:01:00.0`, classe `0x030000`, `1002:67df` | anotação `202612220000 1002:67df,8086:46a6` |
| `descrever` | cada par `camada`/`motivo` da tabela, escrito em `run/tos-tela` | a linha exata da tabela |
| `simples` | `camada=simples` e `camada=driver` | sai com 0 e com 1 |

Dois deles por extenso, para fixar o estilo:

```sh
raiz; simples; echo "quiet tos.seguro=1" > $RAIZ/proc/cmdline
mkdir -p $RAIZ/sys/module/snd_hda_core/parameters; echo -1 > $RAIZ/sys/module/snd_hda_core/parameters/gpu_bind
roda antes
confere compatibilidade_bloqueia "grep -qx 'blacklist virtio_gpu' $RAIZ/run/modprobe.d/tos-tela.conf"
confere compatibilidade_som "grep -qx 0 $RAIZ/sys/module/snd_hda_core/parameters/gpu_bind"
confere compatibilidade_motivo "grep -qx motivo=compatibilidade $RAIZ/run/tos-tela"

raiz; simples; placa 0000:00:02.0 0x030000 0x8086 0x46a6 "" 1
roda antes; rm -rf $RAIZ/sys/class/drm/card0* $RAIZ/dev/dri/card0
roda depois
confere driver_falhou_anota "grep -qx '202612220000 8086:46a6' $RAIZ/userdata/system/configs/tela-simples.txt"
confere driver_falhou_reinicia "grep -qx 'reboot -f' $RAIZ/chamadas"
```

- [ ] **Step 2: Ver falhar**

Run: `sh tests/teste-tela.sh; echo saiu=$?`
Expected: todos os casos falham, porque o `tos-tela` ainda não existe, e `saiu` é diferente de 0.

- [ ] **Step 3: `tos-tela`**

É `#!/bin/sh` POSIX, para rodar no BusyBox ash e no dash do teste, com `R=${TOS_RAIZ:-}`. Tela simples quer dizer: algum `$R/sys/class/drm/card*/device/driver` aponta para um caminho que termina em `/simple-framebuffer`.

**`antes`**
1. **Sem tela simples:** `antes=nao`, `motivo=` e nada bloqueado. É a BIOS sem modo gráfico; fica como hoje.
2. **Com tela simples,** vale o primeiro destes:
   - `tos.seguro=1` em `$R/proc/cmdline`: `compatibilidade`, bloqueia tudo;
   - a linha `<BUILD_ID> <placas>` em `tela-simples.txt`: `driver-falhou`, bloqueia tudo;
   - `product_name` igual a `VirtualBox`: `virtualbox`, bloqueia só o `vmwgfx`;
   - nenhum deles: `motivo=` e nada bloqueado.
3. **Bloquear tudo** também escreve `0` em `$R/sys/module/snd_hda_core/parameters/gpu_bind`, se o arquivo existir. Sem isso, o som da Intel espera para sempre o driver de vídeo que não carrega.

**`depois`**
1. **Esperar a placa.** Lê `/run/tos-tela`; sem ele, vale `antes=nao`. Com `antes=sim` e sem `/dev/dri/card*`, roda `udevadm settle --timeout=60` e dá até 10 voltas de `sleep 1` esperando uma.
2. **Saber se o driver falhou.** Falhou quando há `antes=sim`, `motivo` vazio ou `virtualbox`, e um destes:
   - não sobrou nenhuma `$R/dev/dri/card*`;
   - a placa da partida (`boot_vga` 1) ficou sem driver e nenhum `$R/sys/class/drm/card*-*/status` diz `connected`. É o notebook de duas placas.

   Não conta um card que sobrou sem monitor quando a placa da partida está com o driver: é o PC ligado com o monitor desligado. *(Minha decisão: o desenho pede "não sobrou nenhuma `/dev/dri/card*`". A segunda condição cobre o notebook em que a Intel falha e a NVIDIA fica, sem pegar o PC ligado com o monitor desligado.)*
3. **Se o driver falhou,** vale o primeiro destes:
   - a linha já está anotada: `camada=nenhuma`, `motivo=falhou-de-novo`, sem reiniciar;
   - `/userdata` está em `tmpfs` no `$R/proc/mounts`: `falhou-sem-anotar`, sem reiniciar;
   - nenhum dos dois: anota a placa e reinicia.

   Anotar e reiniciar:
   1. Acrescenta a linha (cria `configs/` se faltar), roda `sync`, faz `echo 3 > $R/proc/sys/vm/drop_caches` e relê o arquivo com `grep -qxF`.
   2. Se a linha não está lá: `falhou-sem-anotar`, sem reiniciar.
   3. Se está: grava `dmesg | tail -n 150` em `logs/tela-driver-falhou.log` e roda `sync`. Depois faz o `umount` de `/var/lib/connman`, `/var/lib/bluetooth` e `/userdata`, chama `reboot -f` e sai com `exit 0`.
   4. Se o `umount` da `/userdata` falhar, roda `mount -o remount,ro` nela antes do `reboot -f`, para a SCRAP-DADOS não ficar marcada como mal desligada.
4. **Sem falha,** a `camada` é:
   - `simples`, se ainda há tela simples;
   - `driver`, se há card;
   - `nenhuma`, nos outros casos.

   Com `driver`, chama `tos-carregando 60`, que volta na hora e anima sozinho.
5. **Som.** Com `motivo` `compatibilidade` ou `driver-falhou`, escreve em `$R/sys/bus/pci/drivers_probe` o nome de cada aparelho PCI de classe `0x0403*` que está sem `driver`.
6. **Estado.** Reescreve `/run/tos-tela` com as três linhas.

**Os outros**
- `descrever` e `simples` seguem a tabela e a `camada`.
- Placas: os `fabricante:modelo` dos aparelhos de classe `0x03*`, sem `0x`, com `sort` e juntos por vírgula (`paste -sd,`).

- [ ] **Step 4: Ver passar**

Run: `sh tests/teste-tela.sh`
Expected: `teste-tela: 0 falhas`.

- [ ] **Step 5: Os serviços e quem lê a camada**

- **`S09tela`:** `[ "$1" = start ] && /usr/bin/tos-tela antes; exit 0`. O comentário diz por que vem antes do `S10udevd`: o `udevd` lê o `/run/modprobe.d` quando começa.
- **`S11tela`:** o mesmo, com `depois`, e roda depois do `S11modules`.
  - Em seguida, se existe `/userdata/system/logs`, grava a linha do `tos-tela descrever` como o começo do `diagnostico.txt` desta partida. O `S98diagnostico` completa o arquivo 15 s depois.
  - Por quê: a página do celular abre junto com o menu. Sem isso, nesses 15 s ela mostraria o diagnóstico de uma partida anterior, e o teste das telas poderia ler a camada errada.
- **`S99scrapcade`, no `start`:** chama `tos-carregando 30` só se o do `S11tela` já parou: `kill -0 "$(cat /tmp/tos-carregando.pid 2>/dev/null)" 2>/dev/null || /usr/bin/tos-carregando 30`.
- **`S98diagnostico`:** `/usr/bin/tos-tela descrever` logo antes da seção `== placas`, dentro do bloco que vai para o arquivo.
- **`tos-suspender`:** ganha uma primeira condição, `if /usr/bin/tos-tela simples; then echo freeze > /sys/power/state`. O comentário explica: sem driver, ninguém refaz a imagem depois da suspensão funda, e a leve mantém a tela. *(Minha decisão: hoje o modo de compatibilidade ainda tem o driver; com a tela simples, a suspensão funda acordaria com a tela preta.)*

- [ ] **Step 6: Compilar e ver passar no QEMU**

Roda `build-x86_64.sh`, sem `dirclean`, porque só o sistema muda. Depois, o disco de teste e `telas.py x86_64` com todos os casos.
Expected:
- `telas: 21 de 23`. Faltam o `texto-cirrus` e o `bios-std` (o eco), que são da Tarefa 5.
- `uefi-vmware` e `bios-vmware` com `reinicios 1` e a camada `driver-falhou`.
- `virtualbox` com `reinicios 0`.
- Os `compat-*` com a camada `compatibilidade`.

- [ ] **Step 7: Commit**

`fix(tela): driver de vídeo que falha, modo de compatibilidade e VirtualBox (tos-tela)`, com os sete caminhos.

---

### Task 5: Mensagens com tela gráfica, eco do teclado e testes no CI

**Files:**
- Modify:
  - `external/board/x86_64/boot-menu.cfg`;
  - `external/board/common/rootfs-overlay/usr/bin/tos-rcs`;
  - `external/board/x86_64/initramfs/init`;
  - `.github/workflows/verificar.yml`.

- [ ] **Step 1: Os casos que falham**

Já vistos: `texto-cirrus` com `menu nao`, e `bios-std` com `eco sim`.

- [ ] **Step 2: Consertos**

- **`boot-menu.cfg`, no `LABEL texto`:** `APPEND console=tty1 loglevel=7 vga=0x314`, com o `vga=` no fim, como nas outras entradas. Sem modo gráfico não há tela simples. O GRUB já pede modo gráfico em todas as entradas. Quem só atualiza continua com o menu de partida antigo, como o desenho registra.
- **`tos-rcs`:** depois da linha do cursor, `stty -echo < /dev/tty1 2>/dev/null`. O comentário diz que a tecla apertada na partida não sai mais escrita no canto da tela. O init do BusyBox liga o eco de novo a cada etapa, por isso a linha vale no `start` e no `stop`.
- **`initramfs/init`:**
  - a mesma linha dentro do bloco da logo animada (linha 63);
  - `stty echo < /dev/tty1 2>/dev/null` antes do `exec sh` da linha 108, para o terminal de socorro mostrar o que se digita.
- **`verificar.yml`:** um passo novo, depois do "Sintaxe dos scripts":
  ```yaml
        - name: Testes sem maquina virtual
          run: |
            sh tests/teste-disco-saves.sh
            sh tests/teste-tela.sh
  ```

- [ ] **Step 3: Conferir sem QEMU**

Run:
```bash
sh -n external/board/common/rootfs-overlay/usr/bin/tos-rcs && sh -n external/board/x86_64/initramfs/init && echo sintaxe ok
sh tests/teste-disco-saves.sh; sh tests/teste-tela.sh
/usr/bin/python3 -c 'import sys, yaml; yaml.safe_load(open(sys.argv[1])); print("yaml ok")' .github/workflows/verificar.yml
```
Expected:
- `sintaxe ok`, `teste-disco-saves: 0 falhas`, `teste-tela: 0 falhas` e `yaml ok`.
- O CI roda os dois testes no próximo push, que é o da publicação.

- [ ] **Step 4: Compilar e ver passar**

Roda `build-x86_64.sh`, depois o disco de teste e `telas.py x86_64 texto-cirrus bios-std`.
Expected: os dois com `-> ok`.

- [ ] **Step 5: Commit**

`fix(tela): mensagens com tela gráfica, tecla sem eco na partida e testes no CI`, com os quatro caminhos.

---

### Task 6: Documentos e site

**Files:**
- Modify: `README.md`, `docs/COMPOSICAO.md`, `docs/DETALHES.md`, `site/index.html`, `docs/ROTEIRO.md`, `CHANGELOG.md`

As frases abaixo são o texto final. O site muda só nas duas células que já existem.

- [ ] **Step 1: README**

- **Linha 58, coluna Situação:** "testado a cada versão (`tests/testar.sh`), em 7 placas de vídeo virtuais".
- **Linha 59, coluna Situação:** "testado a cada versão (`tests/testar-32.sh`), em 4 placas de vídeo virtuais".
- **Depois da tabela,** uma frase nova: "Sem driver de vídeo, ou com um driver que falha, o menu usa a tela que o próprio PC montou, desenhada pelo processador. Ainda sem teste: NVIDIA, notebooks, VirtualBox e VMware de verdade."
- **Linha 63:** "**Vídeo:** Intel (i915, crocus, iris), AMD (amdgpu, radeon, radeonsi, r300, r600), NVIDIA (nouveau: 3D até a GTX 750; da GTX 900 em diante, só a imagem, até a v0.25), máquinas virtuais (QEMU, QXL, virtio e VMware), Vulkan (ANV, lavapipe), desenho pela CPU (llvmpipe) e a tela simples do PC, quando não há driver."

- [ ] **Step 2: COMPOSICAO e DETALHES**

- **COMPOSICAO, linha 48:** "**Modo de compatibilidade** (`tos.seguro=1`: deixa o driver da placa de vídeo de lado e usa a tela que o próprio PC montou, desenhada pelo processador)."
- **COMPOSICAO, linha 68 (Drivers embutidos):** acrescenta "tela simples (`simpledrm`, a tela que a BIOS ou o UEFI montou)".
- **COMPOSICAO, linha 69 (Drivers em módulo):** "Vídeo: i915 (Intel), amdgpu e radeon (AMD), nouveau (NVIDIA; 3D até a GTX 750) e os das máquinas virtuais (bochs, QXL, virtio e VMware)".
- **COMPOSICAO, tabela de `/etc/init.d`:**

  | Script | Função |
  |---|---|
  | `S09tela` | Antes dos drivers: no modo de compatibilidade, depois de um driver de vídeo que falhou e no VirtualBox, deixa o driver da placa de vídeo de lado |
  | `S11tela` | Depois dos drivers: se a tela sumiu, anota a placa na SCRAP-DADOS e reinicia uma vez sem o driver; com o driver, mostra o "CARREGANDO..." |

- **COMPOSICAO, linha 122 (`S98diagnostico`):** "Gera `Registros/diagnostico.txt` com a tela em uso, placas, drivers, rede e controles".
- **COMPOSICAO, tabela de `/usr/bin`:** uma linha `tos-tela`, no formato das outras: "Decide a tela da partida (driver, tela simples ou modo de compatibilidade) para o `S09tela`, o `S11tela`, o diagnóstico e o suspender".
- **COMPOSICAO, linha 143 (Mesa):** "nouveau (NVIDIA)" vira "nouveau (NVIDIA, com 3D até a GTX 750)".
- **DETALHES, linha 92:** a linha começa pelos controladores USB, que ficam. Só muda a frase "As placas de vídeo (Intel, AMD, NVIDIA pelo Nouveau) são módulos: só a da máquina é carregada.", que vira: "As placas de vídeo (Intel, AMD, NVIDIA pelo Nouveau e as das máquinas virtuais) são módulos: só a da máquina é carregada. Se a placa não tem driver, ou se o driver falha, o menu usa a tela que o próprio PC montou; com o driver que falha, o PC reinicia sozinho uma vez. Na NVIDIA, o 3D vai até a GTX 750; da GTX 900 em diante, só a imagem, até a v0.25."
- **DETALHES, linha 125:** "Drivers de vídeo abertos (Intel, AMD e NVIDIA/Nouveau, com 3D até a GTX 750) e o `llvmpipe` para PC sem placa de vídeo."

- [ ] **Step 3: Site (`site/index.html`)**

- **Linha 128 (PlayStation 2, GameCube, Wii):**
  - pt: "Core i5 recente e vídeo Intel ou AMD recente (na NVIDIA, por enquanto só até a GTX 750)";
  - en: "Recent Core i5 and recent Intel or AMD graphics (NVIDIA only up to the GTX 750 for now)".
- **Linha 130 (PlayStation 3):**
  - pt: "Processador de 4 núcleos ou mais com SSE4.1 e vídeo Intel da 6ª geração em diante; em AMD e NVIDIA, por enquanto o PS3 é desenhado pelo processador (firmware oficial da Sony)";
  - en: "4+ core CPU with SSE4.1 and 6th-gen or newer Intel graphics; on AMD and NVIDIA the PS3 is drawn by the CPU for now (official Sony firmware)".

- [ ] **Step 4: ROTEIRO**

- A seção da próxima versão vira "## v0.25.0-beta (próxima): drivers do PC", com quatro itens:
  - núcleo 6.18 com os drivers de rede por cabo, Wi-Fi (inclusive os adaptadores USB), som, controles e o SSD dos notebooks Intel com VMD;
  - os firmwares que os drivers pedem, inclusive os da NVIDIA (3D da GTX 900 em diante);
  - Vulkan da AMD e da NVIDIA, e o Xbox e o PS3 desenhados pela placa de vídeo;
  - teste no PC de quem compila, por pen drive, antes de publicar.
- Nova seção "## v0.26.0-beta: versão ARM", com um item: "um sistema só para ARM de 64 bits, testado no Raspberry Pi 5".
- Os itens da antiga v0.25 vão para o começo de "## Depois", sem mudar o texto.

- [ ] **Step 5: CHANGELOG, em `[Unreleased]`**

```markdown
### Corrigido
- Tela em qualquer PC: o menu aparecia em 2 das 7 placas de vídeo virtuais testadas, e agora aparece nas 7, também no modo de compatibilidade. Placa sem driver usa a tela que o próprio PC montou, desenhada pelo processador ("vídeo sem aceleração" no painel).
- Um driver de vídeo que desliga essa tela e depois falha faz o PC reiniciar sozinho uma vez, já sem ele. Isso fica anotado na SCRAP-DADOS, por placa, até a próxima versão. Testado com a placa VMware do QEMU.
- Modo de compatibilidade: agora ele deixa o driver da placa de vídeo de lado e usa a tela que o PC montou. Antes só trocava quem desenha e continuava dependendo do driver. No PC Intel, o som continua funcionando (sem teste num PC Intel de verdade).
- VirtualBox: o driver da VMware fica de lado, e o menu usa a tela simples. Testado com o QEMU se apresentando como VirtualBox; ainda sem teste no VirtualBox de verdade.
- Tecla apertada durante o "CARREGANDO..." não aparece mais escrita no canto da tela.
- README, documentos e site diziam que a NVIDIA funciona. O 3D vai até a GTX 750; da GTX 900 em diante, só a imagem, até a v0.25. O PS3 só é desenhado pela placa de vídeo nas Intel da 6ª geração em diante.

### Mudado
- Com o driver de vídeo carregado, o "CARREGANDO..." aparece logo que ele assume a tela, sem o intervalo preto de antes.
- "Iniciar mostrando as mensagens" usa modo gráfico. Vale para instalação nova, porque a atualização não troca o menu de partida.
- Suspender na tela simples usa a suspensão leve, que mantém a imagem ao acordar.
- O `diagnostico.txt` diz qual tela está em uso e por quê.
- A bateria automática testa o menu em 7 placas de vídeo virtuais (4 no 32 bits), com BIOS e UEFI, e a atualização a partir da última versão publicada.
```

- [ ] **Step 6: Conferir**

Run:
```bash
grep -c 'GTX 750' README.md docs/COMPOSICAO.md docs/DETALHES.md site/index.html
grep -c 'NVIDIA (nouveau), Vulkan' README.md
git diff --stat -- site/index.html
```
Expected:
- A primeira dá 1 ou mais em cada arquivo, e a segunda dá `0`.
- O site com 2 linhas trocadas (`2 insertions(+), 2 deletions(-)`).

- [ ] **Step 7: Commit**

`docs: a tela em qualquer PC, o que a NVIDIA faz hoje e o roteiro`, com os seis caminhos.

---

### Task 7: Versão, compilações e baterias

**Files:**
- Modify:
  - `tests/testar-extra.sh`;
  - `VERSION`, `CHANGELOG.md`, `README.md` (linha 6) e `site/index.html` (linha 52);
  - `tests/referencias/*.png`, só se o Step 6 pedir.

**Interfaces:**
- Consumes: tudo das Tarefas 1 a 6, e o `teste/anterior.img` do Step 1 da Tarefa 1.

- [ ] **Step 1: Atualizar a partir da versão publicada**

No bloco da atualização do `testar-extra.sh` (linhas 81 a 114), antes do laço:
```bash
ORIGEM=$I/disk.img; [ -f teste/anterior.img ] && ORIGEM=teste/anterior.img
log "ota de: $([ "$ORIGEM" = teste/anterior.img ] && echo "versao publicada" || echo "esta compilacao")"
```
- Dentro do laço, `cp $I/disk.img $D` vira `cp --sparse=always $ORIGEM $D`.
- O comentário explica que `teste/anterior.img` é o `disk.img` da última versão publicada, guardado antes de compilar a nova. Quando ele existe, a atualização parte dele, como na casa de quem usa.

Run: `bash -n tests/testar-extra.sh && echo ok`. Expected: `ok`.
Commit: `test(atualizacao): atualizar a partir da última versão publicada`, com o caminho.

- [ ] **Step 2: Número da versão (sem commit ainda)**

- `VERSION`: `0.24.3-beta`.
- `CHANGELOG.md`: as entradas de `[Unreleased]` vão para `## [0.24.3-beta] - <data da compilação>`, e `[Unreleased]` fica vazio em cima.
- O selo da linha 6 do README e o `<b data-versao>` da linha 52 do site.

- [ ] **Step 3: Compilar as duas com o mesmo ID**

```bash
for p in sdl2 $(make -s -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 sdl2-show-recursive-rdepends); do
  make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 $p-dirclean; done
make -C buildroot BR2_EXTERNAL=$PWD/external O=$PWD/output/i686 linux-dirclean
ID=$(date +%Y%m%d%H%M); TOS_BUILD_ID=$ID bash build-x86_64.sh; bash build-i686.sh $ID   # as duas em segundo plano
```
Expected: `EXIT=0` nas duas.

- [ ] **Step 4: Conferir as imagens**

```bash
for o in SYSFB_SIMPLEFB=y DRM_SIMPLEDRM=y DRM_BOCHS=m DRM_QXL=m DRM_VIRTIO_GPU=m DRM_VMWGFX=m; do
  echo "$o $(grep -h "^CONFIG_$o\$" output/x86_64/build/linux-6.12.47/.config output/i686/build/linux-6.12.47/.config | wc -l)"; done
for b in x86_64 i686; do t=output/$b/target
  echo "$b $(grep -c 'scanned out as XRGB8888' $t/usr/lib/libSDL2-2.0.so.0.*) $(ls $t/etc/init.d/S09tela $t/etc/init.d/S11tela $t/usr/bin/tos-tela | wc -l)"; done
grep -c 'vga=0x314 console=tty1 loglevel=7' output/x86_64/images/tos-syslinux/syslinux.cfg output/i686/images/tos-syslinux/syslinux.cfg
/usr/bin/python3 tests/conferir-bibliotecas.py output/x86_64/target && /usr/bin/python3 tests/conferir-bibliotecas.py output/i686/target && echo bibliotecas ok
ls -l output/x86_64/images/atualizacao/ output/i686/images/atualizacao/ | grep squashfs
```
Expected:
- `2` nas seis opções.
- `x86_64 N 3` e `i686 N 3`, com N de 1 ou mais.
- `1` em cada `syslinux.cfg`, e `bibliotecas ok`.
- Os sistemas com uns 717 MB (64 bits) e 484 MB (32 bits). Anote os dois no ledger.

- [ ] **Step 5: Bateria de 32 bits**

Run: `bash tests/testar-32.sh`
Expected: `teste/aprovado-32` gravado e `telas: 4 de 4` em `teste/resumo-32.txt`.

- [ ] **Step 6: Bateria de 64 bits**

Run: `bash tests/testar.sh`
Expected:
- Todas as verificações ok, inclusive `telas: 23 de 23`.
- `ota de: versao publicada` e `ota confirmada: sim`.
- O Xbox e o PS3 abrindo o X, como na v0.24.2. Nada no repositório fixa o `card0`, e a placa pode ganhar outro número depois da tela simples.

**Se alguma foto da partida mudar** (por exemplo `boot_logo_kernel` ou `boot_bios_compat`, que agora vêm da tela simples, em outra resolução):
- Olhe a foto contra a referência no `teste/falhas.png`.
- Grave a referência nova só se a tela for a mesma e mudou só o tamanho, como o desenho prevê. A conta é a da `mini()` do `tests/conferir.py` (linha 53):
  ```bash
  /usr/bin/python3 -c 'import sys; from PIL import Image; Image.open(sys.argv[1]).convert("L").resize((160, 100)).save(sys.argv[2])' teste/z_<nome>.ppm tests/referencias/<nome>.png
  ```
- Depois rode de novo só a conferência, como nas linhas 257 a 262 do `testar.sh`, até gravar o `teste/aprovado`.
- Qualquer outra diferença é defeito: use superpowers:systematic-debugging.
- Commit das referências, se houver: `chore(testes): fotos da partida na tela simples`.

- [ ] **Step 7: Commit da versão**

`chore(release): v0.24.3-beta`, com `VERSION`, `CHANGELOG.md`, `README.md` e `site/index.html`. O corpo diz: "Baterias aprovadas: 64 bits <ID>, 32 bits <ID>."

- [ ] **Step 8: Parar e pedir o ok para publicar**

O resumo para o usuário traz:
- telas 23 de 23 e 4 de 4;
- a atualização a partir da v0.24.2;
- o que ficou sem teste (NVIDIA, notebooks, PC Intel no modo de compatibilidade, VirtualBox e VMware de verdade).

Publicar só depois do ok, fora deste plano: push do `dev`, `scripts/publicar-versao.ps1` e o `main` por cherry-pick.
