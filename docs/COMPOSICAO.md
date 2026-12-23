# Do que o ScrapCade é feito

Visão geral de cada peça do ScrapCade, com versão e função, e pontos para pesquisar melhorias.
Estado de novembro de 2026.

O sistema é montado em camadas: construção → boot → kernel → sistema base → gráficos e som → ScrapCade → emuladores (com o X só para o Xbox e o PS3).

---

## 1. Ferramentas de construção (ficam no PC, não vão para o sistema)

| Peça | Versão | Para que serve |
|---|---|---|
| **Buildroot** | 2026.02.3 (LTS) | Baixa o código-fonte e compila tudo |
| **Compilador Bootlin** | GCC 14.3.0, glibc | Compila os programas para x86_64 e i686 |
| **WSL2 + Ubuntu** | 24.04 | Linux dentro do Windows onde a compilação roda |
| **genimage** | — | Monta o `disk.img` com as partições |
| **xorriso** | 1.5.4 | Monta o `.iso` |
| **QEMU + OVMF/SeaBIOS** | — | PC virtual para testar UEFI e BIOS antigo |

Arquivos principais do repositório:

- `external/configs/tos_x86_64_defconfig` e `tos_i686_defconfig`: o que entra no sistema de 64 e de 32 bits.
- `external/board/x86_64/`: boot, kernel e montagem das imagens.
- `external/board/common/rootfs-overlay/`: scripts próprios do ScrapCade.
- `external/package/`: ScrapCade, RetroArch e os núcleos.

**Para pesquisar:**

- Compilação no GitHub Actions, gerando as imagens a cada versão.
- Guardar o cache do ccache entre compilações.
- Builds reproduzíveis (`BR2_REPRODUCIBLE`).

---

## 2. Boot

| Peça | Versão | Função |
|---|---|---|
| **syslinux / isolinux** | 6.03 | Menu com fundo no **BIOS antigo** (`vesamenu`, `mbr.bin`, `isohdpfx`) |
| **GRUB** | 2.12 | Menu no **UEFI** (`bootx64.efi`) e no `.iso` gravado direto; também liga o disco instalado no HD |
| **memtest86+** | — | Teste de memória (BIOS e UEFI) |
| **Fundo do menu** | próprio, 640×480 | `boot-fundo.png` |

Opções do menu:

- Iniciar o ScrapCade OS.
- **Modo de compatibilidade** (`tos.seguro=1`: deixa o driver da placa de vídeo de lado e usa a tela que o próprio PC montou, desenhada pelo processador).
- Iniciar mostrando as mensagens.
- Teste de memória.
- Ligar pelo disco do computador.

**Para pesquisar:**

- **Secure Boot** (shim assinado), para ligar sem desligar a proteção.
- Splash animado durante o carregamento (Plymouth ou psplash).
- Tema gráfico no GRUB (precisa de fonte `.pf2`).
- Lembrar a última opção escolhida.

---

## 3. Kernel e arranque

| Peça | Versão / ajuste | Função |
|---|---|---|
| **Kernel Linux** | 6.18.70 LTS | Conversa com o hardware |
| **Ajustes do ScrapCade** | `PREEMPT`, 1000 Hz | Menos atraso no controle e no áudio |
| **Drivers embutidos** | USB 1.1/2.0/3.0, SATA (AHCI), NVMe (também atrás do VMD), cartão SD, exFAT, FAT, squashfs (zstd), OverlayFS, ISO9660, tela simples (`simpledrm`, a tela que a BIOS ou o UEFI montou) | Achar o pen drive e o HD em qualquer máquina |
| **Drivers em módulo** | Por tipo de peça, a partir da configuração do Arch Linux 6.18 (`scripts/gerar-drivers.py`): vídeo (i915 e xe da Intel; amdgpu e radeon da AMD, com as GCN 1 e 2 no radeon; nouveau da NVIDIA; e os das máquinas virtuais), som (HDA e SOF), rede por cabo, Wi-Fi e Bluetooth (também por USB), discos e cartões, controles, teclas e bateria de notebook, chips dos mini-PCs Atom, velocidade do processador e máquinas virtuais | Só o da máquina é carregado |
| **initrd próprio** | BusyBox + glibc, 1,5 MB, com as correções de microcódigo Intel e AMD na frente (11 MB no total) | Acha o `tos.squashfs`, confere se ele tem os módulos do núcleo e monta o sistema |
| **tos.squashfs** | zstd, ~835 MB em 64 bits e ~485 MB em 32 bits | O sistema todo, somente leitura, com uma camada na memória |

