# Versão ARM, Raspberry Pi 4 e 5 (v0.26): plano de construção

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans
> to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Um arquivo `scrapcade-os-v0.26.0-beta-raspberry-pi.img.xz` que liga o ScrapCade no Raspberry Pi 4 e no 5,
com uma atualização pela tela que nunca deixa o cartão sem ligar, sem mudar nada da versão de PC.

**Architecture:**
- Um sistema só para ARM de 64 bits (`tos-arm64.squashfs`), compilado para o Cortex-A72. O que liga cada família de
  placa fica numa pasta própria (`external/board/arm64/rpi/`) e é publicado à parte (`partida-arm64-rpi.tar.gz`).
- O que PC e ARM fazem igual sai de `external/board/x86_64/` para `external/board/common/`: o initrd e a montagem dele,
  a parte do `post-build.sh` sem GRUB, os conferidores e três pastas de patches. O PC continua gerando os mesmos arquivos.
- O cartão tem duas pastas de versão (`a/`, `b/`) numa FAT32 de 2 GB. O firmware do Pi escolhe a pasta pelo `os_prefix`
  do `config.txt`. A atualização usa a tentativa única do Pi (`tryboot.txt`) e o vigia de hardware, que o nosso `init`
  arma.
- O menu ganha o `aparelho.h`, sem SDL e testado com g++. Ele responde: PC ou ARM, modelo, nota, consoles pesados ou
  fora, os textos de "este aparelho" e o modo de tela até 1080p.
- A prova tem três partes:
  - testes sem máquina virtual, que rodam no CI;
  - a bateria `tests/testar-arm64.sh`, numa máquina virtual ARM em que o próprio teste faz o papel do firmware;
  - o Pi 5 do usuário.

**Tech Stack:**
- Buildroot 2026.02.3 com o compilador Bootlin aarch64 glibc stable 2025.08-1.
- Linux do Raspberry, ramo rpi-6.18.y (6.18.70, commit `81aa0c6139463dd22ed1c9b1c7a70016fc2412b1`), com o
  `bcm2711_defconfig`.
- Mesa 26.0.1 (V3D, VC4 e llvmpipe; OpenGL ES 3.1), SDL2 KMSDRM e RetroArch v1.22.2 com GLES.
- BusyBox ash, com o init e o `watchdog` dele.
- `qemu-system-aarch64`, na máquina `virt`.
- C++17 no menu; C no `tos-tentativa`; Python 3 e sh nos testes.

**Spec:** `docs/superpowers/specs/2026-12-19-versao-arm-design.md`, aprovado em 19/12/2026. O plano começa no dev
`6419290`.

**Decisões do usuário em 30/12/2026, depois do desenho:**
- O Eden (Switch) fica para depois, no PC de 64 bits. Não entra nesta versão.
- O núcleo do Pi é o rpi-6.18.y no commit `81aa0c6`, a mesma versão do PC (6.18.70). Ele substitui o 6.12.61 que o
  Buildroot fixa: o desenho, na decisão 3, dizia "o que o Buildroot fixa", e vale esta decisão.

## Global Constraints

**Do desenho (valem em toda tarefa)**
- "Nenhum jogo, BIOS ou firmware de console vai junto."
- "Nada de terminal na tela, e todo texto em português e inglês."
- "Nada ajustado para um aparelho só: o que muda por aparelho fica na pasta de partida dele ou no `aparelho.h`."
- "Imagens e ícones com licença livre, sem logotipo de marca." e "\"Raspberry Pi\" aparece só como texto, sem o
  logotipo."
- "Tela nova ou diferente passa antes pela aprovação do usuário."
- "Só sai o que passou nos testes, e junto com a versão de PC."
- Anti-objetivos:
  - "Um cartão que não liga depois de atualizar."
  - "Tela preta sem explicação, ou texto de sistema aparecendo."
  - "O Pi baixar arquivos do PC, ou o PC baixar os do Pi."
  - "A versão de PC mudar, ficar maior ou atrasar por causa do ARM."
  - "Prometer console que roda mal sem avisar."
- "O initrd do PC tem que sair com os mesmos arquivos de antes, fora o `init`, que ganha a decisão 6."
- "A pasta em uso nunca é alterada."
- Sobre o firmware gravado na placa: "O ScrapCade nunca mexe nesse firmware."
- Textos exatos, cada um com a linha de tradução em `external/package/scrapcade/data/en.txt`:
  - "A versão nova não ligou neste aparelho. O ScrapCade voltou para a " + versão + "."
  - "Se ficar tudo preto por mais de 5 minutos, tire da tomada e ligue de novo: a versão de antes volta."
  - No ARM: console + " só roda no ScrapCade OS para PC de 64 bits.", como "O PlayStation 3 só roda no ScrapCade OS
    para PC de 64 bits.". No PC de 32 bits continua o texto de hoje, " só roda no ScrapCade OS de 64 bits.".
- Arquivos publicados: `tos-arm64.squashfs`, `partida-arm64-rpi.tar.gz`, `SHA256SUMS-arm64` e
  `scrapcade-os-v<versão>-raspberry-pi.img.xz`.
- A família do cartão é `rpi`, gravada em `<pasta>/tos-familia`.
- Cartão (decisão 5):

  ```
  SCRAPCADE (FAT32, 2 GB, tabela MBR, tipo 0x0C, começando em 1 MiB)
    config.txt       qual pasta liga (os_prefix=a/); sempre 512 bytes
    tryboot.txt      só existe quando há uma versão para experimentar
    start4.elf, fixup4.dat, LICENCE.broadcom     partida do Pi 4; a atualização nunca mexe neles
    a/  b/           tos.squashfs, Image, initrd.gz, *.dtb, overlays/, cmdline.txt, config.txt,
                     tos-familia, tos-completa
  SCRAP-DADOS (exFAT, o resto): criada no primeiro boot
  ```

  O `config.txt` e o `tryboot.txt` escrevem o initrd por extenso (`initramfs initrd.gz followkernel`). Nunca usam
  `auto_initramfs`.

**Como o sistema sabe que está num cartão de ARM**
- Pelo jeito do cartão, não pelo modelo da placa: o `/proc/cmdline` tem `tos.pasta=`. O `init`, o `tos-atualizar`, o
  `S00dados` e o `tos-botao-energia` usam esse mesmo teste.
- O menu usa `Aparelho::ler().arm`, que é verdadeiro quando o `/proc/cpuinfo` tem a linha `CPU part`.
- Sem `tos.pasta=`, todo script faz exatamente o que faz hoje no PC.

**Repositório e compilação**
- Ramo `dev`. Commits em Conventional Commits, em português, por caminho (`git commit -- <arquivos>`), com
  `-c user.name=T-Tech-Maker -c user.email=T-Tech-Maker@users.noreply.github.com`. A mensagem termina com
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Arquivos executáveis do repositório só são editados pelo lado do WSL, nunca pelo Windows.
  - Depois de cada edição: `git diff --summary`, sem troca de modo, e nenhum CR.
  - Arquivo novo: escrito numa cópia e posto com `install -m 644`, ou `-m 755` se for executável.
- `BR2_DOWNLOAD_FORCE_CHECK_HASHES=y` também na receita ARM. Todo download novo tem o sha256 no repositório antes da
  compilação.
- Nenhum download antes do ok do usuário. A Task 6 para e pede o ok da tabela inteira de "Pontos que esperam o
  usuário". Arquivo baixado vai para uma pasta própria e vazia em `~/v026/baixados/`.
- Compilações:
  - `bash build-x86_64.sh`
  - `bash build-i686.sh <BUILD_ID>`
  - `bash build-arm64.sh <BUILD_ID>`, novo, na Task 6. A saída fica em `output/arm64` e o registro em
    `output/arm64/build.log`.
  - Antes de qualquer `make`: `export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin`.
  - Nunca duas compilações juntas, nem compilação junto com máquina virtual. Antes de começar, confira com
    `ps -eo args | grep -q -E '^qem[u]-system|^make -[C]'`.
- **PC igual.** O conferidor é `bash tests/manifesto.sh <pasta>`, novo, na Task 1. Ele lista o caminho e o sha256 de
  cada arquivo e o alvo de cada atalho, em ordem, sem `etc/os-release` e `etc/issue`.
  - Antes da Task 1, grave o manifesto de `output/x86_64/target`, `output/x86_64/build/tos-initramfs`,
    `output/i686/target` e `output/i686/build/tos-initramfs` em `~/v026/`.
  - Depois das Tasks 1, 5 e 8, recompile o PC e compare. A única diferença aceita é a que a tarefa diz.
- Quando um `.mk` de pacote do PC muda, o `printvars` das variáveis que ele mexe, na saída de 64 e na de 32, tem que dar
  as mesmas palavras antes e depois, em qualquer ordem. Exemplo:
  `make -C buildroot O=$HOME/t-os/output/x86_64 printvars VARS=RETROARCH_CONF_OPTS`.

**Testes**
- Testes novos sem máquina virtual entram no passo "Testes sem maquina virtual" de `.github/workflows/verificar.yml`.
- Scripts sh novos entram no `sh -n` do passo de sintaxe, e os Python novos no `py_compile`.
- `tests/miniaturas/rodar.sh` passa a rodar no CI na Task 2, num passo próprio.
- Dados de exemplo nunca têm número de série real. A linha `Serial` dos exemplos de Pi é `0000000000000000`.
- Para testar o initrd do cartão na máquina virtual sem compilar tudo de novo:
  `mcopy -o -i teste/arm64.img@@1048576 <initrd novo> ::a/initrd.gz`. Os arquivos da partição começam em 1 MiB.
- A página do sistema na máquina virtual ARM fica em `http://127.0.0.1:18082/` (a do PC usa a 18080). Para baixar um
  registro: `curl -s 'http://127.0.0.1:18082/fs/baixar?p=Registros/<arquivo>'`.

## Review Focus

Estes são os casos mais prováveis de dar problema que nenhum outro teste cobre. Cada um ganhou um teste na tarefa dona
do código.

1. **Falta de luz em cada ponto da atualização.** Os pontos são o download, a extração, a escrita da pasta nova, a do
   `tryboot.txt`, o reinício e a cópia do `config.txt` na confirmação.
   - Esperado: o cartão sempre liga uma pasta completa, e o `config.txt` é sempre um dos dois conteúdos válidos de 512
     bytes.
   - Teste: `tests/teste-atualizar-arm.sh`, casos `falta_de_luz_em_cada_sync` e `falta_de_luz_no_confirmar`
     (Task 5).
2. **Dois ScrapCade de ARM ligados (cartão e USB) e mais um pen drive de PC no Pi.**
   - Esperado: o `init` usa só o disco de onde o Pi ligou, nunca pega o pen drive de PC, e a SCRAP-DADOS é a do
     mesmo disco.
   - Testes: `tests/teste-cartao.sh`, caso `dois_cartoes_e_pen_drive_de_pc` (Task 3), e `tests/teste-dados-arm.sh`
     (Task 4).
3. **TV 4K e monitor sem 1080p.**
   - Esperado: o menu e os jogos usam o maior modo até 1920x1080, com a frequência mais perto de 60 Hz. Se o monitor
     não tem nenhum modo até 1080p, fica no modo dele, e a tela nunca apaga.
   - Testes: `tests/miniaturas/teste_aparelho.cpp`, casos de `escolherModo` (Task 11), e a etapa 4K de
     `tests/testar-arm64.sh` (Task 10).
4. **Boot lento na tentativa única**, como um cartão lento, contra o prazo do vigia.
   - Esperado: o prazo é o maior entre 90 s e três vezes o último boot confirmado. A confirmação desarma o vigia. Se o
     vigia reinicia o Pi, a pasta antiga volta e a nova fica marcada como falha.
   - Testes: `tests/teste-cartao.sh`, casos `prazo` e `vigia` (Task 3); `tests/teste-atualizar-arm.sh`, caso `prazo`
     (Task 5); e a etapa "sistema que não chega ao menu" da bateria (Task 10).
5. **Relógio atrasado**, como num Pi 4 sem bateria de relógio ou num cartão recém-gravado.
   - Esperado: a data nunca fica antes da compilação, e o HTTPS da atualização funciona antes de a internet acertar a
     hora.
   - Teste: `tests/teste-relogio.sh` (Task 4).

## Pontos que esperam o usuário

Downloads. Um ok só, pedido na Task 6, vale para a tabela inteira (cerca de 375 MB).

| Arquivo | Tamanho | Origem |
|---|---|---|
| Compilador aarch64 (`aarch64--glibc--stable-2025.08-1.tar.xz`) | 91.735.136 bytes | toolchains.bootlin.com |
| Núcleo do Raspberry, rpi-6.18.y no commit `81aa0c6` | uns 240 MB (estimativa; o GitHub não diz) | github.com/raspberrypi/linux |
| Partida do Pi 4 (`start4.elf`, `fixup4.dat`, `LICENCE.broadcom`) no commit `12de368` | 2.241.968 bytes | github.com/raspberrypi/firmware |
| Wi-Fi e Bluetooth do Pi (`brcmfmac_sdio-firmware-rpi` @`6596d332`) | de 1 a 6 MB (o servidor não diz) | github.com/LibreELEC |
| Syncthing arm64 v2.1.7 | 12.866.755 bytes | github.com/syncthing |
| Máquina virtual ARM (`qemu-system-arm`, sem os pacotes recomendados) | uns 28 MB; atualiza o QEMU do PC de 1:8.2.2+ds-0ubuntu1.18 para .20 | arquivo do Ubuntu (apt) |

