# ScrapCade OS

<p align="center"><img src="docs/logo.png" width="560" alt="ScrapCade OS"></p>

<p align="center">
  <img src="https://img.shields.io/badge/vers%C3%A3o-v0.25.0--beta-orange" alt="versão v0.25.0-beta">
  <img src="https://img.shields.io/badge/arquitetura-x86__64%20%7C%20i686-informational" alt="arquitetura x86_64 e i686">
  <img src="https://img.shields.io/badge/base-Linux%206.18%20%2B%20Buildroot%202026.02-lightgrey" alt="base Linux 6.18 e Buildroot 2026.02">
  <img src="https://img.shields.io/badge/licen%C3%A7a-GPLv3-blue" alt="licença GPLv3">
</p>

**Computador velho vira videogame.** O ScrapCade OS é um Linux próprio que liga direto num menu de jogos. Roda em PCs de 64 bits e em PCs antigos de 32 bits, por BIOS antigo ou UEFI, do pen drive ou instalado no HD.

<p align="center"><a href="https://github.com/thiagotechmaker/scrapcade.os/releases/latest"><b>Baixar a versão mais nova</b></a> · <a href="https://thiagotechmaker.github.io/scrapcade.os/">Site</a> · <a href="https://github.com/thiagotechmaker/scrapcade.os/discussions">Conversas</a></p>

## Sobre e capturas