Arquivos: `external/board/x86_64/initramfs/init` (initrd) e `external/board/x86_64/linux-tos.fragment` (drivers do kernel).

**Para pesquisar:**

- **Patches de desempenho:** BORE/EEVDF ajustado, CachyOS, linux-zen.
- **zram:** memória comprimida, que ajuda máquinas com 2 GB.
- **Governador de CPU:** `schedutil` ou `performance` no modo jogo.
- **Tempo de boot:** medir com `bootchart` e tirar módulos que nunca carregam.

---

## 4. Discos e partições

| Partição | Formato | O que tem |
|---|---|---|
| **SCRAPCADE** | FAT32, 1 GB, tabela MBR | Menu de boot (syslinux e GRUB), kernel, initrd e `boot/tos.squashfs` |
| **SCRAP-DADOS** | exFAT, o resto do disco | `roms`, `bios`, `saves`, `themes`, `Jogos novos` e `system` (senha, Wi-Fi, configurações, registros) |

- A SCRAP-DADOS é criada no primeiro boot, no espaço livre, sem redimensionar nada.
- Se não der para criar a partição, os dados ficam na pasta `tos-dados` da própria SCRAPCADE.
- Atualizar o ScrapCade OS é trocar só o `tos.squashfs`; a SCRAP-DADOS nunca é mexida.

---

## 5. Sistema base (serviços)

| Peça | Função |
|---|---|
| **BusyBox** | `init` (primeiro processo), terminal e comandos básicos |
| **eudev** | Detecta o hardware e carrega os drivers |
| **D-Bus** | Comunicação entre serviços |
| **ConnMan + wpa_supplicant** | Rede com cabo e Wi-Fi |
| **linux-firmware** | Os firmwares que os drivers pedem: Wi-Fi, rede, vídeo (inclusive o da NVIDIA), Bluetooth e som; só os redistribuíveis, com as licenças |
| **intel-microcode e amd-ucode** | Correções do processador, aplicadas no começo do boot |
| **sof-bin e alsa-ucm-conf** | Firmware do som SOF dos notebooks Intel e as receitas do ALSA |
| **util-linux** | `sfdisk`, `blkid`, `partx` (partições) |
| **exfatprogs, dosfstools** | Formatar SCRAP-DADOS (exFAT) e SCRAPCADE (FAT32) |
| **iptables** | Firewall |
| **efibootmgr** | Registra o ScrapCade no menu de boot da placa-mãe (instalador) |
| **BlueZ** | Bluetooth (controles sem fio) |
| **Samba** | Pasta na rede do Windows |
| **Dropbear** | SSH (acesso remoto), desligado por padrão |
| **chrony** | Acerta o relógio pela internet |

Scripts próprios em `/etc/init.d`:

| Script | Função |
|---|---|
| `S00dados` | Acha ou cria a SCRAP-DADOS; liga a pasta do Wi-Fi a ela |
| `S01primeiro-boot` | Restaura a senha do administrador guardada na SCRAP-DADOS; sem senha, o administrador fica bloqueado (a senha é criada no painel, ao ligar o SSH) |
| `S09tela` | Antes dos drivers: no modo de compatibilidade, depois de um driver de vídeo que falhou e no VirtualBox, deixa o driver da placa de vídeo de lado |
| `S11tela` | Depois dos drivers: se a tela sumiu, anota a placa na SCRAP-DADOS e reinicia uma vez sem o driver; com o driver, mostra o "CARREGANDO..." |
| `S36som` | Tira o mudo e acerta o volume das saídas de todas as placas de som |
| `S98diagnostico` | Gera `Registros/diagnostico.txt` com a tela em uso, placas, drivers, rede e controles |
| `S99scrapcade` | Abre o menu de jogos; ajusta controles, volume e modo de compatibilidade |

Scripts em `/usr/bin`:

| Script | Função |
|---|---|
| `tos-jogar` | Abre o emulador certo com a configuração central |
| `tos-instalar` | Instala no HD |
| `tos-tela` | Decide a tela da partida (driver, tela simples ou modo de compatibilidade) para o `S09tela`, o `S11tela`, o diagnóstico e o suspender |

**Para pesquisar:**

- **Fuso horário:** escolher no painel (hoje o relógio segue o padrão do sistema).
- **Saves sincronizados** entre aparelhos (Syncthing).

---

## 6. Gráficos e som