Sobre a tabela:
- O desenho previa o pacote inteiro do firmware do Raspberry, com 190 MB. Bastam os três arquivos acima, de 2,2 MB.
- A máquina virtual ficou maior que os 11 MB do desenho porque traz junto a atualização do QEMU do PC. As baterias do
  PC são rodadas de novo depois dela.

Também esperam o usuário:
- Um cartão SD ou pen drive de 8 GB ou mais que possa ser apagado, e o Pi 5 com cooler, HDMI e cabo de rede.
- Ligar o SSH no painel do ScrapCade e abrir a conexão com a senha dele, num terminal do WSL. O comando está na Task 13.
  Eu só uso a conexão aberta; nenhuma chave é criada.
- Aprovar as telas do ARM que mudam (Task 10) e o botão novo do site (Task 14).
- O ok para publicar.

## Fora deste plano

- O Eden (Switch), que fica para depois, no PC de 64 bits.
- Outras placas ARM (Orange Pi, Rock), Pi 3 ou mais antigo, Pi Zero e ARM de 32 bits. A descrição de placa
  `bcm2711-rpi-zero-3-w` não vai para o cartão.
- Celular; PS3, Xbox e Switch no ARM; botões e telas ligados nos pinos; overclock; copiar o sistema para um SSD pelo
  menu.
- Vulkan, a menos que a medição da Task 13 mostre que um emulador pesado precisa dele.
- Um núcleo de Saturn mais leve: só se a medição pedir, e com outro pedido de download.
- O modo de segurança (`tos.seguro=1`), que no PC sai do menu do GRUB.
- Os ports do PortMaster numa TV 4K usam o modo da TV, não 1080p. Isso fica escrito como limitação.

---

### Task 1: Partes comuns de PC e ARM

**Files:**
- Create: `tests/manifesto.sh`, `external/board/common/montar-initrd.sh`, `external/board/common/post-build.sh`
- Move (`git mv`):
  - `external/board/x86_64/initramfs/` → `external/board/common/initramfs/`
  - `external/board/x86_64/logo_scrapcade_clut224.ppm` → `external/board/common/`
  - `escolher-firmware.py`, `firmware-lista.txt`, `firmware-20261124.whence`, `tirar-ferramentas.py`,
    `conferir-nucleo.py` e `conferir-tamanho.sh`, de `external/board/x86_64/` para `external/board/common/`
  - `external/board/x86_64/patches/{sdl2,mesa3d,linux-firmware}/` → `external/board/common/patches/`
- Modify:
  - `external/board/x86_64/post-build.sh`, `external/board/x86_64/post-image-efi.sh`, `external/external.mk`
  - `external/configs/tos_x86_64_defconfig` e `external/configs/tos_i686_defconfig` (`BR2_GLOBAL_PATCH_DIR`)
  - Os testes que apontam para os caminhos movidos: `tests/teste-par.sh`, `tests/teste-firmware.py`,
    `tests/conferir-firmware.py`, `tests/teste-ferramentas.py`, `tests/teste-nucleo.py`, `tests/teste-tamanho.sh`
  - `.github/workflows/verificar.yml` e os comentários de `scripts/gerar-drivers.py`

**Interfaces:**
- Produces:
  - `sh external/board/common/montar-initrd.sh <TARGET_DIR> <saida.gz> [arquivo extra...]`
    - Monta em `$BUILD_DIR/tos-initramfs`, como hoje, o busybox, o carregador `ld-linux*`, as bibliotecas que ele pede,
      `init`, `atualizacao.sh` e os quatro `.raw`.
    - Os arquivos extras vão para a raiz do initrd.
    - Grava o cpio newc com gzip -9 em `<saida.gz>`.
  - `sh external/board/common/post-build.sh`, com o ambiente que o Buildroot passa ao post-build. Faz:
    - a troca do `rcK` no inittab;
    - os atalhos do Samba e do SSH;
    - BUILD_ID, VERSION, `os-release` e `issue`;
    - o `escolher-firmware.py`, com `--arch` tirado do `BR2_CONFIG`;
    - o `tirar-ferramentas.py`.
  - O post-build do PC chama o comum pelo caminho relativo a si mesmo e mantém só GRUB, microcódigo e `S40xorg`.
  - `bash tests/manifesto.sh <pasta>`: uma linha por arquivo (`sha256  ./caminho`) e uma por atalho
    (`-> alvo  ./caminho`), em ordem, sem `./etc/os-release` e `./etc/issue`.

- [ ] **Step 1: Gravar os manifestos de antes**

Escreva `tests/manifesto.sh` (755). Depois rode:

```bash
mkdir -p ~/v026
for p in output/x86_64/target output/x86_64/build/tos-initramfs output/i686/target output/i686/build/tos-initramfs; do
  bash tests/manifesto.sh "$p" > "$HOME/v026/antes-$(echo "$p" | tr / -).txt"
done
wc -l ~/v026/antes-*.txt
```

Expected: quatro arquivos, nenhum vazio.

- [ ] **Step 2: Mover os arquivos e trocar os caminhos**

Faça os `git mv` da lista acima. Depois troque cada referência que `git grep` acha:

```bash
git grep -n -E 'board/x86_64/(initramfs|logo_scrapcade|escolher-firmware|firmware-lista|firmware-2026|tirar-ferramentas|conferir-nucleo|conferir-tamanho)' -- . ':!CHANGELOG.md' ':!docs/'
```

Expected depois da troca: nenhuma linha.

Nas duas receitas do PC:
`BR2_GLOBAL_PATCH_DIR="$(BR2_EXTERNAL_TOS_PATH)/board/common/patches $(BR2_EXTERNAL_TOS_PATH)/board/x86_64/patches"`.
A ordem importa: primeiro o comum, depois o da arquitetura, que guarda o `linux.hash` do núcleo do PC.

- [ ] **Step 3: Separar a montagem do initrd e a parte comum do post-build**

- O `montar-initrd.sh` é o trecho das linhas 8 a 34 de hoje do `post-image-efi.sh`, com `$B/initramfs` trocado pela
  pasta `initramfs/` ao lado do script. O `post-image-efi.sh` passa a chamar
  `sh "$B/../common/montar-initrd.sh" "$TARGET_DIR" "$BINARIES_DIR/tos-initrd.gz"`. O microcódigo continua lá,
  depois da chamada.
- No post-build comum, o `--arch` do `escolher-firmware.py` sai do `BR2_CONFIG`: `BR2_i386=y` dá `--arch i686`, e o
  resto, nada (o `arm64` entra na Task 7).
- As licenças do microcódigo continuam no post-build do PC, depois da chamada do comum.

- [ ] **Step 4: Rodar os testes sem máquina virtual**

Run: os comandos do passo "Testes sem maquina virtual" de `.github/workflows/verificar.yml`, um por um, e o passo de
sintaxe.

Expected: todos com saída 0.

- [ ] **Step 5: Conferir que os patches movidos ainda se aplicam**

Run:

```bash
make -C buildroot O=$HOME/v026/prova-patches BR2_EXTERNAL=../external tos_x86_64_defconfig
make -C buildroot O=$HOME/v026/prova-patches sdl2-patch mesa3d-patch linux-firmware-patch 2>&1 | tail -40
```

Expected:
- Linhas "Applying" com os patches de `board/common/patches` para o sdl2 e o mesa3d.
- O hash do linux-firmware conferido, e saída 0. Tudo usa os arquivos que já estão em `buildroot/dl`, sem download.
- Depois: `rm -rf ~/v026/prova-patches`, que é pasta minha.

- [ ] **Step 6: Recompilar o PC e comparar**

Run: `bash build-x86_64.sh` e `bash build-i686.sh <o mesmo BUILD_ID da última compilação de 32 bits>`. Nenhum
pacote é recompilado; o post-build e o post-image rodam de novo. Depois:

```bash
for p in output/x86_64/target output/x86_64/build/tos-initramfs output/i686/target output/i686/build/tos-initramfs; do
  diff "$HOME/v026/antes-$(echo "$p" | tr / -).txt" <(bash tests/manifesto.sh "$p") && echo "igual: $p"
done
```

Expected: `igual:` para as quatro pastas.

- [ ] **Step 7: Commit**

```bash
git add -A external/board tests .github/workflows/verificar.yml scripts/gerar-drivers.py external/external.mk external/configs
git commit -m "refactor(compilacao): partes comuns de PC e ARM em board/common" -- external/board tests .github/workflows/verificar.yml scripts/gerar-drivers.py external/external.mk external/configs
```

---

### Task 2: `aparelho.h` e o menu no ARM

**Files:**
- Create: `external/package/scrapcade/src/aparelho.h`
- Create: `tests/miniaturas/teste_aparelho.cpp`
- Create: dados de exemplo em `tests/dados/aparelho/{pi5,pi4,arm-desconhecido,pc}/`, com `proc/cpuinfo`,
  `proc/device-tree/model` (texto com o byte 0 no fim, como no Pi) e
  `sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq`
- Modify: `external/package/scrapcade/src/scrapcade.cpp`, `external/package/scrapcade/src/disco.h`,
  `external/package/scrapcade/data/en.txt`, `.github/workflows/verificar.yml`

**Interfaces:**
- Produces (`aparelho.h`, só a biblioteca padrão, nada de SDL):

```cpp
namespace Aparelho {
struct Info {
    bool arm = false;          // o /proc/cpuinfo tem "CPU part"
    bool bits32 = false;       // sizeof(void *) == 4
    std::string modelo;        // ARM: /proc/device-tree/model sem o 0 final e sem " Rev x.y"; PC: ""
    std::string processador;   // ARM: nome pela tabela de partes; PC: a linha "model name"
    int nucleos = 0;           // linhas "processor"
    double ghz = 0;            // cpuinfo_max_freq / 1e6
    int parte = 0;             // o maior "CPU part" visto (placas com dois tipos de núcleo)
};
Info ler(const std::string &raiz = "");
int nota(const Info &i, bool videoPorSoftware, std::string *conta);  // 0 Fraco, 1 Médio, 2 Forte
bool podeInstalar(const Info &i);   // !arm
bool podeSuspender(const Info &i);  // !arm
bool pesado(const Info &i, int nota, const std::string &console);
bool fora(const Info &i, const std::string &console);   // o console não existe nesta versão
std::string foraTexto(const Info &i);   // o fim da frase, depois de "O PlayStation 3"
const char *texto(const Info &i, const char *pc, const char *arm);
}
```

- Tabela de partes:

  | Parte | Núcleo |
  |---|---|
  | 0xd03 | Cortex-A53 |
  | 0xd04 | Cortex-A35 |
  | 0xd05 | Cortex-A55 |
  | 0xd07 | Cortex-A57 |
  | 0xd08 | Cortex-A72 |
  | 0xd09 | Cortex-A73 |
  | 0xd0a | Cortex-A75 |
  | 0xd0b | Cortex-A76 |
  | 0xd0c | Neoverse-N1 |
  | 0xd0d | Cortex-A77 |
  | 0xd41 | Cortex-A78 |
  | 0xd44 | Cortex-X1 |
  | 0xd47 | Cortex-A710 |
  | 0xd48 | Cortex-X2 |
  | 0xd4d | Cortex-A715 |
  | 0xd4e | Cortex-X3 |
  | 0xd81 | Cortex-A720 |
  | 0xd82 | Cortex-X4 |

  Parte desconhecida dá `"ARM"`.
- Nota no ARM: "Médio" com a parte 0xd0b ou qualquer uma depois dela na tabela; "Fraco" no resto.
  Vídeo pelo processador baixa um nível, com mínimo 0. No PC, a regra de hoje, sem mudança: núcleos vezes GHz, menos de 5
  "Fraco", menos de 14 "Médio".
- Consoles pesados no ARM. A Task 13 ajusta estas listas pela medição.
  - Nota 0: `n64`, `dreamcast`, `psp`, `saturn`, `ps2`, `gamecube`, `wii` e `3ds`.
  - Nota 1: `saturn`, `ps2`, `gamecube`, `wii` e `3ds`.
  - Nota 2: nenhum.
  - No PC, a regra de hoje: nota 0 com `ps2`, `gamecube`, `wii`, `3ds`, `xbox`, `saturn`, `dreamcast` e `psp`.
- Consoles fora no ARM: `ps3` e `xbox`. No PC de 32 bits, a lista de hoje, que sai de `scrapcade.cpp` para cá sem
  mudar. No PC de 64 bits, nenhum.
- `foraTexto`: no ARM, `" só roda no ScrapCade OS para PC de 64 bits."`; no PC, `" só roda no ScrapCade OS de 64
  bits."`.
- A família do aparelho (`rpi`) fica no cartão, em `tos-familia`, para o atualizador. O menu não usa.

- [ ] **Step 1: Escrever o teste que falha**

`tests/miniaturas/teste_aparelho.cpp` lê os exemplos pelo caminho relativo à raiz do repositório (o `rodar.sh` roda de
lá). Casos:

