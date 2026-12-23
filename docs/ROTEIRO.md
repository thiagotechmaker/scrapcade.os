# Roteiro do ScrapCade OS

O que já entrou está no [CHANGELOG](../CHANGELOG.md). Aqui fica o que vem pela frente, na ordem combinada. Cada versão só é publicada depois de passar na bateria automática (`tests/testar.sh`).

## v0.25.0-beta (próxima): drivers do PC

- Núcleo 6.18 com os drivers de rede por cabo, Wi-Fi (inclusive os adaptadores USB), som, controles e o SSD dos notebooks Intel com VMD.
- Os firmwares que os drivers pedem, inclusive os da NVIDIA (3D da GTX 900 em diante).
- Vulkan da AMD e da NVIDIA, e o Xbox e o PS3 desenhados pela placa de vídeo.
- Teste no PC de quem compila, por pen drive, antes de publicar.

## v0.26.0-beta: versão ARM

- Um sistema só para ARM de 64 bits, testado no Raspberry Pi 5.

## Depois

- **ScreenScraper** opcional, com a conta do usuário (descrições, logos, vídeos). A API pede uma credencial de desenvolvedor do projeto, que ainda falta pedir ao ScreenScraper.
- **CD e DVD num leitor de verdade** (retorno pedido na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1)): a v0.24 saiu sem nenhum console testado num leitor de verdade. Falta ver o jogo abrir pelo leitor em cada console, a troca de disco, o PC Engine CD com faixas de áudio e o aviso do CD de música.
- **Driver oficial da NVIDIA**, para a velocidade cheia da GTX 900 em diante; falta uma placa NVIDIA para testar, e a licença dele pede o aceite de cada pessoa.
- **Wii e 3DS num PC com placa de vídeo:** na máquina virtual o Wii fica carregando e o 3DS fica com a tela preta.
- **Consoles sem jogo no teste da v0.22.2** (Master System, PC Engine, Atari, ColecoVision, MSX, C64, Amiga e outros): testar com homebrew de licença livre.
- **Teste de cada console** com jogos de verdade (lista dos mais pesados por console no guia de testes), e ajuste dos que ficarem lentos.
- **Fliperama do iChroma:** importar de um pen drive de verdade, analógico direito e teclado/mouse no Half-Life (testes que pedem alguém do lado do aparelho); sons do menu, se o som da placa voltar.
- Xbox 360 (Xenia), quando rodar jogos no Linux.
- Switch (Eden), só na versão de 64 bits e para PC forte; as chaves e o firmware vêm do console da própria pessoa (pedido na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1)).
- Tela vertical, pistola de luz, spinner e trackball, TV de tubo em 240p, Moonlight.
- Fluidez: boot em até 15 segundos, abrir e sair dos jogos mais rápido.
- Teste em mais hardware de verdade (notebooks e PCs de 32 bits).
- Compilação na nuvem (GitHub Actions) e imagem otimizada para processadores de 2015 em diante (x86-64-v3).
