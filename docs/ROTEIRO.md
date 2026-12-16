# Roteiro do ScrapCade OS

O que já entrou está no [CHANGELOG](../CHANGELOG.md). Aqui fica o que vem pela frente, na ordem combinada. Cada versão só é publicada depois de passar na bateria automática (`tests/testar.sh`).

## v0.24.0-beta (próxima)

- **ScreenScraper** opcional, com a conta do usuário (descrições, logos, vídeos). A API pede uma credencial de desenvolvedor do projeto, que ainda falta pedir ao ScreenScraper.
- **Jogar do CD ou DVD físico** (original ou gravado; pedido na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1)): feito. Com o disco no leitor, o item Disco aparece na fileira e o A abre o jogo direto do leitor, com os saves numa pasta por jogo: PlayStation, Sega CD, PC Engine CD, Saturn, 3DO e Neo Geo CD pelo leitor de disco do RetroArch, e o PS2 pelo LRPS2, que lê o leitor como arquivo. O leitor de CD do PlayStation voltou, compilado direito.
  - **Ficou de fora:** GameCube, Wii, Xbox, Dreamcast e PS3 (o leitor comum de PC não lê o jogo desses discos), CD de música e DVD de filme. Num leitor muito antigo, que não entrega ao RetroArch o índice completo do disco, o jogo pode não abrir: o RetroArch fecha e o menu volta.
  - **Testado com jogo de verdade:** nenhum, porque não houve leitor de verdade no teste.
  - **Não testado:** todos os consoles num leitor de verdade, a troca de disco, o PC Engine CD com faixas de áudio e o aviso do CD de música. No leitor emulado do QEMU, com discos de teste sem jogo, o PS2 abre o disco e lê o código do jogo; no PlayStation (64 e 32 bits) e no Saturn, o emulador abre o leitor e para, porque esse leitor não atende o RetroArch como um de verdade; Sega CD, PC Engine CD, 3DO e Neo Geo CD não foram abertos pelo leitor nem ali (só o reconhecimento do disco foi testado).
- **Wii e 3DS num PC com placa de vídeo:** na máquina virtual o Wii fica carregando e o 3DS fica com a tela preta.
- **Consoles sem jogo no teste da v0.22.2** (Master System, PC Engine, Atari, ColecoVision, MSX, C64, Amiga e outros): testar com homebrew de licença livre.
- **Teste de cada console** com jogos de verdade (lista dos mais pesados por console no guia de testes), e ajuste dos que ficarem lentos.
- **Fliperama do iChroma:** importar de um pen drive de verdade, analógico direito e teclado/mouse no Half-Life (testes que pedem alguém do lado do aparelho); sons do menu, se o som da placa voltar.

## Depois

- Xbox 360 (Xenia), quando rodar jogos no Linux.
- Switch (Eden), só na versão de 64 bits e para PC forte; as chaves e o firmware vêm do console da própria pessoa (pedido na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1)).
- Tela vertical, pistola de luz, spinner e trackball, TV de tubo em 240p, Moonlight.
- Fluidez: boot em até 15 segundos, abrir e sair dos jogos mais rápido.
- Teste em mais hardware de verdade (notebooks e PCs de 32 bits).
- Compilação na nuvem (GitHub Actions) e imagem otimizada para processadores de 2015 em diante (x86-64-v3).