| Peça | Versão | Função |
|---|---|---|
| **Mesa** | 26.0.1 | OpenGL / OpenGL ES. Drivers: iris, crocus e i915 (Intel); radeonsi, r600 e r300 (AMD); nouveau (NVIDIA); llvmpipe (software); Vulkan ANV (Intel), RADV (AMD), NVK (NVIDIA) e lavapipe; Zink (OpenGL por cima do Vulkan). Na versão de 32 bits: i915, r300, r600, nouveau e llvmpipe |
| **LLVM** | 21.1.8 | Usado pelo llvmpipe e pelos drivers AMD |
| **libdrm + GBM + EGL** | — | Desenho direto na tela (KMS), sem X |
| **SDL2** | 2.32.10 | Janela, controle, teclado e som do ScrapCade |
| **SDL2_image / SDL2_ttf** | 2.8.12 / 2.24.0 | Capas (PNG/JPG) e textos |
| **SDL_GameControllerDB** | 2.295 controles | Banco da comunidade para reconhecer controles |
| **ALSA + PipeWire** | 1.2.15.3 / 1.2.8 | Som |

**Para pesquisar:**

- **SDL3:** sucessor, com API de GPU moderna.
- **Shaders no ScrapCade:** desfoque real e brilho na capa (OpenGL ES direto).

---

## 7. ScrapCade, o programa próprio (C++17 + SDL2)

Código em `external/package/scrapcade/src/`:

| Arquivo | Função |
|---|---|
| `scrapcade.cpp` | Tela principal: carrossel, temas, filtros e painel Sistema (detalhes, BIOS, instalador, Wi-Fi, volume, configurar controle) |
| `gfx.h` | Desenho: degradês, cantos arredondados, textos, perspectiva das capas |
| `catalogo.h` | Consoles, extensões e leitura das pastas de jogos |
| `meta.h` | Nome, ano, empresa e gênero pelo **CRC** (índices `crc/*.idx` e `fbneo.idx`) |
| `capas.h` | Baixa capa e fundo do acervo **libretro-thumbnails** (libcurl + OpenSSL) |
| `organizar.h` | Pasta "Jogos novos": zip, CD, Neo Geo, imagem de disco pelo cabeçalho |
| `envio.h` | Página web na porta 8080 (enviar jogos, trocar capa, apagar) |
| `arquivos.h` | Gerenciador de arquivos da página |
| `bios.h` | Confere as BIOS pelo **MD5** |
| `usb.h` | Importa jogos de pen drive |
| `rede.h` | Wi-Fi pelo ConnMan |
| `pixel_fonte.h` | Letras de pixel (5x7) do tema 8 bits |

**Para pesquisar:**

- **ScreenScraper** (opcional, com conta): capas, vídeos e descrições.
- **Vídeo de prévia** do jogo no carrossel.
- **Coleções e listas** de jogos.
- **Senha na página web.**
- **Idiomas** (inglês).
- **Temas baixáveis.**

---

## 8. Emuladores

| Peça | Versão | Consoles |
|---|---|---|
| **RetroArch** | 1.22.2 | Frontend: KMS + OpenGL, ALSA, SDL2/udev, menu **RGUI** |
| Mesen | commit fixo | NES |
| Snes9x | commit fixo | Super Nintendo |
| Genesis Plus GX | commit fixo | Mega Drive, Master System, Game Gear |
| Gambatte | commit fixo | Game Boy e Game Boy Color |
| mGBA | commit fixo | Game Boy Advance |
| PCSX ReARMed | commit fixo | PlayStation (BIOS livre embutida) |
| Mupen64Plus-Next | commit fixo | Nintendo 64 |
| FBNeo | commit fixo | Fliperama e Neo Geo |
| bsnes | commit fixo | Super Nintendo (opção mais precisa) |
| PPSSPP | commit fixo | PSP |
| melonDS | commit fixo | Nintendo DS |
| Beetle Saturn | commit fixo | Sega Saturn |
| Flycast | commit fixo | Dreamcast |
| PrBoom | commit fixo | Doom e jogos `.wad` (o Freedoom vem pelos Jogos grátis) |
| DOSBox Pure | commit fixo | PC antigo (DOS), direto do `.zip` |
| **Xash3D FWGS** + **hlsdk-portable** | commit fixo | Half-Life (os dados vêm da cópia da Steam do usuário) |
| **PortMaster** | baixado na primeira vez | Ports de jogos de PC (feitos para portáteis ARM: poucos rodam em PC) |
| a5200, Virtual Jaguar | commit fixo (Lakka 6.1) | Atari 5200 e Jaguar |
| Gearcoleco, FreeIntv, O2EM, vecx | commit fixo (Lakka 6.1) | ColecoVision, Intellivision, Odyssey², Vectrex |
| Opera, NeoCD | commit fixo (Lakka 6.1) | 3DO e Neo Geo CD |
| blueMSX, VICE (x64), PUAE, Hatari | commit fixo (Lakka 6.1) | MSX, Commodore 64, Amiga (AROS livre embutido), Atari ST |
| **EmuTOS** | 1.4 (zip oficial, hash conferido) | TOS livre do Atari ST, usado quando o usuário não tem o original |
| ScummVM (libretro) | commit fixo (Lakka 6.1) | Jogos de aventura (LucasArts, Sierra, Revolution...) |
| EasyRPG Player + liblcf | commit fixo (Lakka 6.1) | Jogos do RPG Maker 2000/2003 |
| **xemu** | 0.8.139 (AppImage oficial, hash conferido) | Xbox, só no 64 bits; abre num X só dele |
| **RPCS3** | build 20550 (AppImage oficial, hash conferido) | PlayStation 3, só no 64 bits; abre num X só dele |

