# Changelog

Todas as mudanças importantes do ScrapCade OS ficam aqui. O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/) e as versões seguem o [Versionamento Semântico](https://semver.org/lang/pt-BR/) (fase beta enquanto for `0.x`).

Até a v0.19.0-beta as versões eram publicadas com a data e a hora da compilação como tag (por exemplo `v202611151519`); em 15/11/2026 essas Releases foram renomeadas para o número SemVer (`v0.19.0-beta`, `v0.17.0-beta`, `v0.16.0-beta`), e da v0.20.0-beta em diante a tag já nasce assim. Quem estiver na v0.19.0-beta ou antes precisa gravar o `.iso` novo uma vez, porque o atualizador antigo só reconhece tags de data.

## [Unreleased]

## [0.25.1-beta] - 2026-12-30

### Corrigido
- Bluetooth que liga como teclado e mouse, como o de alguns notebooks Dell antigos: o sistema agora leva o hid2hci do BlueZ, que passa o aparelho para o modo Bluetooth. Testado num notebook de verdade, também depois de suspender.
- A pasta de saves entra no Syncthing: a espera que a cadastra morria quando o boot soltava a tela (o mesmo defeito que deixava o diagnóstico incompleto até a v0.25.0).
- Atualização: o núcleo e o sistema passam a ser conferidos pela marca da compilação do núcleo (a que o `uname -v` mostra), e não só pela versão dele. Com o mesmo núcleo 6.18.70, um sistema com os módulos de outra compilação também conta como par errado, e a versão nova em teste volta sozinha para a anterior.
- Com as receitas de som do ALSA (UCM), como nos notebooks com som SOF, o HDMI também fica abaixo do alto-falante e do fone. Quando é a única saída, continua funcionando.
- O diagnostico.txt não acusa mais à toa os firmwares que o driver só tenta antes do que a imagem tem, como as versões mais novas do Wi-Fi 7 Intel.
- PS3: com a SCRAP-DADOS cheia, trocar entre Vulkan e OpenGL podia deixar o config.yml do RPCS3 cortado. Agora ele fica como estava.

### Mudado
- O diagnostico.txt começa pela linha do aparelho (fabricante, modelo e placa-mãe), e o diagnóstico de outro PC fica guardado em diagnostico-anterior.txt, na mesma pasta: quem testa em dois PCs leva os dois.
- Versão de 32 bits: o initrd leva só as correções de microcódigo até 2015 (os processadores mais novos ligam a versão de 64 bits) e cai de 11,3 MB para 2,7 MB.
- O núcleo se apresenta como compilado por scrapcade@scrapcade (no /proc/version e na primeira linha das mensagens do núcleo), e não com o nome de quem compilou e do PC dele.

## [0.25.0-beta] - 2026-12-24

### Adicionado
- Núcleo Linux 6.18.70 (antes 6.12.47) com os drivers por tipo de peça, a partir da configuração do Arch Linux: rede por cabo, Wi-Fi e Bluetooth (também por USB), som, discos e cartões, controles, teclas e bateria de notebook, chips dos mini-PCs Atom, velocidade do processador e máquinas virtuais (também as placas de rede AMD PCnet, DEC Tulip e VMware, que o QEMU, o VirtualBox e o VMware imitam). Pela lista pública de peças de PC, a rede por cabo sem driver cai de 3,4% para 0,6% dos PCs, o Wi-Fi que não funciona de 8,6% para 0,6% (na de 32 bits, 2,6%: ela não leva o firmware das placas Wi-Fi 6E e 7, que nunca saíram em PC de 32 bits) e o vídeo sem driver de 1,3% para 0,4%.
- O SSD dos notebooks Intel com VMD (RST) aparece: o núcleo agora liga o VMD, que dependia do MSI. Sem teste num notebook desses.
- Os firmwares que os drivers pedem, só os que podem ser distribuídos, com as licenças. Inclusive os da NVIDIA, que dão o 3D da GTX 900 em diante com o driver aberto (sem teste numa NVIDIA de verdade; na GTX 900 e na GTX 1000, sem a velocidade cheia).
- Correções de microcódigo Intel e AMD, aplicadas no começo do boot.
- No PC de 64 bits, Vulkan na AMD (RADV) e na NVIDIA (NVK) e o Zink, e o X do Xbox e do PS3 passa a desenhar pela placa de vídeo. Pela lista pública de peças, o vídeo com Vulkan sobe de 19,9% para 42,3% dos PCs.
- PS3: usa Vulkan quando a placa de vídeo tem; sem ele, OpenGL. A escolha fica no registro do PS3.
- Notebook Intel com alto-falante e microfone no processador de som (SOF): quando o HDA não acha alto-falante, o som liga de novo pelo SOF, uma vez por partida. Antes ficava mudo. Se o SOF não subir, o som volta ao HDA e o HDMI continua funcionando. Sem teste num notebook desses.
- O diagnostico.txt mostra o núcleo e se os módulos dele estão no sistema, as correções do processador, o vídeo 3D (Vulkan e OpenGL pela placa ou pelo processador), o som, os discos e os firmwares que faltaram.

### Mudado
- Atualização: o núcleo e o sistema sempre do mesmo par. Logo depois de montar o sistema, o initrd confere se ele tem os módulos do núcleo que ligou. Se não tem, a versão nova em teste volta sozinha para a anterior, também no pen drive de 1 GB, com ou sem a SCRAP-DADOS, e a entrada "Sistema anterior" do menu reinicia pela entrada normal.
- AMD de 2012 a 2015 (GCN 1 e 2) seguem no driver radeon: o 3D continua, sem Vulkan.
- O sistema não leva mais as ferramentas de compilar que vinham com o Mesa (Clang e SPIR-V): 108 MB a menos dentro dele. A construção para se o sistema, o núcleo e o initrd somarem mais de 950 MB.
- O .iso de 64 bits passa de ~730 MB para ~860 MB; o de 32 bits, de ~500 MB para ~510 MB.
- A bateria automática testa 8 placas de rede por cabo, os discos NVMe, SATA e cartão, e a atualização que volta sozinha: com o núcleo errado, sem a SCRAP-DADOS e pela entrada "Sistema anterior" no pen drive de 1 GB.

### Corrigido
- A opção Energia do painel Sistema ficava "fixa neste computador" em todo PC: o núcleo não tinha o controle de velocidade do processador. Agora tem (Intel, AMD e, nos PCs antigos, pela ACPI), e a opção vale.
- O diagnostico.txt voltou a sair completo a cada partida: desde a v0.20.0 ficava só com a linha da tela.
- O pen drive de 1 GB sem a SCRAP-DADOS não reinicia mais em laço na terceira tentativa de uma versão nova.
- Freedoom: a tela de abertura fechava o jogo uns 25 s depois de abrir (até a v0.24.3, a imagem travava no mesmo ponto). A segunda demonstração é de 3 jogadores, e o PrBoom zerava um jogador vivo quando outro renascia no lugar dele. Agora renasce só o jogador que morreu, como no Doom original.

## [0.24.3-beta] - 2026-12-22

### Corrigido
- Tela em qualquer PC: o menu aparecia em 2 das 7 placas de vídeo virtuais testadas, e agora aparece nas 7, também no modo de compatibilidade. Placa sem driver usa a tela que o próprio PC montou, desenhada pelo processador ("vídeo sem aceleração" no painel).
- Um driver de vídeo que desliga essa tela e depois falha faz o PC reiniciar sozinho uma vez, já sem ele. Isso fica anotado na SCRAP-DADOS, por placa, até a próxima versão. Testado com a placa VMware do QEMU.
- Modo de compatibilidade: agora ele deixa o driver da placa de vídeo de lado e usa a tela que o PC montou. Antes só trocava quem desenha e continuava dependendo do driver. Sem o driver, a imagem fica na resolução que o PC montou, às vezes menor, e o som não sai pela TV nem pelo monitor (HDMI e DisplayPort): para isso, use o modo normal. Pelo fone e pelas caixas de som, o som continua, também no PC Intel (sem teste num PC Intel de verdade).
- VirtualBox: o driver da VMware fica de lado, e o menu usa a tela simples. Testado com o QEMU se apresentando como VirtualBox; ainda sem teste no VirtualBox de verdade.
- Tecla apertada durante o "CARREGANDO..." não aparece mais escrita no canto da tela.
- README, documentos e site diziam que a NVIDIA funciona. O 3D vai até a GTX 750; da GTX 900 em diante, só a imagem, até a v0.25. O PS3 só é desenhado pela placa de vídeo nas Intel da 6ª geração em diante.

### Mudado
- Com o driver de vídeo carregado, o "CARREGANDO..." aparece logo que ele assume a tela, sem o intervalo preto de antes.
- "Iniciar mostrando as mensagens" usa modo gráfico. Vale para instalação nova, porque a atualização não troca o menu de partida.
- Suspender na tela simples usa a suspensão leve, que mantém a imagem ao acordar.
- O `diagnostico.txt` diz qual tela está em uso e por quê.
- A bateria automática testa o menu em 7 placas de vídeo virtuais, com BIOS e UEFI (no 32 bits, em 3 placas e só com BIOS), e a atualização a partir da última versão publicada.

## [0.24.2-beta] - 2026-12-17

### Mudado
- CD e DVD: num jogo de vários discos, o menu mostra qual disco está no leitor. O aviso diz "Disco 2 de Final Fantasy VII no leitor", e na fileira aparece "disco 2 no leitor" embaixo do nome. Antes os discos de um jogo apareciam iguais, porque o nome perdia o "(Disc 2)".
- A bateria automática agora confere o número no aviso, com um disco de teste que se apresenta como o disco 1 de Final Fantasy VII.

## [0.24.1-beta] - 2026-12-16

### Mudado
- CD e DVD: na volta de um jogo do disco, o menu não lê o disco de novo. Ele usa o que já tinha lido (guardado até o disco sair do leitor ou o PC desligar), e a fileira já abre no Disco, sem deslizar até ele. Um disco que o leitor não consegue ler (riscado, de GameCube ou de Wii) também não é tentado de novo a cada volta: antes eram 3 tentativas, uns 6 segundos de barulho no leitor.
- A bateria automática agora confere a volta do jogo do disco: o disco lembrado sem nova leitura, a fileira direto no Disco e o save do cartão de memória voltando a se chamar `disco.srm` na pasta do jogo.

### Corrigido
- CD e DVD: um disco tirado do leitor antes de o menu terminar de ler continuava como "lendo". Agora o menu percebe que ele saiu, e o mesmo disco, posto de novo, ganha o aviso outra vez.
- CD e DVD: um disco com o nome gravado em outra codificação (bytes que não formam UTF-8) podia dar um nome de pasta de saves que o exFAT recusa. Agora esses bytes viram `_`.
- Ao sair ou ao abrir um jogo, o menu deixava a vigia do leitor solta, e ela podia avisar uma tela que já tinha fechado. Agora a vigia para antes. Os índices de nomes dos jogos também não ficam mais abertos dentro do emulador.

## [0.24.0-beta] - 2026-12-16

### Adicionado
- Jogar do CD ou DVD físico: com o disco no leitor do PC (interno ou USB), o item Disco aparece na frente da fileira e do carrossel, com o nome e a capa quando o jogo é conhecido, e o A abre o jogo direto do leitor. Os saves ficam numa pasta por jogo (`saves/<console>/Discos/<jogo>`), com o voltar de onde parou separado por disco. Nas duas versões: PlayStation, PC Engine CD, 3DO e Neo Geo CD; só na de 64 bits: Sega CD, Saturn e PS2. CD de música, DVD de filme e os discos que o leitor do PC não lê (GameCube, Wii, Xbox, Dreamcast) ganham um aviso. Ainda sem teste num leitor de verdade.
- O leitor de CD do PlayStation (PCSX ReARMed), desligado na v0.22.1, voltou, compilado direito.
- O nome do jogo do disco vem de um índice de códigos gerado do libretro-database (CC BY-SA 4.0), para PlayStation, PS2, Saturn e Sega CD.

### Mudado
- O kernel ganhou o SCSI genérico (`/dev/sg*`), por onde o RetroArch lê o disco.
- RetroArch: o Saturn agora chega ao leitor (o pedido de leitura rápida do Beetle Saturn mandava o `cdrom://` por um caminho que não abre o leitor).

## [0.23.0-beta] - 2026-12-15

### Adicionado
- Fileira de consoles na tela inicial (no PC): cada console com jogos aparece como uma miniatura 3D, que gira devagar e se reflete no chão, e o A mostra os jogos dele. Os consoles mais conhecidos têm a forma do próprio aparelho; os outros usam a forma da família (console de cartucho ou de disco, portátil, computador), na cor de cada um. Todos os jogos, Continuar jogando, Favoritos, Mais jogados e as coleções também estão na fileira, com miniatura própria. Ao ligar, ela já começa no console do último jogo. Com o desempenho em leve, ou num PC sem aceleração de vídeo, as miniaturas ficam paradas.
- Opção *Aparência > Tela inicial*: Consoles (a fileira, o padrão) ou Todos os jogos (o carrossel com tudo, como até a v0.22). Cada perfil guarda a sua.
- Botões da fileira e das listas: na fileira, LB/RB pula 5 e Start abre Continuar jogando; nos jogos de um console, B volta para a fileira e LB/RB passa para o console vizinho. Ao sair de um jogo, o menu volta para a lista de onde ele foi aberto.

### Removido
- O modo desktop saiu, com os programas dele: navegador, gerenciador de arquivos, editor de texto, planilha, leitor de PDF e de imagens e player de vídeo. Tudo o que o menu faz continua: os arquivos no painel, a página do celular, a pasta na rede e os downloads. Com isso o `.iso` ficou 125 MB menor na versão de 64 bits (de 857 para 732 MB) e 83 MB menor na de 32 bits (de 581 para 498 MB).
- Os arquivos que estavam na pasta `system/desktop` da SCRAP-DADOS continuam lá; nada foi apagado.

### Corrigido
- Um perfil novo aparecia com o desempenho em Fraco no painel e avisava de PC fraco nos consoles pesados até abrir o primeiro jogo. Agora ele começa no nível que o menu mediu no PC.
- O menu guardava na memória um fundo do tamanho da tela para cada console por onde passava, até trocar de perfil ou de tema (numa TV 4K, uns 33 MB cada). Agora guarda no máximo 6.

## [0.22.3-beta] - 2026-12-13

### Corrigido
- Um `.chd` solto (pela página do celular ou fora da pasta do console) ia sempre para o PlayStation. Agora o organizador lê o disco e manda para o console certo: Sega CD, Saturn, PC Engine CD, 3DO, Dreamcast, Neo Geo CD, PSP ou PS2 (conferido com discos reais de 3DO e Sega CD).
- Jogo travado no carregamento (ou congelado) não tinha saída: o Select + Start só funcionava depois que o emulador terminava de abrir. Agora, segurando Select + Start por 2 segundos, o emulador que não responder é fechado e o menu volta. A tela "Abrindo…" e o painel "Como jogar" avisam disso.
- O teste automático do boot pela BIOS antiga falhava à toa com o PC mais lento: apertava as teclas antes de a BIOS preparar o teclado, ela desistia do teclado e o menu de boot não respondia. Agora o teste espera o menu aparecer na tela. E a conferência dos jogos organizados espera até 2 minutos (com a internet lenta, o download das capas atrasa o organizador).

### Mudado
- O site agora fica neste repositório, na pasta `site/`, e o endereço mudou para https://thiagotechmaker.github.io/scrapcade.os/ (o antigo, `/scrapcade/`, deixou de existir).

## [0.22.2-beta] - 2026-11-19

Achados do teste que abre um jogo de cada console pelo menu, com um pen drive arrumado por console.

### Corrigido
- Nintendo DS não abria: o emulador (melonDS) pedia pilha executável, que o sistema recusa.
- 32X não abria na versão de 64 bits: o emulador dele (PicoDrive) só ia na de 32 bits.
- Xbox não abria: o emulador (xemu) tentava usar o vídeo do menu dentro da janela do jogo e fechava na hora. O PS3 (RPCS3) usava o mesmo caminho.
- Dreamcast e Saturn ficavam sem capa.
- A BIOS do Neo Geo (`neogeo.zip`) e outras BIOS de fliperama apareciam no carrossel como jogo.
- Na versão de 32 bits, abrir um jogo de Dreamcast, Saturn, PS2, GameCube, Wii, PSP, DS ou 3DS dizia "entra numa próxima versão"; agora diz que o console só roda na versão de 64 bits.

### Adicionado
- O teste de bibliotecas também reprova emulador com pilha executável e console sem emulador instalado.

## [0.22.1-beta] - 2026-11-18

### Corrigido
- PlayStation não abria nenhum jogo: o emulador vinha com o leitor de CD físico ligado, e esse código chama duas funções que não eram compiladas. Agora vem sem ele (os jogos de PlayStation vêm de arquivo: `.cue`, `.chd`, `.pbp`).
- ScummVM não abria (faltava ligar a biblioteca de som Ogg Vorbis).
- Na versão de 64 bits, Dreamcast, PSP e 3DS não abriam: as bibliotecas de dentro de cada emulador viravam arquivos separados que não iam para o sistema. Agora vão dentro do próprio emulador.

### Adicionado
- Teste novo (`tests/conferir-bibliotecas.py`): antes de aprovar uma versão, confere se cada programa acha as bibliotecas que pede e se cada emulador abre. Um emulador que compila mas não abre reprova a versão.

## [0.22.0-beta] - 2026-11-18

### Adicionado
- Xbox (xemu) e PlayStation 3 (RPCS3), só na versão de 64 bits. Os dois vêm dentro do sistema, das versões oficiais conferidas pelo hash. A BIOS e o MCPX do Xbox e o firmware do PS3 (`PS3UPDAT.PUP`, do site da Sony) vão na pasta `bios`; o HD vazio do Xbox é baixado do projeto xemu no primeiro jogo. Select + Start fecha os dois, como nos outros consoles.
- Consoles leves novos, nas duas versões: SG-1000, Atari 5200 e Jaguar, ColecoVision, Intellivision, Odyssey², Vectrex, 3DO e Neo Geo CD.
- Computadores antigos: MSX, Commodore 64, Amiga (com o AROS livre embutido no lugar do Kickstart) e Atari ST (com o EmuTOS livre no lugar do TOS).
- ScummVM (jogos de aventura) e EasyRPG (jogos do RPG Maker 2000/2003): o jogo é uma pasta, e o menu cria o atalho sozinho.
- Beneath a Steel Sky e Flight of the Amazon Queen nos Jogos grátis (freeware oficial, do site do ScummVM).
- Aviso na tela de abertura quando o console é pesado para o PC (o jogo abre mesmo assim).
- Modo desktop: editor de texto (L3afpad), planilha (Gnumeric) e "Imagens e prints" e "Vídeos e músicas" no menu; PDF, imagens, vídeos, músicas, textos e planilhas abrem com dois cliques no gerenciador de arquivos.
- Página do celular em inglês quando o menu está em inglês.
- Capas para Cave Story, Quake e os consoles novos: quando o nome exato não está no acervo, o menu usa o nome mais próximo.

### Corrigido
- Game Gear na versão de 32 bits: não abria (o emulador escolhido não existe nela); agora usa o PicoDrive.
- CDs de Sega CD e PC Engine CD enviados pela página ou pelo pen drive iam para a pasta do PlayStation; agora vão para o console certo, com as faixas junto. O organizador espera 10 s depois que o arquivo chega, para o `.bin` e o `.cue` do mesmo disco chegarem juntos.

### Alterado
- A atualização avisa quando a versão nova não cabe num pen drive antigo (partição do sistema de 1 GB) e diz como resolver, em vez de tentar e voltar atrás.
- Xbox 360 ficou de fora: o emulador (Xenia) ainda não roda jogos no Linux.

## [0.21.0-beta] - 2026-11-17

Esta versão junta o que estava planejado para a v0.21 e a v0.22.

### Adicionado
- Consoles novos: Master System, Game Gear, Sega CD e 32X como consoles próprios; PC Engine/TurboGrafx (cartucho e CD); Atari 2600, 7800 e Lynx; Neo Geo Pocket, WonderSwan e Virtual Boy. Os jogos de cada um vão sozinhos para a pasta certa (o CD de Sega CD e de PC Engine é reconhecido pelo disco).
- MAME 2003-Plus no fliperama, como segunda opção ao lado do FBNeo.
- PlayStation 2 (LRPS2), GameCube e Wii (Dolphin) e Nintendo 3DS (Citra), só na versão de 64 bits.
- Cave Story (NXEngine) e Quake shareware (TyrQuake) nos Jogos grátis.
- Pacote completo de filtros do RetroArch (glsl-shaders) e "Filtro do console" no painel, com os mais usados (CRT Easymode, CRT Geom, CRT Lottes, CRT Royale, LCD de portátil, xBR, ScaleFX...); os outros ficam no menu do jogo.
- Molduras opcionais nos consoles de mesa, para telas 16:9, 16:10 e 5:4.
- Coleções: nos detalhes do jogo (Y), A coloca ou tira o jogo de uma coleção, que aparece nos filtros LB/RB.
- Jogar online (netplay): hospedar ou entrar no IP de um amigo.
- Print do jogo com Select + Y (F8 no teclado), na pasta `screenshots`.
- Conquistas do RetroAchievements com a conta do usuário.
- Saves sincronizados com o Syncthing (pareamento pela página do Syncthing, porta 8384).
- Instalar ao lado do Windows: usa só o espaço livre do disco; ao ligar, um menu de 3 segundos escolhe ScrapCade ou Windows e fica no último usado.
- Navegador moderno no modo desktop (MiniBrowser do WebKitGTK, com HTTPS) na versão de 64 bits; a de 32 bits continua com o NetSurf.
- Menu e painel em inglês (Sistema > Idioma / Language).
- Fuso horário no painel (Brasília de fábrica).
- Desempenho automático: no primeiro uso o sistema mede o PC e, nos fracos, escolhe os emuladores mais leves.

### Alterado
- O boot não escreve mais nada na tela: os avisos do initrd só aparecem em "Iniciar mostrando as mensagens".
- A partição do sistema (SCRAPCADE) passa de 1 GB para 2 GB nas instalações novas, para caberem a versão de agora e a nova. Nos pen drives antigos, de 1 GB, a atualização baixa na SCRAP-DADOS e guarda a versão anterior lá; se a nova não ligar 3 vezes, o boot volta para ela.

## [0.20.0-beta] - 2026-11-15

### Adicionado
- Versão para PCs de 32 bits (i686): Pentium 4, Pentium M e Atom, com os emuladores leves (FCEUmm, Snes9x 2010, PicoDrive, gpSP) e vídeo Intel GMA 900/950/3150 (i915), AMD antigas (r300, r600) e NVIDIA (nouveau); teste automático próprio no QEMU (`tests/testar-32.sh`).
- Boot animado: as letras da logo aparecem uma a uma e uma barra de blocos corre embaixo até o sistema subir, como no fliperama do iChroma.
- "CARREGANDO..." animado ao abrir um jogo e na página do navegador durante envios e operações de arquivo.
- Troca rápida de jogo: o botão Start no carrossel abre "Continuar jogando", com a foto de onde você parou em cada jogo.
- Menu do botão de energia (Suspender, Reiniciar, Desligar). Jogando, o botão suspende; fechar a tampa do notebook também.
- Suspender no painel Sistema, voltando exatamente onde estava.
- Modo atração: a proteção de tela mostra as cenas dos jogos, com nome e console.
- Música (da pasta `music`) e sons no menu, desligados por padrão.
- PC antigo (DOS) pelo DOSBox Pure, direto do `.zip`.
- Tela de download do PortMaster no menu, com barra de progresso.
- Assistente de primeiro uso: depois do primeiro perfil, abre a Rede se o PC estiver sem conexão e diz se o controle está pronto.

### Alterado
- A atualização automática só avisa que há versão nova (baixar sozinho é uma opção do painel), e os sons do menu vêm ligados. A proteção de tela vem em 5 minutos.
- Um número de versão só (arquivo `VERSION`, em SemVer) no menu, em Informações, no `.iso` (`scrapcade-os-v<versão>-pc-64bits.iso`) e na tag.
- O atualizador compara pelo arquivo `BUILD_ID` publicado junto com a versão, e mostra a versão SemVer.
- Menu do RetroArch com as cores do ScrapCade.
- Imagem, `.iso` e atualização sabem a arquitetura: um PC de 32 bits só baixa os arquivos de 32 bits.

### Corrigido
- Nada de terminal na tela: o boot e o desligamento mandam as mensagens para um registro (`logs/boot.log`), e entre o menu e o jogo (na ida e na volta) aparece a logo com o CARREGANDO, desenhada direto na tela.
- Instalado no computador, o ScrapCade liga direto na logo; o menu de boot só aparece segurando Esc ou Shift (no pen drive ele continua aparecendo).
- O boot não pede mais a senha do administrador num terminal: ela é criada no painel, com o teclado na tela, ao ligar o SSH.
- Som: as saídas de todas as placas começam ligadas e em 80% (em muitos notebooks o alto-falante vinha mudo).
- Som pelas caixas e pelo fone, não pelo HDMI; áudio Intel pelo driver HDA clássico.
- Rede com cabo: se a placa não subir sozinha, o sistema liga a placa e pede o endereço ao roteador.
- Nintendo 64 em placas sem OpenGL 3.3 (Intel antigas): abre com o desenho pelo processador em vez de não abrir.
- Motor gráfico: a explicação muda conforme a opção escolhida (antes só falava do OpenGL ES e do software).
- Instalar no computador em PC de 32 bits com UEFI registrava o arquivo de boot de 64 bits.
- Scripts do sistema salvos no git sem permissão de execução: quem clonasse o repositório gerava uma imagem que não ligava.
- Informações e a tela de abrir jogo mostram o emulador que está instalado (na versão de 32 bits apareciam os de 64).

## [0.19.0-beta] - 2026-11-15

Publicada com a tag `v202611151519`, depois renomeada para SemVer.

### Adicionado
- Half-Life pelo Xash3D FWGS, com as bibliotecas do hlsdk-portable; os dados vêm da cópia da Steam do usuário (`roms/halflife/valve`).
- Painel Sistema em seções: Jogos, Jogando, Aparência, Controle e som, Tela e energia, Rede e Sistema.
- Ordenar jogos, consoles vazios, capas de novo, limpar "Continuar jogando", voltar de onde parou, filtro de imagem (nenhum, liso, TV de tubo), proporção, run-ahead, FPS na tela, emulador de cada console, relógio 12/24 h, voltar tudo ao padrão.
- Proteção de tela e desligar sozinho.

### Alterado
- Bateria de testes com segunda tentativa em todos os trechos do QEMU.

## [0.17.0-beta] - 2026-11-15

Publicada com a tag `v202611150727`, depois renomeada para SemVer.

### Adicionado
- Console Doom (PrBoom) e o Freedoom nos Jogos grátis, com capas feitas das telas dos próprios jogos.
- Aviso na tela quando um jogo não abre.
- Ejetar pen drive.

### Alterado
- Gerenciador de arquivos com o visual do fliperama do iChroma: abre nas pastas de jogos, Y mostra as ações (com Clonar) e X cola.

## [0.16.0-beta] - 2026-11-15

Publicada com a tag `v202611150307`, depois renomeada para SemVer.

### Adicionado
- PortMaster no console Ports.
- Gerenciador de arquivos, jogos grátis de licença livre, cópia dos saves no pen drive, "Continuar jogando".
- Atualização em segundo plano, que só avisa para reiniciar.
- Logo do ScrapCade OS no boot (BIOS e UEFI) e letras de pixel no tema 8 bits.

### Corrigido
- Duas atualizações ao mesmo tempo, confirmação da versão nova antes de ligar e download repetido.

## [0.15.0-beta] e anteriores - 2026-11-11 a 2026-11-14

Primeiras versões: sistema em Buildroot que liga por BIOS e UEFI, menu ScrapCade em C++/SDL2, perfis com avatar, temas, Wi-Fi, Bluetooth, Samba, SSH, BIOS dos consoles, instalador para o HD, .iso único, atualização A/B e bateria de testes automática.