1. Baixe o `.iso` (`pc-64bits` ou `pc-32bits`) nas [Releases](https://github.com/thiagotechmaker/scrapcade.os/releases/latest).
2. Grave num pen drive de 4 GB ou mais com o [Rufus](https://rufus.ie) ou o [balenaEtcher](https://etcher.balena.io).
3. Ligue o PC pelo pen drive. No primeiro boot ele se arruma sozinho e cria o seu perfil; para ficar no HD (sozinho ou ao lado do Windows), *Sistema > Instalar*.

Jogos, BIOS e ROMs não acompanham o sistema: mande os seus pelo navegador do celular, pela rede do Windows ou por um pen drive.

<p align="center"><img src="docs/capturas/4_fileira_consoles.png" width="49%" alt="Fileira de consoles"> <img src="docs/capturas/5_menu_carrossel.png" width="49%" alt="Carrossel de capas"></p>

<details><summary>Ver mais capturas</summary>

<p align="center"><img src="docs/capturas/11_painel_sistema.png" width="49%" alt="Painel Sistema"> <img src="docs/capturas/20_jogos_gratis.png" width="49%" alt="Jogos grátis"></p>
<p align="center"><img src="docs/capturas/19_central_downloads.png" width="49%" alt="Central de downloads"> <img src="docs/capturas/21_detalhes.png" width="49%" alt="Detalhes do jogo"></p>
<p align="center"><img src="docs/capturas/22_scummvm.png" width="49%" alt="Beneath a Steel Sky no ScummVM"> <img src="docs/capturas/16_freedoom.png" width="49%" alt="Freedoom rodando"></p>
<p align="center"><img src="docs/capturas/17_continuar_jogando.png" width="49%" alt="Coleção Continuar jogando"> <img src="docs/capturas/10_perfil_avatar.png" width="49%" alt="Perfis com avatar"></p>
<p align="center"><img src="docs/capturas/1_menu_de_boot.png" width="49%" alt="Menu de boot"> <img src="docs/capturas/18_boot_animado.png" width="49%" alt="Animação de boot"></p>

Os jogos das capturas foram liberados de graça pelos autores: de fãs, com licença livre ([µCity](https://github.com/AntonioND/ucity), [Nova the Squirrel](https://github.com/NovaSquirrel/NovaTheSquirrel), [Libbet](https://github.com/pinobatch/libbet), [Freedoom](https://freedoom.github.io)), e freeware ([Cave Story](https://studiopixel.jp), [Beneath a Steel Sky e Flight of the Amazon Queen](https://www.scummvm.org/games/)). O sistema baixa todos em *Sistema > Jogos grátis*.

</details>

<details><summary>Ver tudo o que o sistema faz</summary>

- **Consoles:** NES, Super Nintendo, Nintendo 64, Game Boy (Color, Advance), Nintendo DS, Virtual Boy; SG-1000, Mega Drive, Master System, Game Gear, Sega CD, 32X, Saturn, Dreamcast; PlayStation, PSP; PC Engine (e CD); Atari 2600, 5200, 7800, Lynx e Jaguar; ColecoVision, Intellivision, Odyssey², Vectrex, 3DO; Neo Geo, Neo Geo CD, Neo Geo Pocket, WonderSwan; fliperama (FBNeo e MAME 2003-Plus).
- **Computadores e jogos de PC:** MSX, Commodore 64, Amiga, Atari ST, PC antigo (DOS), Doom, Quake, Cave Story, Half-Life (com a sua cópia da Steam), aventuras do ScummVM, jogos do RPG Maker (EasyRPG) e os ports do PortMaster.
- **Só na versão de 64 bits:** Dreamcast, Saturn, PSP, Nintendo DS, PlayStation 2, PlayStation 3, Xbox, GameCube, Wii e 3DS.
- **Menu:** fileira de consoles em 3D na tela inicial (A mostra os jogos de cada um, B volta, LB/RB passa para o vizinho) ou, se preferir, o carrossel de capas com tudo; "Continuar jogando" com a foto de onde parou, favoritos, coleções, perfis com avatar, 8 temas ou uma imagem sua, sons, proteção de tela com as cenas dos jogos, em português ou inglês.
- **Jogando:** voltar de onde parou, pacote completo de filtros (um por console), molduras, proporção, run-ahead, FPS na tela, emulador de cada console, jogar online, conquistas (RetroAchievements). Select + Start sai; Select + X abre o menu do emulador; Select + Y tira print.
- **Jogos:** jogos grátis que os autores liberaram, trazer do pen drive (o pen drive arrumado por console vai direto para a pasta certa), central de downloads com o progresso de cada um, gerenciador de arquivos, BIOS dos consoles, cópia dos saves.
- **Sistema:** Wi-Fi, Bluetooth, pasta na rede do Windows, SSH, saves sincronizados (Syncthing), botão de energia com menu, fuso horário, desempenho ajustado ao PC, atualização A/B (se a nova não ligar, volta para a anterior), instalar no HD ou ao lado do Windows, página do celular em português ou inglês.

</details>

O mesmo menu roda num analisador de laboratório reaproveitado: [ScrapCade no iChroma](https://github.com/thiagotechmaker/scrapcade-fliperama).

## Hardware suportado

Para ligar: PC de 64 bits com 2 GB de memória, ou PC de 32 bits (Pentium 4, Pentium M, Atom) com 1 GB. O que cada console pede está na [tabela do site](https://thiagotechmaker.github.io/scrapcade.os/#consoles).

| Máquina | Boot | Vídeo | Som | Rede | Situação |
|---|---|---|---|---|---|
| QEMU x86_64 (UEFI e BIOS) | ✅ | ✅ | ✅ | ✅ | testado a cada versão (`tests/testar.sh`), em 7 placas de vídeo e 8 placas de rede virtuais, e com disco NVMe, SATA e cartão |
| QEMU i386 (Atom N270, BIOS) | ✅ | ✅ | — | ✅ | testado a cada versão (`tests/testar-32.sh`), em 3 placas de vídeo virtuais |

Sem driver de vídeo, ou com um driver que falha, o menu usa a tela que o próprio PC montou, desenhada pelo processador.

- **Testado:** nas máquinas virtuais, as 7 placas de vídeo, as 8 redes por cabo, NVMe, SATA e cartão, e o som HDA. Num PC de verdade: o menu, o som, a rede por cabo, o controle, suspender e a opção Energia. Num notebook Intel de 2010: o vídeo Intel com driver, o som pelo alto-falante, o controle e suspender.
- **Deve funcionar, sem teste:** NVIDIA da GTX 900 em diante, com o driver aberto; som SOF de notebooks Intel; SSD dos notebooks Intel com VMD (RST); VirtualBox, VMware e Hyper-V de verdade; o Wi-Fi e o Bluetooth. Se você tem um desses, conte na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1).
- **Não funciona:** o driver oficial da NVIDIA; velocidade cheia na GTX 900 e na GTX 1000; Wi-Fi Broadcom BCM4311, 4312, 4318, 4321 e 4322; Bluetooth que liga como teclado e mouse, como o de alguns notebooks Dell antigos (a correção vem na v0.25.1); Vulkan nas Intel de 3ª a 5ª geração; Vulkan nas AMD de 2012 a 2015 (o 3D delas continua).

<details><summary>Ver os drivers incluídos</summary>

- **Vídeo:** Intel (i915, xe, crocus, iris), AMD (amdgpu, radeon, radeonsi, r300, r600), NVIDIA (nouveau, com o firmware da NVIDIA da GTX 900 em diante), máquinas virtuais (QEMU, QXL, virtio, VMware e Hyper-V), Vulkan na versão de 64 bits (ANV, RADV, NVK e lavapipe), Zink, desenho pela CPU (llvmpipe) e a tela simples do PC, quando não há driver.
- **Som:** Intel HDA, SOF dos notebooks Intel (quando o HDA não acha alto-falante) e placas USB, com PipeWire.
- **Rede com cabo:** Intel, Realtek, Atheros, Broadcom, Marvell, nForce, VIA, AMD, DEC, as placas das máquinas virtuais (virtio, VMware e Hyper-V) e adaptadores USB.
- **Wi-Fi:** Intel, Atheros, Ralink/MediaTek, Realtek, Broadcom e Marvell, também os adaptadores USB, com os firmwares redistribuíveis.
- **Controles:** Xbox, PlayStation 3/4/5, Switch, Steam e genéricos (banco do SDL2), Bluetooth e assistente para controle desconhecido.
- **Discos:** SATA, NVMe (também atrás do VMD dos notebooks Intel), cartão SD, pen drive e leitor de CD e DVD.
- **Processador:** correções de microcódigo Intel e AMD no começo do boot, e a velocidade que muda conforme o uso (Intel, AMD e, nos PCs antigos, pela ACPI).

</details>

<details><summary>Ver o teste de cada console (v0.22.2)</summary>

Um jogo de cada console aberto pelo menu, como uma pessoa faria: pen drive arrumado por console (`roms/<console>`, `bios`) ligado com o menu aberto, cópia pela central de downloads, jogo aberto, jogando e de volta ao menu. Feito no QEMU, sem placa de vídeo (o desenho é pela CPU), então os consoles pesados aparecem bem mais lentos que num PC de verdade.

| Resultado | Consoles |
|---|---|
| ✅ abre e volta ao menu | NES, Super Nintendo, Nintendo 64, Game Boy, Game Boy Color, Game Boy Advance, Nintendo DS, Mega Drive, SG-1000, Game Gear, Sega CD (`.chd`), 32X, Saturn, Dreamcast, 3DO (`.chd`), PlayStation, PlayStation 2, PSP, GameCube, Xbox, fliperama (FBNeo), Neo Geo, Doom, Quake, Cave Story, ScummVM |
| 🟡 sem conclusão na máquina virtual | Wii (fica carregando) e 3DS (tela preta depois de formatar os dados): pedem placa de vídeo de verdade |
| — sem jogo no teste | Master System, PC Engine (e CD), Atari 2600, 5200, 7800, Lynx e Jaguar, ColecoVision, Intellivision, Odyssey², Vectrex, Neo Geo CD, Neo Geo Pocket, WonderSwan, Virtual Boy, MSX, Commodore 64, Amiga, Atari ST, DOS, RPG Maker, PS3, Half-Life, ports do PortMaster |

A cada versão, `tests/conferir-bibliotecas.py` confere que todo console tem emulador instalado e que todo emulador abre (bibliotecas, símbolos e pilha).

</details>

<details><summary>Ver como jogar do CD ou DVD</summary>

Com um leitor de CD ou DVD no PC (interno ou USB), é só pôr o disco: o item **Disco** aparece na frente da fileira de consoles (e como primeira lista do LB/RB no carrossel), com o nome e a capa quando o jogo é conhecido, e o A abre o jogo direto do leitor. Os saves ficam em `saves/<console>/Discos/<jogo>` (o voltar de onde parou, um por disco, em `estados/`) e voltam quando o mesmo disco volta.

| Console | 64 bits | 32 bits |
|---|---|---|
| PlayStation, PC Engine CD, 3DO, Neo Geo CD | ✅ | ✅ |
| Sega CD | ✅ | só por arquivo |
| Saturn, PlayStation 2 | ✅ | — |

- **Só por arquivo:** GameCube, Wii, Xbox, Dreamcast e PS3, porque o leitor comum de PC não lê o jogo desses discos.
- **Sem música nem filme:** com um CD de música ou um DVD de filme, o menu avisa e não toca.
- **Dois leitores:** vale o primeiro.
- **Jogo de vários discos:** a troca é pelo menu do emulador (Select + X), no controle de disco: ejetar, trocar o disco no leitor e inserir.
- **Testes:** ainda nenhum console foi testado com um leitor de verdade, nem a troca de disco. A bateria automática usa o leitor emulado do QEMU, com discos de teste sem jogo: ela confere o menu, os avisos e os saves, e o emulador certo abrindo o leitor no PlayStation (64 e 32 bits) e no Saturn, mas esse leitor não deixa o RetroArch rodar o jogo. Sega CD, PC Engine CD, 3DO e Neo Geo CD nem chegaram a abrir pelo leitor ali: deles, só o reconhecimento do disco foi testado. No PS2, que lê o leitor como arquivo, ela vai um passo além: com uma BIOS de PS2 de verdade, que fica fora do repositório, o emulador abre o disco e lê o código do jogo. Se você tem um leitor, conte na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1) o que funcionou e o que não.

</details>

**Limitações:** Dreamcast, Saturn, PSP, Nintendo DS, PS2, PS3, Xbox, GameCube, Wii e 3DS só na versão de 64 bits; os seis últimos pedem um PC forte (o PS3 pede processador com SSE4.1 e de preferência 4 núcleos); Xbox 360 ainda não (o emulador não roda jogos no Linux); poucos ports do PortMaster rodam em PC; sem Secure Boot.

## Estrutura de pastas

```
.
├── build-x86_64.sh, build-i686.sh   compilam as imagens de 64 e de 32 bits (output/)
├── external/                        árvore externa do Buildroot (BR2_EXTERNAL)
│   ├── configs/                     tos_x86_64_defconfig, tos_i686_defconfig
│   ├── board/x86_64/                boot (GRUB, syslinux, initramfs), kernel, scripts de imagem e .iso
│   ├── board/common/                rootfs-overlay: comandos tos-*, serviços, configuração do RetroArch
│   └── package/                     scrapcade (o menu, C++/SDL2), retroarch, núcleos libretro, xash3d-fwgs,
│                                    xemu e RPCS3 (AppImages oficiais)
├── tests/                           testes automáticos no QEMU e telas de referência
├── scripts/                         publicar-versao.ps1
├── docs/                            detalhes técnicos, composição, roteiro e capturas
├── site/                            o site (HTML, CSS e JS, sem build), publicado pela main em thiagotechmaker.github.io/scrapcade.os
└── VERSION                          número da versão (SemVer)
```

## Como compilar

Ubuntu 24.04 (ou WSL2), uns 70 GB livres para uma versão (130 GB para a de 64 e a de 32 bits):

```bash
sudo apt install build-essential gcc-multilib git wget unzip rsync bc cpio file libncurses-dev python3 \
                 qemu-system-x86 ovmf mtools dosfstools python3-pil
git clone https://github.com/thiagotechmaker/scrapcade.os.git ~/scrapcade.os
git clone --depth 1 --branch 2026.02.3 https://gitlab.com/buildroot.org/buildroot.git ~/scrapcade.os/buildroot
bash ~/scrapcade.os/build-x86_64.sh      # 32 bits: build-i686.sh
bash ~/scrapcade.os/tests/testar.sh      # 32 bits: tests/testar-32.sh
```

A primeira compilação leva algumas horas; as seguintes, minutos. Mais em [docs/DETALHES.md](docs/DETALHES.md) e no [CHANGELOG](CHANGELOG.md).

## Licença

**GPLv3** (ver [LICENSE](LICENSE)). O kernel e cada programa incluído mantêm a licença dos seus autores ([docs/COMPOSICAO.md](docs/COMPOSICAO.md)); o hlsdk-portable segue a licença do Half-Life 1 SDK (distribuição só gratuita), e os dados do jogo não acompanham o sistema. O índice de códigos dos discos (`external/package/scrapcade/data/seriais.idx`) e o exemplo em `tests/seriais/` vêm do [libretro-database](https://github.com/libretro/libretro-database) e ficam, como ele, sob a [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/deed.pt_BR). Logotipos de consoles são dos seus donos e aparecem só para identificação.
