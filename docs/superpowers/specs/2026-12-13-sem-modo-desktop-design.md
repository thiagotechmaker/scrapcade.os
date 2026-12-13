# Tirar o modo desktop

Versão: v0.23.0-beta. Escrito e aprovado pelo usuário em 13/12/2026.

## Para que serve

O usuário pediu para tirar o modo desktop e deixar só o ScrapCade. O sistema fica com cara de console do começo ao fim, menor, e sem um navegador para manter atualizado (um navegador parado no tempo vira risco).

Medido em 13/12/2026 na compilação 202612122031: saem uns 176 MB do sistema de 64 bits (o WebKitGTK sozinho tem 108 MB) e uns 113 MB do de 32 bits. Comprimido, dá por volta de 50 MB a menos em cada .iso (hoje 857 MB e 581 MB).

## Jeitos considerados

1. **Tirar o desktop e os programas dele (escolhido).**
2. Manter só o navegador como opção do painel. Descartado: é justamente o que mais pesa e o que mais precisa de atualização.
3. Esconder a opção e deixar os programas no sistema. Descartado: não ganha espaço nem tira a manutenção.

## O que sai

- **No menu** (`scrapcade.cpp`): a opção "Modo desktop" da seção SISTEMA (`OPT_DESKTOP`, os textos dela, o `case` que abre o desktop), a constante `DESKTOP` e o caminho de volta (`prefs["voltar"] == "desktop"`, que chama o `execl` do `tos-desktop`).
- **Scripts e arquivos** (`external/board/common/rootfs-overlay`):
  - os scripts `usr/bin/tos-desktop`, `tos-desktop-sessao` e `tos-navegador`;
  - as pastas `usr/share/tos-desktop` e `usr/share/applications`;
  - o `mimeapps.list`, se estiver lá.
- **Programas, nas duas versões:** Fluxbox, PCManFM (com libfm e menu-cache), L3afpad, Gnumeric (com goffice e libgsf), MuPDF, feh (com imlib2), mpv, xterm, GTK3, os temas de ícones Adwaita e hicolor, e o que só eles usam (pango, at-spi2-core, gdk-pixbuf, libepoxy, librsvg, conforme a versão).
- **Navegadores:** no 64 bits, o MiniBrowser do WebKitGTK (com libsoup3 e enchant); no 32 bits, o NetSurf.
- **Pacotes locais que só o desktop usa:** `external/package/gnumeric`, `goffice`, `libgsf` e `l3afpad`. O `fribidi` só sai se nada mais o pedir (o libass do ffmpeg usa).
- **No 32 bits, o X inteiro** (servidor, bibliotecas e fontes): lá ele só servia ao desktop, porque o Xbox e o PS3 são só do 64 bits.

## O que fica

- **No 64 bits, o X** (Xorg, xinit e as bibliotecas que ele pede), sem aparecer para ninguém, só para o Xbox (xemu) e o PS3 (RPCS3): o `tos-jogar` abre os dois dentro dele. Também ficam o ICU, o ffmpeg e o cairo, que o RPCS3 usa.
- **O nano**, que é minúsculo e serve a quem entra por SSH.
- **Tudo do menu:** gerenciador de arquivos, página do celular, pasta na rede, central de downloads, jogos grátis, PortMaster.
- **Os arquivos de quem usou o desktop:** ficam na pasta `system/desktop` da SCRAP-DADOS. O sistema não apaga nada.

## O que seria um fracasso

- Quebrar o Xbox ou o PS3, que dependem do X.
- Apagar arquivo de alguém.
- Sobrar opção morta no painel ou menção ao desktop na documentação.

## Cuidados

- **Bibliotecas:** conferir com `readelf` (NEEDED) que nenhum programa que fica pede biblioteca que saiu, como foi feito no levantamento de 13/12.
  - A bateria já reprova núcleo libretro com biblioteca faltando (`tests/conferir-bibliotecas.py`).
  - O xemu e o RPCS3 precisam de teste próprio: abrir os dois até a mensagem de BIOS ou firmware faltando, ou com um jogo de teste.
- **32 bits sem X:** o Mesa, o dbus, o SDL e o RetroArch não podem pedir libX11. Recompilar os que pedem, sem X.
- **Atualização (OTA):** um PC que atualiza com a pref `voltar=desktop` gravada deve ignorar o valor, sem tentar abrir nada.
- **Bateria:**
  - tirar a foto `p_desktop` e a referência dela;
  - ajustar os números `opt N` das opções que vinham depois de `OPT_DESKTOP` (somam-se com a opção nova "Tela inicial" da tela de consoles).
- **Tamanho:** medir o .iso antes e depois e pôr o número no CHANGELOG.

## Documentação

- CHANGELOG, seção "Removido".
- README: a linha do modo desktop e o diagrama que cita "os programas do modo desktop".
- Site: as novidades.
- `docs/COMPOSICAO.md`: as camadas, a tabela de scripts, a seção 9 e os tamanhos.
- `docs/DETALHES.md`: o painel Sistema e o parágrafo do modo desktop.
- `docs/ROTEIRO.md`.