Na versão de 32 bits entram os núcleos leves no lugar dos pesados: FCEUmm (NES), Snes9x 2010, PicoDrive (Mega Drive, Master System, Game Gear, SG-1000, Sega CD) e gpSP (GBA). O ScrapCade e o `tos-jogar` usam o primeiro núcleo instalado de cada console. Os emuladores que vêm prontos de fora (xemu, RPCS3, EmuTOS, Syncthing) usam versões de pelo menos duas semanas antes da compilação, com o hash da versão oficial fixado no pacote.

Configuração central: `/usr/share/tos/retroarch.cfg`. Ela define:

- Select + Start sai do jogo.
- O jogo salva sozinho e continua de onde parou (dá para desligar no painel).
- Controles no padrão SDL.
- O que o painel Sistema > Jogando escolhe (filtro de imagem, proporção, run-ahead, FPS) vai em `scrapcade-jogo.cfg`.

**Para pesquisar:**

- **Emuladores que faltam:** Xbox 360 (Xenia, quando rodar no Linux), Wii U (Cemu), PS Vita (Vita3K) e arcade Model 3 (Supermodel), deixados de fora em 18/11/2026.
- **Perfis por máquina:** escolher os ajustes de cada emulador pelo desempenho do PC.
- **RetroAchievements** e **netplay**.
- **DuckStation** para PS1, mais preciso.

---

## 9. X só para o Xbox e o PS3 (64 bits)

| Peça | Função |
|---|---|
| **X.org** + driver modesetting com glamor (o X desenhando pela placa de vídeo) + libinput | Abre só quando começa um jogo de Xbox (xemu) ou PS3 (RPCS3), pelo `tos-jogar`, e fecha com ele |
| **Mesa (GLX e Vulkan)** | OpenGL dentro do X para os dois emuladores, e o Vulkan do PS3 quando a placa tem |

A versão de 32 bits não tem servidor X. Ficam só as bibliotecas do X que a libGL da Mesa usa: o RetroArch e os núcleos mupen64plus e vecx desenham pelo OpenGL de PC.

Os programas do antigo desktop (navegador, arquivos, editor de texto, planilha, PDF, imagens e player) saíram na v0.23.0-beta. O que o menu faz continua: arquivos, página do celular, pasta na rede e downloads.

**Para pesquisar:**

- **Wayland com cage** no lugar do X para os dois emuladores.

---

## 10. Tamanhos

| Item | Tamanho |
|---|---|
| Sistema (`tos.squashfs`) | ~835 MB em 64 bits (com os emuladores pesados, o X do Xbox e do PS3, os firmwares e o Vulkan da AMD e da NVIDIA), ~485 MB em 32 bits |
| `.iso` | ~860 MB em 64 bits, ~510 MB em 32 bits |
| Limite | a construção para se o sistema, o núcleo e o initrd somarem mais de 950 MB |
| `disk.img` | 1 GB (a SCRAPCADE; o resto do pen drive vira SCRAP-DADOS) |
| Memória usada no menu | cerca de 100 a 150 MB |

---

## Onde pesquisar

- **Batocera** (`github.com/batocera-linux/batocera.linux`): o mais parecido com o ScrapCade. Mostra como empacotar emuladores, Bluetooth e Vulkan no Buildroot.
- **Lakka** e **ROCKNIX**: focados em leveza e em TV boxes e portáteis ARM.
- **Manual do Buildroot:** `buildroot.org/manual`.
- **Documentação do RetroArch:** `docs.libretro.com`.