```
ler_pi5:               arm, modelo "Raspberry Pi 5 Model B", processador "Cortex-A76", 4 núcleos, 2.4 GHz
ler_pi4:               "Raspberry Pi 4 Model B", "Cortex-A72", 4, 1.8
ler_arm_desconhecido:  parte 0xd03, "Cortex-A53", modelo "Placa de teste"
ler_pc:                !arm, processador "Processador de Teste 3000", 4 núcleos, 3.3 GHz
modelo_sem_rev:        "Raspberry Pi 5 Model B Rev 1.0\0" vira "Raspberry Pi 5 Model B"
nota_pi5 == 1; nota_pi4 == 0; nota_pi5 com vídeo pelo processador == 0; nota_arm_desconhecido == 0
nota_pc_igual:         4 x 3.3 -> 1; 8 x 3.6 -> 2; 2 x 1.6 -> 0; conta "4 núcleos de 3.3 GHz"
pesado_pi5:            n64, psp, dreamcast, snes: não; ps2, gamecube, wii, 3ds, saturn: sim
pesado_pi4:            n64, dreamcast, psp, saturn, ps2: sim; snes, psx: não
pesado_pc_igual:       nota 0: os oito de hoje sim; nota 1: nenhum
fora_arm:              ps3 e xbox sim; psx e n64 não
fora_texto:            ARM e PC de 32 bits, as duas frases acima
instalar_suspender:    falsos no ARM, verdadeiros no PC
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `bash tests/miniaturas/rodar.sh`

Expected: FAIL, porque `teste_aparelho` não compila (`aparelho.h` não existe).

- [ ] **Step 3: Escrever o `aparelho.h`**

`ler()` junta `raiz` a cada caminho. O `conta` usa o formato de hoje, `"%d núcleos de %.1f GHz"`.

- [ ] **Step 4: Rodar e ver passar**

Run: `bash tests/miniaturas/rodar.sh`

Expected: saída 0, com o `teste_aparelho` e os testes de antes passando.

- [ ] **Step 5: Usar o `aparelho.h` no menu**

O menu lê `Aparelho::ler()` uma vez, ao abrir.
- `medirDesempenho` passa a usar `Aparelho::nota`, e `avisoPesado` usa `Aparelho::pesado`. O caso especial do PS3, o
  do SSE4.1, só compila no x86: `#if defined(__x86_64__) || defined(__i386__)`.
- `Disco::avaliar(const Info &, bool temNucleo, const std::string &foraTexto)`: o texto vazio quer dizer que o console
  existe nesta versão. As chamadas das linhas 4633, 4639 e 4987 de hoje passam `Aparelho::fora` e
  `Aparelho::foraTexto`.
- No ARM:
  - a lista das seções pula `OPT_INSTALL` e `OPT_SUSPENDER`;
  - as opções de energia ficam `{"Reiniciar", "Desligar", "Cancelar"}`;
  - o menu não pergunta sobre instalar no primeiro boot;
  - o painel de informações mostra "Aparelho: " + modelo.
- Os dez textos que falam desta máquina passam por `Aparelho::texto`. No ARM, "este computador" e "este PC" viram
  "este aparelho". Os que falam de outro PC não mudam.
- Cada texto novo ganha a linha em `data/en.txt`. O `teste_traducao` acusa linha repetida.
- No PC, tudo continua idêntico: as telas da bateria do PC não mudam.

- [ ] **Step 6: Pôr o `rodar.sh` no CI**

Em `.github/workflows/verificar.yml`, um passo "Menu: testes sem tela" com `bash tests/miniaturas/rodar.sh`, depois
do passo do `g++ -fsyntax-only`.

Run: `bash tests/miniaturas/rodar.sh` e o `g++ -fsyntax-only` do CI.

Expected: os dois com saída 0.

- [ ] **Step 7: Commit**

```bash
git add external/package/scrapcade tests/miniaturas/teste_aparelho.cpp tests/dados/aparelho .github/workflows/verificar.yml
git commit -m "feat(menu): aparelho.h, painel e avisos do ARM" -- external/package/scrapcade tests/miniaturas/teste_aparelho.cpp tests/dados/aparelho .github/workflows/verificar.yml
```

---

### Task 3: Partida pelo cartão (init, tentativa única e vigia)

**Files:**
- Create: `external/board/arm64/initramfs/cartao.sh` (644, lido pelo `init`)
- Create: `external/package/tos-tentativa/Config.in`, `tos-tentativa.mk` e `tos-tentativa.c`
- Modify: `external/Config.in`, para ler o pacote novo
- Modify: `external/board/common/initramfs/init`
- Create: `tests/teste-cartao.sh`, que entra no CI

**Interfaces:**
- Produces (`cartao.sh`; todo caminho começa com `$TOS_RAIZ`, como no `atualizacao.sh`):
  - `pasta_do_cartao`: imprime o valor de `tos.pasta=` do cmdline. Só aceita uma letra minúscula; fora disso, nada.
  - `tentativa_unica`: sai com 0 se `proc/device-tree/chosen/bootloader/tryboot` tem os 4 bytes `00 00 00 01`, ou se
    o cmdline tem `tos.tentativa=1`. Sai com 1 nos outros casos.
  - `discos_do_boot`: imprime os padrões de disco que valem, pelo `chosen/bootloader/boot-mode` (u32 big-endian):
    - 1: `/dev/mmcblk*`
    - 4 e 5: `/dev/sd*`
    - 6: `/dev/nvme*n*`
    - sem o arquivo, ou outro valor: a lista de hoje do `init`
  - `tenta_cartao <dispositivo> <pasta>`: monta só leitura em `$TOS_RAIZ/boot`. Sai com 0 se existe
    `boot/<pasta>/tos.squashfs`; se não, desmonta e sai com 1.
  - `acha_cartao <pasta> <dispositivo>...`: imprime o primeiro em que `tenta_cartao` deu certo e o deixa montado.
  - `prazo_do_vigia`: o número de `tos.prazo=`. Sem ele, se não for número, ou se for menor que 90, imprime 90.
  - `liga_vigia <segundos>`:
    - Se existe `$TOS_RAIZ/dev/watchdog`, inicia `watchdog -T 15 -t 5 -F /dev/watchdog &` e
      `(sleep <segundos>; kill -9 <pid do watchdog>) &`, guarda os dois PIDs em `VIGIA_PINGER` e `VIGIA_TEMPO` e sai
      com 0.
    - Sem o vigia, sai com 1.
- Produces (`/usr/sbin/tos-tentativa`, só no ARM): se `$TOS_RAIZ/run-tos-tentativa` existe, faz `sync()` e
  `syscall(SYS_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2, LINUX_REBOOT_CMD_RESTART2, "0 tryboot")`. Se não
  existe, sai com 0 sem fazer nada.
  - Com `TOS_TENTATIVA_ENSAIO=1`, imprime `reboot RESTART2 0 tryboot` no lugar da chamada, para o teste.
  - A marca fica na raiz do sistema, porque o `umount -a -r` do desligamento pode desmontar o `/tmp`.
  - O núcleo imprime sozinho `reboot: Restarting system with command '0 tryboot'`. É essa linha que a bateria da
    Task 10 procura.
- Produces (`init`, no ARM), para as Tasks 5 e 10:
  - grava `/newroot/run-tos-vigia` com `"<pinger> <tempo>"` quando o vigia foi armado;
  - grava `/newroot/run-tos-boot` com a partição do cartão, como hoje.
- Consumes:
  - `confere_par`, do `atualizacao.sh`.
  - Do núcleo, na Task 6: `CONFIG_BCM2835_WDT=y`, `CONFIG_I6300ESB_WDT=y` e `# CONFIG_WATCHDOG_NOWAYOUT is not set`.
    Sem o NOWAYOUT, o `watchdog` do BusyBox desarma o vigia ao receber SIGTERM.

- [ ] **Step 1: Escrever o teste que falha**

`tests/teste-cartao.sh` segue o estilo do `teste-par.sh`: comandos falsos no PATH. O `mount` e o `umount` anotam em
`$TOS_RAIZ/chamadas`, e o `watchdog` falso anota os argumentos e dorme. Casos:

```
pasta:        "console=tty1 tos.pasta=b quiet" -> "b"; sem tos.pasta -> ""; "tos.pasta=../x" -> ""
tentativa:    tryboot 00000001 -> 0; 00000000 -> 1; sem o arquivo e com tos.tentativa=1 -> 0; sem nada -> 1
discos:       boot-mode 1 -> /dev/mmcblk*; 4 -> /dev/sd*; 5 -> /dev/sd*; 6 -> /dev/nvme*n*; 2 -> lista de hoje;
              sem o arquivo -> lista de hoje
tenta:        disco com a/tos.squashfs e pasta a -> 0, mount chamado com "-o ro";
              pen drive de PC (só boot/tos.squashfs) -> 1, umount chamado; cartão só com b/ e pasta a -> 1
dois_cartoes_e_pen_drive_de_pc: boot-mode 4; sda = pen drive de PC, sdb = cartão USB com a/, mmcblk0 = cartão
              com a/ -> discos_do_boot só dá /dev/sd*, acha_cartao a sda sdb -> "sdb", mmcblk0 nunca montado
prazo:        sem -> 90; tos.prazo=45 -> 90; tos.prazo=300 -> 300; tos.prazo=abc -> 90
vigia:        liga_vigia 1 -> watchdog chamado com "-T 15 -t 5 -F /dev/watchdog"; 3 s depois o processo do
              watchdog falso não existe mais; sem $TOS_RAIZ/dev/watchdog -> sai 1, watchdog nunca chamado
tentativa_c:  tos-tentativa compilado com o gcc do PC: com $TOS_RAIZ/run-tos-tentativa e o ensaio ->
              "reboot RESTART2 0 tryboot"; sem a marca -> nada, saída 0
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `sh tests/teste-cartao.sh`

Expected: FAIL, porque `cartao.sh` e `tos-tentativa.c` não existem.

- [ ] **Step 3: Escrever o `cartao.sh` e o `tos-tentativa`**

- O pacote `tos-tentativa` é um generic-package: `$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_LDFLAGS)`, instalado como
  `usr/sbin/tos-tentativa` (0755).
- O `Config.in` tem `depends on BR2_aarch64`.

- [ ] **Step 4: Rodar e ver passar**

Run: `sh tests/teste-cartao.sh`

Expected: saída 0.

- [ ] **Step 5: O caminho do ARM no `init`**

Tudo fica dentro de `PASTA` não vazia. No PC o `cartao.sh` não está no initrd, então `PASTA` fica vazia e o `init` faz
exatamente o de hoje. A ordem:
1. Logo no começo: `[ -f /cartao.sh ] && . /cartao.sh`, e depois `PASTA=$(pasta_do_cartao)`.
2. Se `PASTA` e `tentativa_unica`: `liga_vigia "$(prazo_do_vigia)"`, antes de procurar o disco.
3. Procura: `acha_cartao "$PASTA" $(discos_do_boot)` a cada volta do laço de hoje, sem a espera de 8 s pelo USB. O
   sistema de baixo é `/boot/$PASTA/tos.squashfs`.
4. No ARM não rodam a conversão de `.iso`, a troca de 1 GB nem o `conta_tentativa`.
5. Na tentativa única, `reboot -f` quando o `confere_par` falha, quando a montagem do squashfs falha ou quando o laço de
   procura termina sem achar o cartão. O Pi então lê o `config.txt` e volta para a pasta de sempre. Fora da tentativa
   única, faz o que o PC faz hoje.
6. Antes do `switch_root`, grava `/newroot/run-tos-vigia` se o vigia foi armado.

- [ ] **Step 6: Rodar os testes do initrd de hoje**

Run: `sh tests/teste-par.sh`, `python3 tests/teste-initrd.py` e `sh tests/teste-cartao.sh`

Expected: os três com saída 0.

- [ ] **Step 7: Commit**

```bash
git add external/board/arm64/initramfs external/board/common/initramfs/init external/package/tos-tentativa external/Config.in tests/teste-cartao.sh .github/workflows/verificar.yml
git commit -m "feat(arm): partida pela pasta do cartão, tentativa única e vigia" -- external/board/arm64/initramfs external/board/common/initramfs/init external/package/tos-tentativa external/Config.in tests/teste-cartao.sh .github/workflows/verificar.yml
```

---

### Task 4: Dados e relógio no cartão

**Files:**
- Modify: `external/board/common/rootfs-overlay/etc/init.d/S00dados`, ou o ajudante dele em `usr/share/tos/`, onde
  ficam as funções de partição
- Create: `external/board/arm64/rootfs-overlay/etc/init.d/S03relogio` (755)
- Create: `tests/teste-dados-arm.sh` e `tests/teste-relogio.sh`, que entram no CI

**Interfaces:**
- Produces:
  - `disco_de <partição>`: `/dev/mmcblk0p1` dá `/dev/mmcblk0`, `/dev/sda1` dá `/dev/sda`, e `/dev/nvme0n1p1` dá
    `/dev/nvme0n1`.
  - `dados_do_disco <disco>`: a partição com rótulo SCRAP-DADOS daquele disco, pela saída do `blkid`. O número da
    partição é casado por inteiro, para que `/dev/sda` não pegue `/dev/sdaa1`.
  - No ARM, o `S00dados` usa `dados_do_disco "$(disco_de "$(cat /run-tos-boot)")"`. Sem SCRAP-DADOS nesse disco, cria
    nele, como já faz hoje. No PC, continua pegando a primeira SCRAP-DADOS de qualquer disco.
- Produces:
  - `S03relogio`, só no ARM. Roda depois do `S00dados` e antes da rede.
    - Ao ligar: se `date +%s` é menor que o maior entre `/userdata/system/hora.txt` e
      `/usr/share/tos/hora-da-compilacao`, faz `date -s "@<esse valor>"`.
    - Inicia a gravação de hora em hora em segundo plano e guarda o PID em `/tmp/tos-relogio.pid`.
    - Ao desligar: para a gravação e grava `date +%s` no `hora.txt`.
    - Conteúdo que não é número conta como 0.
  - O `hora-da-compilacao` é gravado pelo post-build do ARM, na Task 7. O PC não ganha esse arquivo.

- [ ] **Step 1: Escrever os testes que falham**

`tests/teste-dados-arm.sh`, com `blkid` falso:

```
pc_igual:       sem tos.pasta; blkid dá sdb2 e sda2 SCRAP-DADOS -> a primeira (a escolha de hoje)
arm_cartao:     boot /dev/mmcblk0p1; sda2 e mmcblk0p2 SCRAP-DADOS -> /dev/mmcblk0p2
arm_usb:        boot /dev/sda1; sda2 e mmcblk0p2 -> /dev/sda2
arm_nvme:       boot /dev/nvme0n1p1 -> /dev/nvme0n1p2
arm_so_outro:   boot /dev/mmcblk0p1; só /dev/sda2 SCRAP-DADOS (pen drive de PC) -> nenhuma; cria no mmcblk0
nomes:          sda vs sdaa1; mmcblk0 vs mmcblk01 não se confundem
```

`tests/teste-relogio.sh`, com `date` e `sleep` falsos. O `date +%s` imprime `$AGORA`, e o `date -s @N` anota o `N`:

```
atrasado_com_hora:   AGORA=0, hora.txt=1798000000, compilação=1797000000 -> date -s @1798000000
atrasado_sem_hora:   AGORA=0, sem hora.txt -> date -s @1797000000
hora_lixo:           hora.txt "abc" -> usa a compilação
em_dia:              AGORA=1799000000 -> date -s nunca chamado
parar:               stop grava AGORA no hora.txt e o processo do PID gravado não existe mais
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `sh tests/teste-dados-arm.sh` e `sh tests/teste-relogio.sh`

Expected: FAIL, porque as funções e o `S03relogio` não existem.

- [ ] **Step 3: Escrever as funções e o `S03relogio`**

Confira se o BusyBox aceita `date -s @N`: `output/x86_64/target/bin/busybox date -d @86400 +%F` tem que imprimir
`1970-01-02`. O PC e o ARM usam a mesma configuração do BusyBox.

- [ ] **Step 4: Rodar e ver passar**

Run: `sh tests/teste-dados-arm.sh`, `sh tests/teste-relogio.sh` e `sh tests/teste-disco-saves.sh`

Expected: os três com saída 0.

- [ ] **Step 5: Commit**

```bash
git add external/board/common/rootfs-overlay external/board/arm64/rootfs-overlay tests/teste-dados-arm.sh tests/teste-relogio.sh .github/workflows/verificar.yml
git commit -m "feat(arm): jogos no mesmo disco do sistema e relógio que não volta para trás" -- external/board/common/rootfs-overlay external/board/arm64/rootfs-overlay tests/teste-dados-arm.sh tests/teste-relogio.sh .github/workflows/verificar.yml
```

---

### Task 5: Atualizar no cartão

**Files:**
- Modify: `external/board/common/rootfs-overlay/usr/bin/tos-atualizar`
- Modify: `external/package/scrapcade/src/scrapcade.cpp` e `external/package/scrapcade/data/en.txt`
- Create: `tests/teste-atualizar-arm.sh`, que entra no CI

**Interfaces:**
- Produces (`tos-atualizar`):
  - O ramo ARM vale quando o cmdline tem `tos.pasta=`.
  - Com `uname -m` = `aarch64` e sem `tos.pasta=`: `verificar` imprime `erro`, `instalar` sai com 1, e nada é baixado.
  - No ramo ARM:
    - `D=/boot`, e o servidor de teste fica em `/boot/tos-servidor-teste`.
    - Os arquivos são `tos-arm64.squashfs`, `partida-arm64-$FAM.tar.gz` e `SHA256SUMS-arm64`. O `FAM` sai de
      `/boot/$PASTA/tos-familia`.
    - `OUTRA` é a outra letra.
  - `verificar` imprime `atual|nova|MB|anterior`.
    - Os três primeiros campos e as saídas especiais (`baixando`, `erro`, `pronta`, em dia) são os de hoje.
    - O 4º campo é o rótulo da versão em `$OUTRA/tos-completa`. Fica vazio se não existe ou se existe
      `$OUTRA/tos-falhou`.
    - Saída especial nova: `falhou:<etiqueta>`, quando a última versão publicada é a que está em `$OUTRA/tos-falhou`.
    - `pronta` aparece quando o `tryboot.txt` aponta para uma pasta completa com a versão mais nova.
    - Uma versão publicada sem os arquivos do ARM dá "em dia".
  - `instalar [de-novo]`, nesta ordem:
    1. Trava; exige a FAT em `/boot`; remonta com escrita.
    2. Recusa a versão de `tos-falhou` se não veio `de-novo`.
    3. Apaga o `tryboot.txt`, depois a `$OUTRA`.
    4. Baixa os três arquivos para a `$OUTRA` e confere com `sha256sum -c` as linhas dos dois arquivos baixados. Se o
       hash não bate, apaga a `$OUTRA` e sai com `erro`.
    5. Extrai a partida e renomeia o squashfs para `tos.squashfs`.
    6. Escreve o `cmdline.txt`: `PASTA` vira a letra, e entra `tos.prazo=<maior entre 90 e 3 vezes /tmp/tos-tempo-ligar>`.
    7. Escreve o `config.txt`: `os_prefix=PASTA/` vira a letra, e ele é completado com comentário até 512 bytes.
    8. `sync`, depois `tos-completa` com `"<BUILD_ID> <etiqueta>"`, depois `sync`.
    9. Escreve `tryboot.txt.novo`, uma cópia do `config.txt` da pasta nova, e renomeia para `tryboot.txt`.
    10. `sync`, remonta só leitura e imprime `pronta`.
  - `voltar`: se `$OUTRA/tos-completa` existe e `$OUTRA/tos-falhou` não, faz o passo 9 com a `$OUTRA` e imprime
    `pronta`. Se não, imprime `erro`.
  - `reiniciar`:
    - Se o `tryboot.txt` tem 512 bytes e a pasta do `os_prefix` dele tem `tos-completa`: cria `/boot/tos-tentou` e
      `/run-tos-tentativa`, e depois `exec /sbin/reboot`.
    - Se o `tryboot.txt` existe mas não vale: apaga ele e faz o reinício normal.
    - No PC, só o `exec /sbin/reboot`.
  - `confirmar`:
    - Sempre grava `/tmp/tos-tempo-ligar` com os segundos inteiros do `/proc/uptime`.
    - Na tentativa única (a mesma regra do `tentativa_unica` da Task 3):
      `dd if=/boot/tryboot.txt of=/boot/config.txt bs=512 count=1 conv=notrunc,fsync`; apaga `tryboot.txt` e
      `tos-tentou`; `sync`; depois `kill <tempo>` e `kill <pinger>`, lidos do `/run-tos-vigia`. Imprime `confirmada`.
    - Fora dela, se existe `/boot/tos-tentou`: grava a etiqueta da tentativa em `<pasta do tryboot.txt>/tos-falhou`,
      apaga `tryboot.txt` e `tos-tentou`, e imprime `voltou`.
    - No PC, faz o que faz hoje.
- Produces (menu, só no ARM):
  - `powerOff(true)` chama `/usr/bin/tos-atualizar reiniciar`.
  - Tela de atualização:
    - Com o 4º campo, a dica `y: versão anterior`, que chama `voltar` e depois a pergunta de reiniciar.
    - Com `falhou:<etiqueta>`: "A versão <etiqueta> não ligou neste aparelho." e as dicas `a: tentar de novo` e
      `b: voltar`. O `a` chama `instalar de-novo`.
    - Antes de "a: reiniciar agora", a frase "Se ficar tudo preto por mais de 5 minutos, tire da tomada e ligue de novo:
      a versão de antes volta.".
  - Aos 15 s no menu, a saída do `confirmar` é lida pelo `Rede::run`. `voltou` mostra o aviso "A versão nova não ligou
    neste aparelho. O ScrapCade voltou para a " + `versaoBonita(atual)` + ".".
  - A atualização automática nunca instala quando o campo 2 começa com `falhou:`.

- [ ] **Step 1: Escrever o teste que falha**

O teste usa um cartão de mentira, numa pasta, e um emulador do firmware do Pi:
- `liga_o_pi <cartão> <com_tryboot>` lê o `tryboot.txt` se a marca veio, ou o `config.txt` se não veio. Pelo
  `os_prefix`, imprime `ok:<pasta>` quando a pasta tem `tos.squashfs`, `Image`, `initrd.gz` e `cmdline.txt`, e
  `incompleta:<pasta>` quando falta algum.

Comandos falsos no PATH:
- `curl` serve um JSON no formato da API de releases do GitHub e os arquivos de `$SERVIDOR/`, anotando cada nome
  pedido.
- `mount`, `umount` e `reboot` anotam.
- `uname -m` imprime o que o teste mandar.
- O `sync` conta as chamadas. Na chamada número `K`, mata o `tos-atualizar`, como uma falta de luz depois daquele
  `sync`.

`tests/teste-atualizar-arm.sh`, casos:

```
atualiza_bem:            a=v1, config->a; servidor com v2 -> verificar "v1|v2|<MB>|"; instalar -> b completa,
                         tryboot.txt == b/config.txt (512 bytes, os_prefix=b/), config.txt igual ao de antes;
                         reiniciar -> tos-tentou, /run-tos-tentativa, reboot; liga_o_pi com tryboot -> ok:b;
                         confirmar com tos.tentativa=1 -> config.txt == o tryboot.txt de antes, sem tryboot.txt e
                         sem tos-tentou, os dois kill feitos; liga_o_pi sem tryboot -> ok:b; verificar -> 4º campo v1
falta_de_luz_em_cada_sync: para K de 1 até o número de syncs do instalar: cartão do zero, instalar morre no K ->
                         liga_o_pi sem tryboot -> ok:a, a/ com os mesmos sha256, config.txt igual; e se existe
                         tryboot.txt, liga_o_pi com tryboot -> ok:b
falta_de_luz_no_confirmar: para cada sync do confirmar -> config.txt tem 512 bytes e é o antigo ou o novo, e
                         liga_o_pi sem tryboot dá ok
hash_errado:             SHA256SUMS-arm64 com o hash trocado -> instalar sai com erro, sem b/, sem tryboot.txt
versao_sem_arm:          release só com arquivos de PC -> verificar em dia; instalar não pede nada ao curl; o curl
                         nunca recebeu tos.squashfs, tos-bzImage nem SHA256SUMS (os nomes do PC)
pc_nunca_pega_arm:       sem tos.pasta e uname x86_64, release com os dois conjuntos -> o curl nunca recebeu
                         tos-arm64.squashfs, partida-arm64-rpi.tar.gz nem SHA256SUMS-arm64
aarch64_sem_pasta:       uname aarch64 sem tos.pasta -> verificar "erro"; instalar sai com 1; curl não chamado
versao_que_falhou:       reiniciar, depois boot sem tryboot (o vigia) e confirmar -> "voltou", b/tos-falhou com v2,
                         sem tryboot.txt; verificar -> "falhou:v2"; instalar sem de-novo -> recusa, curl não chamado;
                         instalar de-novo -> b completa de novo, sem tos-falhou
voltar_para_anterior:    depois de atualiza_bem: voltar -> tryboot.txt == a/config.txt; reiniciar; liga_o_pi com
                         tryboot -> ok:a; confirmar -> config.txt aponta para a/
voltar_sem_anterior:     só a/ -> voltar dá erro, sem tryboot.txt
prazo:                   /tmp/tos-tempo-ligar 20 -> tos.prazo=90; 50 -> 150; sem o arquivo -> 90
config_512:              b/config.txt tem 512 bytes, termina em \n, tem os_prefix=b/ e "initramfs initrd.gz
                         followkernel", e não tem auto_initramfs
reiniciar_sem_tryboot:   sem tryboot.txt -> sem tos-tentou, sem /run-tos-tentativa, reboot chamado
reiniciar_tryboot_curto: tryboot.txt de 100 bytes -> apagado, sem tos-tentou, reboot normal
pronta:                  depois do instalar, verificar -> "pronta"
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `sh tests/teste-atualizar-arm.sh`

Expected: FAIL nos casos do ARM. `pc_nunca_pega_arm` pode passar já, porque é o comportamento de hoje.

- [ ] **Step 3: Escrever o ramo ARM do `tos-atualizar`**

- [ ] **Step 4: Rodar e ver passar**

Run: `sh tests/teste-atualizar-arm.sh`

Expected: saída 0.

- [ ] **Step 5: A tela de atualização do ARM**

Escreva as mudanças do menu listadas em Interfaces, com as linhas em `data/en.txt`.

Run: `bash tests/miniaturas/rodar.sh` e o `g++ -fsyntax-only` do CI.

Expected: saída 0.

As três telas novas (versão anterior, versão que falhou e a frase antes de reiniciar) são mostradas ao usuário na
Task 10, com as fotos da máquina virtual, antes de virarem referência.

- [ ] **Step 6: Recompilar o PC de 64 bits e rodar a bateria dele**

O menu, o `init`, o `S00dados` e o `tos-atualizar` mudaram nas Tasks 2 a 5.

Run: `bash build-x86_64.sh` e depois
`BIOS_DO_USUARIO=/mnt/h/Backup_ScrapCade_pendrive_2026-11-18/bios bash tests/testar.sh`.

Expected:
- a bateria passa, com `teste/aprovado` igual ao novo BUILD_ID;
- o manifesto de `output/x86_64/build/tos-initramfs` só muda no `init`.

- [ ] **Step 7: Commit**

```bash
git add external/board/common/rootfs-overlay/usr/bin/tos-atualizar external/package/scrapcade tests/teste-atualizar-arm.sh .github/workflows/verificar.yml
git commit -m "feat(arm): atualização pela outra pasta, tentativa única e volta para a anterior" -- external/board/common/rootfs-overlay/usr/bin/tos-atualizar external/package/scrapcade tests/teste-atualizar-arm.sh .github/workflows/verificar.yml
```

---

### Task 6: Núcleo do Raspberry

**Files:**
- Create: `external/configs/tos_arm64_defconfig` (a base: arquitetura, compilador, núcleo e descrições de placa)
- Create: `external/board/arm64/linux-arm64.fragment`
- Create: `external/board/arm64/linux-usb.fragment`, gerado
- Create: `external/board/arm64/patches/linux/linux.hash`
- Create: `build-arm64.sh` (755)
- Modify: `scripts/gerar-drivers.py` e `tests/teste-gerar-drivers.py`
- Modify: `external/board/common/conferir-nucleo.py` e `tests/teste-nucleo.py`
- Modify: `external/external.mk`

**Interfaces:**
- Produces:
  - `bash build-arm64.sh [BUILD_ID]`, feito como o `build-i686.sh`:
    - devolve o +x pelos modos do `git ls-files -s`;
    - roda `make tos_arm64_defconfig` em `output/arm64`, depois `make -j$(nproc)`;
    - grava o registro em `output/arm64/build.log`;
    - passa o BUILD_ID do mesmo jeito que o script de 32 bits.
  - `images/Image`, as 14 descrições de placa em `images/*.dtb`, e `images/overlays/overlay_map.dtb`,
    `vc4-kms-v3d-pi4.dtbo` e `vc4-kms-v3d-pi5.dtbo`.
  - `scripts/gerar-drivers.py --alvo arm64`:
    - Só os tipos controles (`drivers/hid/`, `drivers/input/joystick/`), rede USB e Wi-Fi USB (`drivers/net/usb/`,
      `drivers/net/wireless/`), Bluetooth (`drivers/bluetooth/`) e som USB (`sound/usb/`).
    - Dentro deles, só as opções cuja dependência, contando os blocos `if` e `menu` em volta, cita um símbolo que começa
      com `USB`. Os conjuntos `net/wireless/`, `net/mac80211/`, `net/bluetooth/` e o núcleo do HID entram inteiros.
    - A referência de quais drivers ligar continua sendo a configuração do Arch que o PC já usa.
    - O fechamento roda com `ARCH=arm64` em cima do `bcm2711_defconfig` e do `--nosso`.
    - Sem `--alvo`, a saída é a de hoje, byte a byte.
  - `conferir-nucleo.py --arch arm64`: procura as opções em `arch/arm64`, não em `arch/x86`. As regras de 32 bits não
    valem.
- Consumes: as opções do vigia e as do `init`, da Task 3.

- [ ] **Step 1: Pedir o ok dos downloads — PARE AQUI**

Pergunte ao usuário, numa pergunta só, pela tabela inteira de "Pontos que esperam o usuário", com nome, tamanho e
origem. Avise que a máquina virtual ARM atualiza o QEMU do PC de .18 para .20. Só siga com o sim dele.

- [ ] **Step 2: Testes que falham no `gerar-drivers.py` e no `conferir-nucleo.py`**

`tests/teste-gerar-drivers.py`, com a árvore Kconfig falsa e `--sem-fechamento`:

```
arm64_so_usb:   drivers/hid/hid-x (m no Arch) entra; drivers/net/ethernet/e1000 não; drivers/net/wireless/w_pci
                (depends on PCI) não; drivers/net/wireless/w_usb (depends on USB) entra; drivers/bluetooth/btusb
                (depends on USB) entra; drivers/bluetooth/bt_uart (depends on SERIAL_DEV_BUS) não;
                sound/usb/snd-usb-audio entra; drivers/gpu/drm/i915 não; drivers/platform/x86/ não
arm64_dentro_de_if_usb: opção sem depends própria dentro de "if USB_NET_DRIVERS" entra
pc_igual:       sem --alvo, a saída é a mesma do teste de hoje
```

`tests/teste-nucleo.py`:

```
arm64_acha:     opção definida só em arch/arm64/Kconfig -> presente com --arch arm64
arm64_x86_falta: opção definida só em arch/x86/Kconfig -> falta com --arch arm64
pc_igual:       os casos de hoje passam sem mudança
```

Run: `python3 tests/teste-gerar-drivers.py` e `python3 tests/teste-nucleo.py`

Expected: FAIL nos casos novos.

- [ ] **Step 3: Escrever as duas mudanças e ver passar**

Run: os mesmos dois comandos.

Expected: saída 0.

- [ ] **Step 4: Baixar o núcleo e gravar o hash**

```bash
mkdir -p ~/v026/baixados/linux && cd ~/v026/baixados/linux
curl -fL -A scrapcade-verificacao -o linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz \
  https://github.com/raspberrypi/linux/archive/81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz
sha256sum linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz
```

- Escreva a linha `sha256  <hash>  linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz` em
  `external/board/arm64/patches/linux/linux.hash`.
- Mova o arquivo para `buildroot/dl/linux/`, para o Buildroot não baixar de novo.
- O compilador o Buildroot baixa sozinho, com o hash que ele mesmo traz.

- [ ] **Step 5: A receita base e o fragmento**

`external/configs/tos_arm64_defconfig`:

```
BR2_aarch64=y
BR2_cortex_a72=y
BR2_TOOLCHAIN_EXTERNAL=y
BR2_TOOLCHAIN_EXTERNAL_BOOTLIN=y
BR2_TOOLCHAIN_EXTERNAL_BOOTLIN_AARCH64_GLIBC_STABLE=y
BR2_DOWNLOAD_FORCE_CHECK_HASHES=y
BR2_GLOBAL_PATCH_DIR="$(BR2_EXTERNAL_TOS_PATH)/board/common/patches $(BR2_EXTERNAL_TOS_PATH)/board/arm64/patches"
BR2_PER_PACKAGE_DIRECTORIES=y
BR2_CCACHE=y
BR2_LINUX_KERNEL=y
BR2_LINUX_KERNEL_CUSTOM_TARBALL=y
BR2_LINUX_KERNEL_CUSTOM_TARBALL_LOCATION="$(call github,raspberrypi,linux,81aa0c6139463dd22ed1c9b1c7a70016fc2412b1)/linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz"
BR2_LINUX_KERNEL_DEFCONFIG="bcm2711"
BR2_LINUX_KERNEL_CONFIG_FRAGMENT_FILES="$(BR2_EXTERNAL_TOS_PATH)/board/arm64/linux-usb.fragment $(BR2_EXTERNAL_TOS_PATH)/board/arm64/linux-arm64.fragment"
BR2_LINUX_KERNEL_NEEDS_HOST_OPENSSL=y
BR2_LINUX_KERNEL_DTS_SUPPORT=y
BR2_LINUX_KERNEL_INTREE_DTS_NAME="<as 14 abaixo, cada uma com o prefixo broadcom/>"
BR2_LINUX_KERNEL_DTB_OVERLAY_SUPPORT=y
BR2_TARGET_GENERIC_HOSTNAME="t-os"
BR2_TARGET_GENERIC_ISSUE="ScrapCade OS (ARM)"
BR2_TARGET_GENERIC_GETTY_PORT="tty2"
BR2_ROOTFS_DEVICE_CREATION_DYNAMIC_EUDEV=y
BR2_ROOTFS_OVERLAY="$(BR2_EXTERNAL_TOS_PATH)/board/common/rootfs-overlay $(BR2_EXTERNAL_TOS_PATH)/board/arm64/rootfs-overlay"
BR2_TARGET_ROOTFS_SQUASHFS=y
BR2_TARGET_ROOTFS_SQUASHFS4_ZSTD=y
# BR2_TARGET_ROOTFS_TAR is not set
```

As 14 descrições de placa:
- Pi 4: `bcm2711-rpi-4-a`, `bcm2711-rpi-4-b`, `bcm2711-rpi-400`, `bcm2711-rpi-cm4-io`, `bcm2711-rpi-cm4` e
  `bcm2711-rpi-cm4s`.
- Pi 5: `bcm2712-d-rpi-5-b`, `bcm2712-rpi-5-b`, `bcm2712-rpi-500`, `bcm2712-rpi-cm5-cm4io`, `bcm2712-rpi-cm5-cm5io`,
  `bcm2712-rpi-cm5l-cm4io`, `bcm2712-rpi-cm5l-cm5io` e `bcm2712d0-rpi-5-b`.

`external/board/arm64/linux-arm64.fragment`. Tudo embutido no núcleo, porque o initrd não carrega módulos:

```
CONFIG_SQUASHFS=y
CONFIG_SQUASHFS_ZSTD=y
CONFIG_OVERLAY_FS=y
CONFIG_EXFAT_FS=y
CONFIG_FAT_FS=y
CONFIG_VFAT_FS=y
CONFIG_NLS_CODEPAGE_437=y
CONFIG_NLS_ISO8859_1=y
CONFIG_NLS_UTF8=y
CONFIG_BLK_DEV_SR=y
CONFIG_MMC=y
CONFIG_MMC_BLOCK=y
CONFIG_MMC_SDHCI=y
CONFIG_MMC_SDHCI_PLTFM=y
CONFIG_MMC_SDHCI_IPROC=y
CONFIG_MMC_SDHCI_BRCMSTB=y
CONFIG_MMC_BCM2835=y
CONFIG_USB_STORAGE=y
CONFIG_USB_UAS=y
CONFIG_BLK_DEV_NVME=y
CONFIG_PCIE_BRCMSTB=y
CONFIG_MFD_RP1=y
CONFIG_USB_XHCI_HCD=y
CONFIG_USB_XHCI_PCI=y
CONFIG_USB_XHCI_PLATFORM=y
CONFIG_USB_DWC3=y
CONFIG_DRM=y
CONFIG_DRM_VC4=y
CONFIG_DRM_FBDEV_EMULATION=y
CONFIG_FRAMEBUFFER_CONSOLE=y
CONFIG_LOGO=y
CONFIG_LOGO_LINUX_CLUT224=y
CONFIG_SND=y
CONFIG_SND_SOC=y
CONFIG_PCI_HOST_GENERIC=y
CONFIG_VIRTIO_PCI=y
CONFIG_VIRTIO_BLK=y
CONFIG_VIRTIO_NET=y
CONFIG_DRM_VIRTIO_GPU=y
CONFIG_SERIAL_AMBA_PL011=y
CONFIG_SERIAL_AMBA_PL011_CONSOLE=y
CONFIG_RTC_DRV_PL031=y
CONFIG_GPIO_PL061=y
CONFIG_KEYBOARD_GPIO=y
CONFIG_WATCHDOG=y
# CONFIG_WATCHDOG_NOWAYOUT is not set
CONFIG_BCM2835_WDT=y
CONFIG_I6300ESB_WDT=y
```

Notas sobre o fragmento:
- O `DRM_VC4` embutido mostra a logo cedo. Ele pede o som embutido, porque leva o som pelo HDMI.
- A parte do virtio, do PL011, do PL031 e do PL061 é a da máquina virtual. O PL061 com o `gpio-keys` é o botão de
  energia dela.
- Opção com nome errado para a compilação pelo `conferir-nucleo.py`. Nesse caso, corrija o nome pelo Kconfig do
  rpi-6.18.y.

No `external/external.mk`:
- `TOS_CONFERIR_NUCLEO` ganha `$(if $(BR2_aarch64),--arch arm64)`, e `TOS_LINUX_LOGO` aponta para
  `board/common/logo_scrapcade_clut224.ppm`.
- Novo gancho `LINUX_POST_INSTALL_IMAGES_HOOKS`, só com `BR2_aarch64`: roda `dtbs` no núcleo e copia `overlay_map.dtb`,
  `vc4-kms-v3d-pi4.dtbo` e `vc4-kms-v3d-pi5.dtbo` de `arch/arm64/boot/dts/overlays/` para `$(BINARIES_DIR)/overlays/`.

Gere o `linux-usb.fragment`. O código do núcleo precisa ser limpo, extraído do zero numa pasta minha:

```bash
mkdir -p ~/v026/fonte-rpi && tar -xzf buildroot/dl/linux/linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1.tar.gz -C ~/v026/fonte-rpi
PATH=$PWD/output/x86_64/host/bin:$PATH python3 scripts/gerar-drivers.py --alvo arm64 \
  --fonte ~/v026/fonte-rpi/linux-81aa0c6139463dd22ed1c9b1c7a70016fc2412b1 \
  --arch-config "$RASCUNHO/drv/k618/arch-618.config" \
  --nosso external/board/arm64/linux-arm64.fragment --saida external/board/arm64/linux-usb.fragment
```

A configuração do Arch é a mesma da v0.25 (Linux/x86 6.18.68). Se o arquivo não existir mais, use o `config` do pacote
`linux-lts` do Arch numa versão 6.18, como no plano da v0.25: é texto, e ler não precisa de ok.

- [ ] **Step 6: Compilar e conferir**

Run: `bash build-arm64.sh` (em segundo plano), depois:

```bash
ls output/arm64/images/Image output/arm64/images/*.dtb output/arm64/images/overlays/ | wc -l
grep -c -E '^CONFIG_(SQUASHFS|OVERLAY_FS|EXFAT_FS|BLK_DEV_SR|MMC_SDHCI_IPROC|MMC_SDHCI_BRCMSTB|USB_STORAGE|BLK_DEV_NVME|DRM_VC4|BCM2835_WDT|I6300ESB_WDT)=y' output/arm64/build/linux-*/.config
grep 'WATCHDOG_NOWAYOUT' output/arm64/build/linux-*/.config
```

Expected:
- 18 caminhos: `Image`, 14 descrições e 3 arquivos em `overlays/`;
- 11 opções;
- `# CONFIG_WATCHDOG_NOWAYOUT is not set`;
- o `conferir-nucleo.py` passou dentro da compilação.

- [ ] **Step 7: Commit**

```bash
git add external/configs/tos_arm64_defconfig external/board/arm64 build-arm64.sh scripts/gerar-drivers.py tests/teste-gerar-drivers.py external/board/common/conferir-nucleo.py tests/teste-nucleo.py external/external.mk
git commit -m "feat(arm): núcleo do Raspberry 6.18 com o que o init usa embutido" -- external/configs/tos_arm64_defconfig external/board/arm64 build-arm64.sh scripts/gerar-drivers.py tests/teste-gerar-drivers.py external/board/common/conferir-nucleo.py tests/teste-nucleo.py external/external.mk
```

---

### Task 7: O sistema ARM, com vídeo, som, rede e os núcleos leves

**Files:**
- Modify: `external/configs/tos_arm64_defconfig`, a parte dos programas
- Create: `external/board/arm64/post-build.sh` (755)
- Create: `external/package/tos-rpi-partida/Config.in`, `tos-rpi-partida.mk` e `tos-rpi-partida.hash`
- Modify: `external/package/retroarch/retroarch.mk`
- Modify: `external/package/syncthing-bin/syncthing-bin.mk` e `syncthing-bin.hash`
- Modify: `external/board/common/post-build.sh` (`--arch arm64`)
- Modify: `external/board/common/escolher-firmware.py` e `tests/teste-firmware.py`

**Interfaces:**
- Produces:
  - `output/arm64/images/rootfs.squashfs` com o menu, o RetroArch em GLES e os núcleos que compilam sem mudança.
  - `images/rpi-partida/{start4.elf,fixup4.dat,LICENCE.broadcom}`, do pacote `tos-rpi-partida`. Os arquivos saem de
    `https://raw.githubusercontent.com/raspberrypi/firmware/12de368723b8825d0b06e2227ada0fa5680b55b0/boot/` e são
    instalados só em `images`.
  - `/usr/share/tos/hora-da-compilacao`, só no ARM: os segundos desde 1970 da data do BUILD_ID, que a Task 4 usa.
  - `escolher-firmware.py --arch arm64`:
    - as regras `-32` não valem;
    - a marca nova `-arm` tira o arquivo só no ARM;
    - os arquivos de outros pacotes continuam intocados, como hoje (o Wi-Fi e o Bluetooth do Pi vêm de outro pacote).
- Consumes: `tos-tentativa` (Task 3), `S03relogio` (Task 4) e o núcleo (Task 6).

- [ ] **Step 1: Teste que falha no `escolher-firmware.py`**

```
arm64_32_nao_tira: regra "-32" com --arch arm64 -> o arquivo fica
arm64_tira_arm:    regra "-arm" com --arch arm64 -> o arquivo sai
pc_ignora_arm:     regra "-arm" com --arch x86_64 e com i686 -> o arquivo fica
```

Run: `python3 tests/teste-firmware.py`

Expected: FAIL nos três.

- [ ] **Step 2: Escrever e ver passar**

Run: `python3 tests/teste-firmware.py` e `python3 tests/conferir-firmware.py`

Expected: saída 0.

- [ ] **Step 3: O RetroArch com OpenGL ES quando não há OpenGL de PC**

No `retroarch.mk`:
- Com `BR2_PACKAGE_HAS_LIBGL`: a dependência `libgl` e as opções de hoje.
- Sem ela: `libgles` e `--enable-opengles --enable-opengles3 --enable-opengles3_1 --disable-opengl1
  --disable-opengl_core`, no lugar de `--disable-opengles` e `--enable-opengl`. Confira os nomes em
  `qb/config.params.sh` da v1.22.2.
- O `video_driver = "gl"` do `retroarch.cfg` serve para os dois.

Run: o `printvars` de `RETROARCH_DEPENDENCIES` e `RETROARCH_CONF_OPTS` no PC de 64 e no de 32.

Expected: as mesmas palavras de antes da mudança.

- [ ] **Step 4: Os pacotes do Pi**

- O `tos-rpi-partida` baixa os três arquivos (só depois do ok da Task 6). Antes de gravar o `.hash`, confira que o
  `git hash-object` de cada um é igual ao `sha` que a API do GitHub dá para o mesmo caminho no commit `12de368`:
  `gh api repos/raspberrypi/firmware/contents/boot/start4.elf?ref=12de368723b8825d0b06e2227ada0fa5680b55b0 --jq .sha`.
  Os tamanhos são 2.235.008, 5.366 e 1.594 bytes. Depois grave os sha256.
- Syncthing: no `BR2_aarch64`, o arquivo `syncthing-linux-arm64-v2.1.7.tar.gz`, com sha256
  `48e456690cd2b97e7d26b02b5ac35f62a3b36172267b144cfeaf02c993ab955c`, tirado do `sha256sum.txt.asc` assinado.

- [ ] **Step 5: A receita dos programas**

Ligar:
- O mesmo do PC: connman com Wi-Fi, BlueZ e o hid2hci, PipeWire, WirePlumber, `alsa-ucm-conf`, Samba, Dropbear,
  chrony, Python e o resto do PortMaster, o menu e o tos-video.
- Todos os `BR2_PACKAGE_LIBRETRO_*` da receita do PC de 64 bits, menos os dez da Task 8, que entram lá.
  - Um núcleo que pede OpenGL de PC ganha a opção de OpenGL ES do próprio projeto, ou a de desenho pelo processador.
  - Se nenhuma existir, ou se ele não compilar no ARM, sai da receita ARM e o usuário é avisado na hora.
- `BR2_PACKAGE_MESA3D=y`, `BR2_PACKAGE_MESA3D_LLVM=y`, os Gallium `V3D`, `VC4` e `LLVMPIPE`, `GBM`, `OPENGL_EGL` e
  `OPENGL_ES`.
- `BR2_PACKAGE_SDL2_KMSDRM=y` e `BR2_PACKAGE_SDL2_OPENGLES=y`.
- `BR2_PACKAGE_BRCMFMAC_SDIO_FIRMWARE_RPI=y`, com `_BT=y` e `_WIFI=y`.
- Os núcleos leves do 32 bits que o "Fraco" usa: `BR2_PACKAGE_LIBRETRO_FCEUMM=y` e
  `BR2_PACKAGE_LIBRETRO_SNES9X2010=y`. O gpSP entra na Task 8, com o recompilador.
- `BR2_PACKAGE_TOS_TENTATIVA=y` e `BR2_PACKAGE_TOS_RPI_PARTIDA=y`.
- `BR2_ROOTFS_POST_BUILD_SCRIPT="$(BR2_EXTERNAL_TOS_PATH)/board/arm64/post-build.sh"`.

Fora:
- GRUB, syslinux, memtest, efibootmgr, xorriso e os microcódigos.
- `sof-bin`, X, `xinit`, o driver libinput do X, GLX, `libepoxy` e os drivers Vulkan.
- `xemu-bin`, `rpcs3-bin`, `host-rustc` e os drivers Mesa de PC.

Antes de tirar um pacote: `git grep` dos programas dele em `external/board/common/rootfs-overlay` e em
`external/package/scrapcade`. O que for usado fora de caminho só de PC fica.

O `post-build.sh` do ARM, nesta ordem:
1. chama o comum, que agora passa `--arch arm64` quando acha `BR2_aarch64=y`;
2. põe `::shutdown:/usr/sbin/tos-tentativa` como última linha de desligamento do inittab, se ainda não estiver lá;
3. grava `usr/share/tos/hora-da-compilacao`;
4. para a compilação se algum ELF de `usr/` pede `libGL.so`, `libGLX` ou `libX11`. Para isso, lê o `readelf -d` e
   imprime a lista dos culpados.

- [ ] **Step 6: Conferir o que falta baixar — PARE se aparecer algo fora da tabela**

Run: `make -C buildroot O=$HOME/t-os/output/arm64 show-info > ~/v026/info-arm64.json`, depois liste
os arquivos de código que não estão em `buildroot/dl`.

Expected: só os da tabela aprovada. Qualquer outro vai para o usuário, com nome, tamanho e origem, antes de compilar.

- [ ] **Step 7: Compilar e conferir**

Run: `bash build-arm64.sh <BUILD_ID>` em segundo plano. Leva horas: o LLVM e o Mesa são do zero para o ARM.

Expected:
- a compilação termina com saída 0 e a guarda do OpenGL de PC passou;
- `grep -c -E '^(amd-ucode|intel-ucode|i915|amdgpu|radeon|nvidia|intel)/' output/arm64/images/firmware.txt` dá 0. Se
  não der, a linha da `firmware-lista.txt` que traz esses arquivos ganha a marca `-arm`, com um caso em
  `teste-firmware.py`;
- `output/arm64/target/lib/firmware/brcm/` tem os arquivos `brcmfmac43455-sdio.*` e o `BCM4345C0.hcd`.

- [ ] **Step 8: Commit**

```bash
git add external/configs/tos_arm64_defconfig external/board/arm64/post-build.sh external/package/tos-rpi-partida external/package/retroarch external/package/syncthing-bin external/board/common external/Config.in tests/teste-firmware.py
git commit -m "feat(arm): sistema ARM com o vídeo do Pi, RetroArch em OpenGL ES e os núcleos leves" -- external/configs/tos_arm64_defconfig external/board/arm64/post-build.sh external/package/tos-rpi-partida external/package/retroarch external/package/syncthing-bin external/board/common external/Config.in tests/teste-firmware.py
```

---

### Task 8: Núcleos com recompilador e com OpenGL ES

**Files:**
- Modify, nos `.mk` e `Config.in`: `libretro-pcsx`, `libretro-mupen64plus`, `libretro-melonds`, `libretro-picodrive`,
  `libretro-gpsp`, `libretro-flycast`, `libretro-ppsspp`, `libretro-lrps2`, `libretro-citra`, `libretro-dolphin`,
  `xash3d-fwgs` e `hlsdk-portable`
- Modify: `external/configs/tos_arm64_defconfig`
- Modify: `external/board/common/rootfs-overlay/usr/bin/tos-jogar`, para o Half-Life no ARM

**Interfaces:**
- Produces: cada núcleo tem um gancho de pós-compilação só no `BR2_aarch64`, que para a compilação se o objeto do
  recompilador não existir. É o "a construção confere um por um" do desenho.

  | Núcleo | Opções no ARM | O gancho confere |
  |---|---|---|
  | pcsx | `ARCH=aarch64 DYNAREC=ari64` | `libpcsxcore/new_dynarec/linkage_arm64.o` |
  | mupen64plus-next | `ARCH=aarch64 WITH_DYNAREC=aarch64 FORCE_GLES3=1` | o objeto de `new_dynarec/arm64/linkage_arm64.S` |
  | melonDS | `ARCH=arm64` com o JIT; renderizador OpenGL desligado se pedir OpenGL de PC | `src/ARMJIT_A64/ARMJIT_Compiler.o` |
  | picodrive | `ARCH=aarch64` (liga o `use_sh2drc`) | `cpu/sh2/compiler.o` |
  | gpsp | `ARCH=arm64` | o objeto de `arm/arm64_stub.S` |
  | flycast | `-DUSE_GLES=ON` | o objeto de `core/rec-ARM64/` |
  | ppsspp | `-DUSING_GLES2=ON` | um objeto de `Core/MIPS/ARM64/` |
  | lrps2 | a opção de GLES do CMakeLists dele | um objeto de `pcsx2/arm64/` |
  | citra | a opção de GLES do CMakeLists dele | um objeto de `dynarmic/.../backend/arm64/` |
  | dolphin | a opção de GLES do CMakeLists dele | um objeto de `Source/Core/Core/PowerPC/JitArm64/` |

- `libretro-lrps2`, `libretro-citra` e `libretro-dolphin` passam a `depends on BR2_x86_64 || BR2_aarch64`.
- `xash3d-fwgs` e `hlsdk-portable` usam `--64bits` também no `BR2_aarch64`. O Half-Life no ARM usa o renderizador de
  GLES do xash3d (o `ref_gles3compat`; o nome da opção está no `wscript`). O `tos-jogar` passa `-ref gles3compat`
  quando o cmdline tem `tos.pasta=`.

- [ ] **Step 1: Os ganchos primeiro, com as opções de antes**

Escreva os ganchos de conferência. Ligue os núcleos na receita ARM ainda sem as opções novas.

Run: `bash build-arm64.sh <BUILD_ID>`

Expected: FAIL no gancho do primeiro núcleo, com a mensagem "<núcleo>: sem o recompilador para ARM de 64 bits". É o
teste que falha.

- [ ] **Step 2: As opções do ARM, núcleo por núcleo**

Ponha as opções da tabela. Os nomes de opção de CMake que a tabela não fixa saem do CMakeLists de cada projeto.

Run: `bash build-arm64.sh <BUILD_ID>`

Expected: saída 0, com todos os ganchos passando e a guarda do OpenGL de PC da Task 7 também. Se um núcleo não
compila no ARM depois de uma tentativa honesta: ele sai da receita ARM, o console dele fica "fora" (Task 2, pela
falta do núcleo) e o usuário é avisado na hora.

- [ ] **Step 3: O PC não mudou**

Run:
- o `printvars` das variáveis mexidas em cada `.mk`, no PC de 64 e no de 32;
- `bash build-x86_64.sh` e o manifesto de `output/x86_64/target`.

Expected: as mesmas palavras de antes e um manifesto igual ao do fim da Task 5, a não ser o `os-release`.

- [ ] **Step 4: Commit**

```bash
git add external/package external/configs/tos_arm64_defconfig external/board/common/rootfs-overlay/usr/bin/tos-jogar
git commit -m "feat(arm): núcleos com recompilador para ARM de 64 bits e OpenGL ES" -- external/package external/configs/tos_arm64_defconfig external/board/common/rootfs-overlay/usr/bin/tos-jogar
```

---

### Task 9: O cartão do Raspberry e os arquivos publicados

**Files:**
- Create: `external/board/arm64/rpi/config.txt`, `external/board/arm64/rpi/cmdline.txt` e
  `external/board/arm64/rpi/tos-familia`
- Create: `external/board/arm64/rpi/post-image.sh` (755)
- Create: `tests/conferir-cartao.py`
- Modify: `external/board/common/conferir-tamanho.sh` e `tests/teste-tamanho.sh`
- Modify: `external/configs/tos_arm64_defconfig`, com
  `BR2_ROOTFS_POST_IMAGE_SCRIPT="$(BR2_EXTERNAL_TOS_PATH)/board/arm64/rpi/post-image.sh"`,
  `BR2_PACKAGE_HOST_DOSFSTOOLS=y`, `BR2_PACKAGE_HOST_GENIMAGE=y` e `BR2_PACKAGE_HOST_MTOOLS=y`

**Interfaces:**
- Produces:
  - `images/sdcard.img`: MBR com uma partição tipo 0x0C que começa em 1 MiB e tem 2 GiB, FAT32 com rótulo
    `SCRAPCADE`.
  - `images/scrapcade-os-v<versão>-raspberry-pi.img.xz`.
  - `images/atualizacao/{tos-arm64.squashfs, partida-arm64-rpi.tar.gz, SHA256SUMS-arm64}`.
    - A partida leva `Image`, `initrd.gz`, as 14 descrições, `overlays/`, `cmdline.txt`, `config.txt` (os dois com
      `PASTA` por trocar) e `tos-familia`.
    - O `SHA256SUMS-arm64` lista os dois arquivos acima e a imagem.
  - `python3 tests/conferir-cartao.py <sdcard.img>`: sai com 0 e imprime `cartão ok` se o cartão segue a decisão 5. Se
    não, sai com 1 e diz o que falta.
- Consumes: `montar-initrd.sh` (Task 1), `cartao.sh` (Task 3), `images/rpi-partida/` (Task 7) e o núcleo (Task 6).

Modelo `config.txt`, que o post-image completa com comentário até 512 bytes:

```
# ScrapCade OS: partida do Raspberry Pi. A pasta da versao em uso vem no os_prefix.
arm_64bit=1
os_prefix=PASTA/
kernel=Image
initramfs initrd.gz followkernel
disable_splash=1
disable_overscan=1
disable_fw_kms_setup=1
[pi4]
dtoverlay=vc4-kms-v3d-pi4
[pi5]
dtoverlay=vc4-kms-v3d-pi5
[all]
```

Sobre o modelo:
- Sem `dtparam=audio=on`, o som sai só pelo HDMI.
- O `disable_fw_kms_setup=1` deixa a escolha do modo de tela para o menu (Task 11).

Modelo `cmdline.txt`, uma linha só:

```
console=tty1 quiet loglevel=3 fbcon=logo-pos:center fbcon=logo-count:1 vt.global_cursor_default=0 tos.pasta=PASTA
```

- [ ] **Step 1: O conferidor do cartão, falhando**

`tests/conferir-cartao.py` confere:
- a tabela e o rótulo, lidos com `mdir` e `mtype` em `@@1048576`;
- `config.txt` com 512 bytes, `os_prefix=a/`, a linha `initramfs` e sem `auto_initramfs`;
- `start4.elf`, `fixup4.dat` e `LICENCE.broadcom` na raiz;
- em `a/`: `tos.squashfs`, `Image`, `initrd.gz`, as 14 descrições, os 3 de `overlays/`, `cmdline.txt` com
  `tos.pasta=a`, `config.txt` igual ao da raiz, `tos-familia` = `rpi` e `tos-completa` com o BUILD_ID;
- nenhuma pasta `b/` e nenhum `tryboot.txt`.

Run: `python3 tests/conferir-cartao.py output/arm64/images/sdcard.img`

Expected: FAIL, porque o arquivo ainda não existe.

- [ ] **Step 2: O limite de tamanho do ARM, falhando**

`tests/teste-tamanho.sh` ganha os casos `arm64` com 949.999.999 bytes, que passa, e com 950.000.001, que falha.
- O limite é a soma de `tos-arm64.squashfs` e `partida-arm64-*.tar.gz` em `images/atualizacao/`.
- O script reconhece a pasta do ARM pelo nome `tos-arm64.squashfs`. Os casos do PC não mudam.
- Duas pastas nesse limite, com a partida descompactada, ainda cabem nos 2 GB da FAT.

Run: `sh tests/teste-tamanho.sh`

Expected: FAIL nos casos novos.

- [ ] **Step 3: O post-image e o limite**

O `post-image.sh`, nesta ordem:
1. initrd com `sh ../../common/montar-initrd.sh "$TARGET_DIR" "$BINARIES_DIR/initrd.gz" <caminho do cartao.sh>`;
2. a pasta `a/` montada numa pasta de trabalho, com `PASTA` trocado por `a` e o `config.txt` com 512 bytes;
3. a raiz com o `config.txt` e os três arquivos de `rpi-partida`;
4. a FAT32 com `mkfs.fat -F 32 -n SCRAPCADE` e `mcopy -s`;
5. o MBR pelo `genimage`;
6. o `xz -T0 -6` da imagem;
7. a pasta `atualizacao/`;
8. `sh ../../common/conferir-tamanho.sh <pasta de atualizacao>` e `python3 .../tests/conferir-cartao.py`. Um erro
   aqui para a compilação.

Run: `sh tests/teste-tamanho.sh`, `bash build-arm64.sh <BUILD_ID>` e
`python3 tests/conferir-cartao.py output/arm64/images/sdcard.img`

Expected: saída 0 nos três, e `cartão ok`.

- [ ] **Step 4: Commit**

```bash
git add external/board/arm64/rpi tests/conferir-cartao.py external/board/common/conferir-tamanho.sh tests/teste-tamanho.sh external/configs/tos_arm64_defconfig .github/workflows/verificar.yml
git commit -m "feat(arm): cartão do Raspberry e arquivos da atualização" -- external/board/arm64/rpi tests/conferir-cartao.py external/board/common/conferir-tamanho.sh tests/teste-tamanho.sh external/configs/tos_arm64_defconfig .github/workflows/verificar.yml
```

---

### Task 10: A bateria ARM na máquina virtual

**Files:**
- Create: `tests/testar-arm64.sh` (755) e `tests/referencias-arm64/*.png`
- Modify: `external/package/scrapcade/S99scrapcade`, para aceitar `scrapcade-parado` também no `/proc/cmdline`

**Interfaces:**
- Produces: `bash tests/testar-arm64.sh [--referencias]`. A meta é 60 minutos. No fim grava `teste/aprovado-arm64`
  com o BUILD_ID.
- O teste faz o papel do firmware, a cada ligada:
  - Lê `config.txt`, ou `tryboot.txt` quando o registro serial da ligada anterior tem
    `reboot: Restarting system with command '0 tryboot'`.
  - Pelo `os_prefix`, tira `Image`, `initrd.gz` e `cmdline.txt` com `mcopy` em `@@1048576`.
  - Na tentativa, junta `tos.tentativa=1` ao cmdline.
- A linha do QEMU:

```
qemu-system-aarch64 -M virt -cpu cortex-a72 -smp 4 -m 2048 -accel tcg,thread=multi
  -kernel <Image> -initrd <initrd.gz> -append "<cmdline.txt> console=ttyAMA0 scrapcade-parado [tos.tentativa=1]"
  -drive file=teste/arm64.img,format=raw,if=none,id=d -device virtio-blk-pci,drive=d
  -device virtio-gpu-pci,xres=1280,yres=720 -device i6300esb -device qemu-xhci -device usb-kbd
  -nic user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:18082-:8080
  -serial file:teste/arm64-serial-<n>.log -display none -monitor stdio -no-reboot
```

- Consumes: tudo das Tasks 2 a 9, `tests/disco-falso.py` e `tests/conferir.py`.

- [ ] **Step 1: Instalar a máquina virtual ARM (já no ok da Task 6)**

Run: `wsl -d Ubuntu-24.04 -u root -- apt-get install -y --no-install-recommends qemu-system-arm`, depois
`qemu-system-aarch64 --version`.

Expected: a versão 8.2.2+ds-0ubuntu1.20.

- [ ] **Step 2: O `S99scrapcade` aceitar a marca pelo cmdline**

Junto da linha de hoje, que lê o número de série do DMI:
`grep -qsw scrapcade-parado /proc/cmdline && export SCRAPCADE_PARADO=1`.

- [ ] **Step 3: Escrever a bateria, etapa por etapa**

O disco de teste:
- é uma cópia esparsa de `output/arm64/images/sdcard.img` em `teste/arm64.img`, aumentada para 8 GiB com `truncate`;
- recebe `tos-servidor-teste` (o endereço `http://10.0.2.2:18099`) com `mcopy`.

Etapas:

```
primeiro_boot:     o menu bate com referencias-arm64/menu.png; a SCRAP-DADOS aparece na página (18082)
pagina:            a página responde e o Registros/diagnostico.txt tem "== aparelho:"
jogo_leve:         o mesmo jogo leve da bateria do PC abre e fecha, e o menu volta
disco_ps1:         tests/disco-falso.py teste/ps1.iso psx, ligado como "-device usb-bot,id=b
                   -device scsi-cd,bus=b.0,drive=cd" -> a tela do disco bate com a referência
botao_energia:     "system_powerdown" no monitor -> no menu, as opções de energia (referência); jogando, o jogo fecha
atualizacao_boa:   o servidor falso na 18099 serve a "versão seguinte" (o squashfs refeito com o BUILD_ID + 1 pelo
                   mksquashfs de output/arm64/host/bin) -> atualizar, reiniciar, a linha de tryboot no registro, o
                   boot pela b/, o menu, e 15 s depois o config.txt com os_prefix=b/ e sem tryboot.txt
voltar_anterior:   y: versão anterior -> tentativa pela a/ -> confirmada -> config.txt com os_prefix=a/
nucleo_que_trava:  partida com o Image trocado por lixo -> 60 s sem nada no registro serial, o teste mata o QEMU
                   (a falta de luz) -> o boot pelo config.txt, o aviso "voltou" (referência) e b/tos-falhou
sistema_sem_menu:  squashfs com o /usr/bin/scrapcade trocado por "sleep 100000" -> o QEMU sai sozinho pelo vigia,
                   sem a linha de tryboot, antes de prazo + 30 s -> boot pelo config.txt e o aviso "voltou"
squashfs_quebrado: squashfs cortado ao meio, com o hash certo no SHA256SUMS-arm64 -> o init faz reboot -f -> volta
luz_no_download:   o QEMU morto no meio do download -> ao ligar, a/ inteira; a tela de atualização oferece a versão
hash_errado:       SHA256SUMS-arm64 errado -> mensagem de erro; config.txt e a/ iguais
tela_4k:           virtio-gpu-pci com xres=3840,yres=2160 -> o screendump do menu tem 1920x1080
```

- [ ] **Step 4: Primeira rodada e as telas para o usuário**

Run: `bash tests/testar-arm64.sh --referencias`, em segundo plano.

Expected: todas as etapas passam, menos a comparação de fotos, que ainda não tem referência. As fotos ficam em
`teste/arm64-telas/`.

Mostre ao usuário as fotos que diferem das do PC: o painel Sistema sem "Instalar" e sem "Suspender", "Aparelho:", as
opções de energia sem "Suspender", as três telas da atualização e o aviso de "voltou". Só com a aprovação dele elas
viram `tests/referencias-arm64/`.

- [ ] **Step 5: Rodada que aprova**

Run: `bash tests/testar-arm64.sh`

Expected: saída 0, `teste/aprovado-arm64` igual ao BUILD_ID e menos de 60 minutos. Se passar muito disso, corte as
etapas da atualização que repetem caminhos já cobertos pelo `teste-atualizar-arm.sh`, e diga quais cortou.

- [ ] **Step 6: A máquina virtual do PC depois da atualização do QEMU**

Run: `BIOS_DO_USUARIO=/mnt/h/Backup_ScrapCade_pendrive_2026-11-18/bios bash tests/testar.sh`

Expected: passa no QEMU .20.

- [ ] **Step 7: Commit**

```bash
git add tests/testar-arm64.sh tests/referencias-arm64 external/package/scrapcade/S99scrapcade
git commit -m "test(arm): bateria na máquina virtual ARM, com o teste fazendo o papel do firmware" -- tests/testar-arm64.sh tests/referencias-arm64 external/package/scrapcade/S99scrapcade
```

---

### Task 11: Detalhes do aparelho (diagnóstico, botão, PortMaster e 1080p)

**Files:**
- Modify: `external/board/common/rootfs-overlay/etc/init.d/S98diagnostico` e `tests/teste-diagnostico.py`
- Modify: `external/board/common/rootfs-overlay/usr/bin/tos-botao-energia`
- Create: `tests/teste-botao.sh`
- Modify: o `control.txt` do PortMaster no pacote `scrapcade`
- Create: `tests/teste-portmaster.sh`
- Modify: `external/package/scrapcade/src/aparelho.h`, `scrapcade.cpp` e `tests/miniaturas/teste_aparelho.cpp`
- Modify: `external/board/common/rootfs-overlay/usr/bin/tos-jogar`

**Interfaces:**
- Produces:
  - `S98diagnostico` no ARM:
    - `== aparelho: <modelo>`;
    - `== processador: <núcleos> núcleos <nome> de <GHz> GHz`;
    - `== firmware da placa: <AAAA-MM-DD> (<versão>)`, tirado de `chosen/bootloader/build-timestamp` (u32) e de
      `chosen/bootloader/version`.
    - No PC, as linhas de hoje.
  - `tos-botao-energia` com o evento `energia` no ARM:
    - com o jogo aberto, fecha o jogo como o `tos-sair-combo`;
    - com só o menu, manda SIGUSR1 ao menu;
    - sem o menu, não faz nada. O ARM nunca suspende.
    - No PC, o de hoje.
  - PortMaster: `param_device="$(uname -m)"`, o mesmo `uname -m` no nome dos ajudantes e no
    `libinterpose.${DEVICE_ARCH}.so`. No PC, continua dando `x86_64`.
  - Modo de tela:

    ```cpp
    struct Modo { int w, h; double hz; };
    int Aparelho::escolherModo(const std::vector<Modo> &modos);  // índice, ou -1 para ficar no do monitor
    ```

    - O maior em área entre os de até 1920x1080; no empate, o mais perto de 60 Hz.
    - No ARM, o menu abre com `SDL_WINDOW_FULLSCREEN` e `SDL_SetWindowDisplayMode` no modo escolhido.
    - O menu grava `/tmp/tos-modo` como `"<w> <h>"`.
    - O `tos-jogar` passa `video_fullscreen_x`/`video_fullscreen_y` ao RetroArch e `-width`/`-height` ao xash3d.
    - No PC, `SDL_WINDOW_FULLSCREEN_DESKTOP` como hoje.
- Consumes: `Aparelho::ler` (Task 2).

- [ ] **Step 1: Testes que falham**

```
teste_aparelho.cpp, escolherModo:
  tv_4k:        3840x2160@60, 1920x1080@60, 1920x1080@50, 1280x720@60 -> 1920x1080@60
  monitor_sxga: 1280x1024@60, 1024x768@60 -> 1280x1024@60
  hz_proximo:   1920x1080@59.94, 1920x1080@60, 1920x1080@30 -> o de 60
  so_4k:        3840x2160@60 -> -1
teste-diagnostico.py:  exemplo de Pi 5 (o número de série zerado) -> as três linhas acima; exemplo de PC -> as de hoje
teste-botao.sh:  ARM com o jogo aberto -> tos-sair-combo; ARM só com o menu -> SIGUSR1; ARM sem o menu -> nada,
                 tos-suspender nunca chamado; PC -> o de hoje
teste-portmaster.sh: uname falso aarch64 -> DEVICE_ARCH=aarch64 e param_device=aarch64; x86_64 -> o de hoje
```

Run: `bash tests/miniaturas/rodar.sh`, `python3 tests/teste-diagnostico.py`, `sh tests/teste-botao.sh` e
`sh tests/teste-portmaster.sh`

Expected: FAIL nos casos novos.

- [ ] **Step 2: Escrever e ver passar**

Run: os mesmos quatro comandos.

Expected: saída 0.

- [ ] **Step 3: Na máquina virtual**

Run: `bash build-arm64.sh <BUILD_ID>` e `bash tests/testar-arm64.sh`

Expected: as etapas `tela_4k` e `botao_energia` passam, e a bateria inteira aprova.

- [ ] **Step 4: Commit**

```bash
git add external/board/common/rootfs-overlay external/package/scrapcade tests/teste-diagnostico.py tests/teste-botao.sh tests/teste-portmaster.sh tests/miniaturas/teste_aparelho.cpp .github/workflows/verificar.yml
git commit -m "feat(arm): diagnóstico da placa, botão de energia, PortMaster e menu em 1080p" -- external/board/common/rootfs-overlay external/package/scrapcade tests/teste-diagnostico.py tests/teste-botao.sh tests/teste-portmaster.sh tests/miniaturas/teste_aparelho.cpp .github/workflows/verificar.yml
```

---

### Task 12: Publicação com o conjunto ARM

**Files:**
- Modify: `scripts/publicar-versao.ps1`

**Interfaces:**
- Produces: `publicar-versao.ps1` com duas opções novas:
  - `-SemArm`: publica sem o conjunto ARM, sem conferir `teste/aprovado-arm64`.
  - `-Ensaio`: imprime a lista de arquivos e o comando do `gh` sem rodar nada.
  - Por padrão:
    - exige `teste/aprovado-arm64` igual ao BUILD_ID;
    - junta aos 11 arquivos de hoje `tos-arm64.squashfs`, `partida-arm64-rpi.tar.gz`, `SHA256SUMS-arm64` (de
      `output/arm64/images/atualizacao/`) e `scrapcade-os-v<versão>-raspberry-pi.img.xz`.
  - O BUILD_ID é o mesmo das três compilações.

- [ ] **Step 1: Ver o ensaio falhar**

Run: `powershell -File scripts/publicar-versao.ps1 -Ensaio`, com a versão de hoje.

Expected: FAIL, porque o parâmetro `-Ensaio` não existe.

- [ ] **Step 2: Escrever e conferir**

Salve o `.ps1` em UTF-8 com BOM, porque tem acento.

Run: `-Ensaio` sem `teste/aprovado-arm64`, depois `-Ensaio -SemArm`, depois `-Ensaio` com ele.

Expected:
- sem o arquivo: para com "falta a bateria do ARM";
- com `-SemArm`: os 11 arquivos de hoje;
- com o arquivo: 15 arquivos.

- [ ] **Step 3: Commit**

```bash
git commit -m "feat(publicacao): conjunto ARM na publicação, com -SemArm e -Ensaio" -- scripts/publicar-versao.ps1
```

---

### Task 13: Medição no Pi 5 do usuário

**Files:**
- Modify: `external/package/scrapcade/src/aparelho.h` e `tests/miniaturas/teste_aparelho.cpp`, com as listas pela
  medição
- Create: `docs/medicoes/2026-pi5.md`, com a tabela de velocidades. O nome do jogo aparece; o arquivo, nunca.

**Interfaces:**
- Produces: as listas finais de pesados e de fora do ARM, e a tabela de velocidades que a Task 14 põe no site e no
  `DETALHES.md`.

- [ ] **Step 1: O cartão e o que o usuário confere**

Uma compilação candidata, com a bateria ARM aprovada, vai para `entrega/` como `.img.xz`. O usuário grava e confere:
- ligar pelo cartão e por USB, com a logo e sem texto;
- imagem e som pelo HDMI;
- Wi-Fi e rede por cabo;
- controle USB e controle Bluetooth;
- o botão de energia no menu e jogando;
- o cooler ligando sozinho.

A linha `== firmware da placa:` do diagnóstico fica anotada.

- [ ] **Step 2: A conexão pela rede**

Antes, eu crio a pasta da conexão: `mkdir -p -m 700 ~/.ssh`. O usuário liga o SSH no painel e roda, num
terminal do WSL, com a senha dele:

```bash
ssh -M -S ~/.ssh/scrapcade-pi -o ControlPersist=8h -fN root@<ip do Pi>
```

- Daqui, só `ssh -S ~/.ssh/scrapcade-pi root@<ip> ...`. Depois de cada reinício do Pi, ele abre de novo.
- Os registros vêm pela página do Pi, na porta 8080, como na máquina virtual.

- [ ] **Step 3: Medir**

Para cada console da tabela do desenho, com os jogos do usuário que estão no cartão:
- três rodadas por jogo, sem mais nada rodando, com `video_vsync = false`, `audio_sync = false` e `--max-frames=7200`;
- velocidade = (7200 / quadros por segundo do núcleo) / tempo em segundos;
- uma rodada de 2 minutos com som, sem `underrun` nem `xrun` no registro detalhado;
- durante as rodadas: `scaling_cur_freq` no máximo, temperatura abaixo de 80 °C e o `get_throttled` do firmware
  em 0. Rodada com o processador reduzido não vale;
- a temperatura depois de 10 minutos do jogo mais pesado.

- [ ] **Step 4: As atualizações quebradas no Pi de verdade**

Pelo servidor falso numa porta do PC: um núcleo que trava cedo, um sistema que não chega ao menu e a tomada tirada no
meio.

Expected: o Pi volta sozinho, ou volta depois de o usuário tirar da tomada, e o aviso aparece.

- [ ] **Step 5: As listas pela regra**

- PS2, GameCube, Wii e 3DS: algum jogo a 95% ou mais por 2 minutos, sem falha no som?
  - Todos os jogos testados: entra sem aviso.
  - Parte deles: entra com aviso de pesado.
  - Nenhum: o console vai para a lista de fora do ARM.
- Saturn: o aviso no Pi 5 segue a medição.
- A cópia para o Cortex-A76: compile, numa pasta de saída minha, o núcleo pesado que não chegou a 100% com
  `-mcpu=cortex-a76` e meça. Só com 10% a mais ela entra, num pacote irmão escolhido pelo `tos-jogar` pela parte 0xd0b.
- Teste primeiro: os casos `pesado_pi5` e `fora_arm` do `teste_aparelho.cpp` mudam para o resultado e falham. Depois
  mude o `aparelho.h` e veja passar.

Run: `bash tests/miniaturas/rodar.sh`

Expected: saída 0.

- [ ] **Step 6: Commit**

```bash
git add external/package/scrapcade/src/aparelho.h tests/miniaturas/teste_aparelho.cpp docs/medicoes/2026-pi5.md
git commit -m "feat(arm): consoles pesados e fora pelo que o Pi 5 mediu" -- external/package/scrapcade/src/aparelho.h tests/miniaturas/teste_aparelho.cpp docs/medicoes/2026-pi5.md
```

---

### Task 14: Versão 0.26.0-beta: compilações finais, baterias, documentos e site

**Files:**
- Modify: `VERSION`, `CHANGELOG.md`, `README.md` (os 6 blocos), `docs/DETALHES.md`, `docs/ROTEIRO.md`,
  `tests/dados/cobertura-anterior.txt` e `site/` (PT e EN)

**Interfaces:**
- Consumes: as três baterias aprovadas com o mesmo BUILD_ID e a tabela da Task 13.

- [ ] **Step 1: Compilar as três com o mesmo BUILD_ID e rodar as baterias**

Run, uma de cada vez:
- `bash build-x86_64.sh`, `bash build-i686.sh <ID>` e `bash build-arm64.sh <ID>`;
- `BIOS_DO_USUARIO=/mnt/h/Backup_ScrapCade_pendrive_2026-11-18/bios bash tests/testar.sh`;
- `bash tests/testar-32.sh`;
- `bash tests/testar-arm64.sh`.

Expected:
- `teste/aprovado`, `teste/aprovado-32` e `teste/aprovado-arm64` iguais ao `<ID>`;
- as telas do PC iguais às referências de antes;
- o tamanho das imagens de PC sem crescer mais que o de uma versão comum.

- [ ] **Step 2: Os documentos e o site**

- README: a versão ARM nos 6 blocos. Grava com o Raspberry Pi Imager ou o balenaEtcher, num cartão SD, pen drive ou
  SSD de 4 GB ou mais.
- DETALHES: a tabela de consoles do ARM com as velocidades da Task 13.
- ROTEIRO: a v0.26 feita e a próxima. Também a regra do desenho: o teste no Pi 5 é obrigatório na primeira versão e
  sempre que mudarem núcleo, vídeo ou emulador pesado; nas outras, basta a máquina virtual.
- CHANGELOG: a seção da v0.26.0-beta, que o CI confere.
- Site:
  - O botão do Raspberry Pi é um bloco novo: mostre a prévia ao usuário antes. "Raspberry Pi" vai só como texto.
  - Como atualizar o firmware da placa pelo Raspberry Pi Imager.
  - "Pi 4: ninguém testou ainda".
  - As linhas Testado, Deve funcionar e Não funciona, no README (linhas 63 a 65) e no DETALHES (94 a 96).
  - O `data-versao` e a linha 139.
- Nenhum detalhe do PC do usuário e nenhuma marca ou modelo além do "Raspberry Pi".

- [ ] **Step 3: O commit da versão**

O commit `chore(release): v0.26.0-beta` leva os arquivos do Step 2 e a linha "Baterias aprovadas: 64 bits, 32 bits e
ARM (<ID>)".

- [ ] **Step 4: Pedir o ok de publicar — PARE AQUI**

Depois do sim:
- `scripts/publicar-versao.ps1` como Latest, pelo `main` por cherry-pick no `git worktree` `~/t-os-main`;
- `cp --sparse=always output/x86_64/images/disk.img teste/anterior.img`;
- a cópia equivalente do cartão ARM para `teste/anterior-arm64.img`.
