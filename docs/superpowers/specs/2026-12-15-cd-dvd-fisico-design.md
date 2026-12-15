# Jogar do CD ou DVD físico: desenho (v0.24)

Aprovado na conversa de 15/12/2026. Pedido de knight133 na [issue #1](https://github.com/thiagotechmaker/scrapcade.os/issues/1)
("physical disc support from cd and dvd burned or original games"). O usuário decidiu que vale para o ScrapCade OS
(x86, agora) e para a versão ARM que ele está montando (depois).

## Para que serve

Quem ainda tem os discos, originais ou gravados, põe o disco no leitor do PC e joga, como num console. Não precisa
copiar arquivo nem abrir o menu de um emulador.

## O que a pessoa vê

- **Pôr o disco.** Em poucos segundos (o tempo de o leitor girar e ler) aparece o item **Disco** na frente da fileira
  de consoles e um aviso curto, por exemplo "Disco de PlayStation no leitor". Se a tela inicial está na frente, sem
  painel aberto, a seleção vai para o Disco. Se há um painel ou uma lista aberta, só aparece o aviso.
- **O item.** O texto é o nome do jogo quando o disco é reconhecido; senão, "Disco de PlayStation" (ou o console
  certo). A linha de baixo diz "no leitor". A imagem é a capa do jogo quando ela existe. Sem capa, é a miniatura de
  disco que a fileira já tem, na cor do console, girando como as outras. *(Minha decisão: a capa entra no lugar da
  miniatura 3D, sem giro, do mesmo tamanho; nos lados ela encolhe e escurece como os outros itens.)*
- **A.** Abre o jogo direto do disco, com a mesma tela "Abrindo..." dos outros jogos (atalhos e aviso de PC fraco).
- **Tirar o disco.** O item some. A seleção segue a regra que a fileira já usa quando um item sai.
- **Disco que não dá para jogar.** Nenhum item: só um aviso curto dizendo por quê.
  - CD de música; DVD de filme; disco de dados ou de PC.
  - Disco que o leitor do PC não lê (GameCube, Wii, Dreamcast, Xbox, PS3), com a dica de copiar o jogo como arquivo.
  - Console que esta versão não lê pelo disco: na de 32 bits, o Sega CD (o emulador de lá não tem leitor) e os que
    só existem no 64 bits (Saturn, PS2). O aviso diz o que fazer, no tom dos avisos que já existem.
- **Saves.** Cada jogo tem a sua pasta de saves dentro da pasta daquele console (e do perfil que está jogando). Os
  discos de um mesmo jogo (Disco 1, Disco 2...) usam a mesma pasta, para o save do primeiro disco valer no segundo.
  O save volta quando o mesmo disco entra de novo, mesmo que o leitor mude de número (por exemplo, um pen drive
  ligado antes do leitor USB). Dois jogos nunca dividem o mesmo save.
- **Ligar o PC com um disco no leitor, ou voltar de um jogo do disco.** A seleção começa no item Disco. Voltar de um
  jogo de arquivo continua como hoje, mesmo com um disco no leitor. *(Minha decisão: é o que um console faz.)*
- **Jogo de vários discos.** A troca usa o controle de disco do RetroArch (Select + X, Disco: ejetar, trocar o disco
  no leitor, inserir). Isso precisa ser confirmado no teste com leitor de verdade; se não funcionar, vira limitação
  escrita no README e no ROTEIRO.
- **Tela inicial "Todos os jogos" (carrossel).** O Disco é a primeira lista do LB/RB, com um jogo só. *(Minha
  decisão, para o disco aparecer nas duas telas iniciais.)*

## Consoles

| Console | 64 bits | 32 bits | Emulador |
|---|---|---|---|
| PlayStation | sim | sim | PCSX ReARMed, com o leitor compilado de novo |
| Sega CD | sim | não (PicoDrive sem leitor) | Genesis Plus GX |
| PC Engine CD | sim | sim | Beetle PCE Fast |
| Saturn | se passar no teste | não existe | Beetle Saturn |
| 3DO | se passar no teste | se passar no teste | Opera |
| Neo Geo CD | se passar no teste | se passar no teste | NeoCD |
| PS2 | se o experimento der certo | não existe | LRPS2 |

Console que não passar no teste fica com o aviso "por enquanto, só por arquivo", e o ROTEIRO registra.

## Objetivos

- Pôr o disco, ver o item, apertar A e jogar, sem nenhuma outra tela.
- Saves separados por disco e que voltam com o mesmo disco.
- Aviso claro para todo disco que não dá para jogar.
- Funcionar com leitor interno (SATA ou IDE) e USB.
- Nada preso ao x86 no menu e no tos-jogar, para a versão ARM aproveitar depois.

## Fora desta versão (não-objetivos)

- GameCube, Wii, Dreamcast (GD-ROM), Xbox e PS3 pelo disco: o leitor de PC não lê esses discos.
- Copiar o disco para o sistema, para jogar sem o leitor (extra possível depois).
- Disco em Continuar jogando, Favoritos, Mais jogados e coleções: a chave desses itens é um arquivo, e o disco pode
  não estar no leitor. *(Minha decisão.)*
- Jogos de PC ou DOS em CD.
- Dois leitores com disco ao mesmo tempo: vale o primeiro leitor que tem disco. *(Minha decisão.)*
- iChroma: não tem leitor.
- Construir a versão ARM: ela é um projeto próprio, que ainda não está no roteiro.

## O que faria isto falhar, mesmo funcionando (anti-objetivos)

- O menu engasgar enquanto o leitor acorda e lê: a leitura não pode rodar na mesma linha de execução do desenho.
- O leitor ficar girando ou fazendo barulho por causa da vigia do menu.
- Abrir janela, terminal ou o menu do RetroArch para escolher o disco.
- Um disco apagar ou usar o save de outro.
- PC sem leitor (a maioria hoje) mudar em qualquer coisa: a fileira, as fotos da bateria e o tempo de abrir o menu
  ficam iguais.

## Como está hoje (o que a construção usa)

- **Kernel** (64 e 32 bits, `external/board/x86_64/linux-tos.fragment`): leitor SATA, IDE e USB (`BLK_DEV_SR`),
  ISO9660. **Falta o SCSI genérico** (`# CONFIG_CHR_DEV_SG is not set` nas duas compilações). O leitor de disco do
  RetroArch no Linux só fala com `/dev/sgN`: sem ele, nenhum leitor aparece.
- **RetroArch 1.22.2** já sai com `HAVE_CDROM = 1`. O caminho de um disco é `cdrom://drive<N>.cue`, em que `<N>` é o
  número do `/dev/sg` do leitor (`vfs_implementation_cdrom.c` troca o dígito de `"/dev/sg1"`). O RetroArch monta um
  `.cue` virtual com as faixas (`cdrom://drive<N>-trackNN.bin`) e lê os setores por `SG_IO`.
- **Núcleos com o leitor compilado** (o texto `cdrom://` aparece no `.so`): genesis_plus_gx, mednafen_pce_fast,
  mednafen_saturn, opera, neocd.
- **PCSX ReARMed**: desligado desde a v0.22.1 (`HAVE_PHYSICAL_CDROM=0` em `libretro-pcsx.mk`). O `cdrom.c` chama
  `dir_list_new` e `compat_strcasestr`, e o `Makefile` não inclui `deps/libretro-common/lists/dir_list.o` nem
  `compat/compat_strcasestr.o`. Com o `-z now` do sistema, o núcleo inteiro não abria.
- **LRPS2**: lê imagens pelo VFS do libretro (`pcsx2/CDVD/cdvd_flat.c`), extensões
  `elf|iso|ciso|cue|gz|chd|cso|zso|m3u|py1|py2`. O leitor como dispositivo de blocos (`/dev/srN`) entrega setores de
  2048 bytes, como um `.iso`. Não se sabe ainda se o núcleo aceita esse caminho.
- **Reconhecer o console**: o organizador já faz isso para imagens (`discKind` e `cueKind` em `organizar.h`):
  sistema `PLAYSTATION` no descritor do ISO9660 (setor 16), `SEGADISCSYSTEM`, `SEGA SEGASATURN`, o registro Opera do
  3DO (`01 5A 5A 5A 5A 5A 01`) e a primeira faixa de áudio do PC Engine CD.
- **Fileira**: os itens são ids de listas (`""` Todos, `*rec`, `*fav`, `*top`, `*col:<nome>` e os consoles). As
  regras sem SDL ficam em `fileira.h`, testadas por `tests/miniaturas/teste_fileira.cpp`. A forma `Forma::Disco` já
  existe (`mDisco(cor)` em `miniaturas.h`).
- **Abrir um jogo**: `play()` mostra "Abrindo...", grava `launchSys`, `launchRom` e `launchCore`, e o laço chama
  `tos-jogar <sistema> <rom> <núcleo>`. O menu sai durante o jogo e volta depois. O `tos-jogar` só abre se o ROM for
  um arquivo (`[ -f "$ROM" ]`) e põe os saves em `/userdata/saves/<sistema>` (ou `.../perfil-<id>`).
- **Avisos**: `toast(texto, ms)`.
- **Nomes e capas**: `meta.h` reconhece o jogo pelo CRC do arquivo, com os índices `DATA/crc/*.idx` tirados do
  libretro-database. `capas.h` baixa a capa pelo nome (thumbnails.libretro.com, `Named_Boxarts`).

## Caminhos considerados

1. **Escolhido: o menu vigia o leitor, reconhece o disco e abre o emulador pelo leitor de disco do RetroArch**
   (`cdrom://`). O PS2 lê o leitor como `.iso`. Joga na hora, sem cópia, e usa o que já está compilado.
2. Copiar o disco para o sistema antes de jogar (`.chd` ou `.bin` e `.cue`). Mais robusto e silencioso, mas obriga
   a esperar minutos, e o pedido é jogar do disco. Fica como extra futuro.
3. Abrir o menu do próprio RetroArch ("Carregar disco"). Quebra o visual do ScrapCade e a regra de nada de menu de
   emulador. Descartado.

## Decisões de como fazer

1. **Kernel**: `CONFIG_CHR_DEV_SG=y` no `linux-tos.fragment` (vale para as duas compilações).
2. **PCSX ReARMed**: um patch no pacote acrescenta os dois `.o` que faltam, e o pacote volta a
   `HAVE_PHYSICAL_CDROM=1`. O `tests/conferir-bibliotecas.py` tem que passar nas duas compilações.
3. **Vigia do leitor (menu)**: um módulo novo, sem SDL, como o `fileira.h`, que pode ser testado no PC que compila.
   - Acha os leitores em `/sys/block/sr*` e o `sg` de cada um em `/sys/block/srN/device/scsi_generic/`.
   - A cada 2 segundos, enquanto o menu está aberto (durante o jogo o menu nem roda), pergunta o estado do leitor
     com `CDROM_DRIVE_STATUS` (`/dev/srN` aberto com `O_RDONLY | O_NONBLOCK`). Sem disco, não lê nada.
   - O aviso de cada disco aparece uma vez, quando ele entra, e não a cada pergunta.
   - Quando aparece um disco, lê o índice de faixas (`CDROMREADTOCHDR` e `CDROMREADTOCENTRY`) e poucos setores de
     2048 bytes da primeira faixa de dados. Faz isso uma vez por disco, fora da linha de execução do desenho.
   - Devolve: console, código do disco, título do cabeçalho (quando existe) e o motivo, quando não dá para jogar.
4. **Regras de reconhecimento**, nesta ordem:
   - Nenhuma faixa de dados: CD de música.
   - Começo da primeira faixa de dados com `SEGADISCSYSTEM`: Sega CD (título e código no cabeçalho). Com
     `SEGA SEGASATURN`: Saturn (título e código no cabeçalho). Com o registro Opera: 3DO.
   - Descritor ISO9660 (setor 16, `CD001`) com sistema `PLAYSTATION`: ler o `SYSTEM.CNF` da raiz. `BOOT2` é PS2;
     `BOOT` é PlayStation; sem `SYSTEM.CNF`, PlayStation. O código sai do nome do executável
     (`cdrom:\SLUS_005.94;1` vira `SLUS-00594`).
   - Raiz com `IPL.TXT`: Neo Geo CD.
   - Raiz com `VIDEO_TS`: DVD de filme.
   - Faixa de dados com o texto `PC Engine CD-ROM SYSTEM` no seu segundo setor (o mesmo teste do Mednafen; quem
     constrói confere a posição): PC Engine CD. Só a primeira faixa ser de áudio não basta, porque CD de música com
     dados no fim (CD Extra) também é assim.
   - Começo de uma faixa de dados com `SEGA SEGAKATANA`: Dreamcast, que é só por arquivo.
   - Disco presente que não deixa ler a faixa de dados: "não deu para ler esse disco". O aviso lembra que o leitor do
     PC não lê GameCube, Wii, Xbox nem o GD-ROM do Dreamcast, e que disco riscado também dá esse erro.
   - O resto: "não é um disco de jogo que o ScrapCade conhece".
5. **Nome e capa**: um índice novo, de código para nome, para PlayStation, PS2, Saturn e Sega CD, tirado do
   libretro-database (o campo `serial` dos `.dat` do Redump), a mesma fonte que já dá os nomes dos jogos de cartucho.
   Os índices de CRC de hoje (`data/crc/*.idx`, só de cartucho) não têm script no repositório. Então entra um script
   novo em `scripts/`, que lê os `.dat` numa versão fixa do libretro-database, e o índice gerado vai para o
   repositório, comprimido como os de CRC. O menu não usa rede para isso. Baixar os `.dat` pede o ok do usuário antes
   (nome, origem e tamanho). Sem código conhecido, o nome é "Disco de <console>". A capa vem do `capas.h` pelo nome,
   como nos outros jogos.
6. **Item na fileira**: o id especial `*disco` entra na frente (índice 0) só quando o disco é jogável. Usa o nome, a
   capa ou a miniatura de disco na cor do console, e a ajuda de botões mostra "A jogar". No carrossel, `*disco` é a
   primeira lista do LB/RB, com um jogo só. A seleção começa no Disco quando o menu abre com disco jogável e sem
   `/tmp/tos-lista` (ligou o PC), ou quando o último jogo aberto foi o disco. Abrir o disco não grava as chaves de
   Continuar jogando e Mais jogados.
7. **Abrir**: `play()` aceita o jogo do disco. `launchRom` é `cdrom://drive<N>.cue` (com `<N>` do `sg`) ou, no PS2,
   o caminho do leitor (por um link `.iso` em `/tmp`, se a extensão importar). O caminho do RetroArch só tem lugar
   para um caractere depois de `drive`: com `sg` acima de 9, é preciso um link com número de um dígito. O menu passa
   ao `tos-jogar` o nome da pasta de saves do disco.
8. **Pasta de saves do disco**: o nome do jogo do índice, sem o "(Disc 1)" e parecidos, para os discos de um jogo
   dividirem a pasta. Sem nome, o código do disco. Sem código (PC Engine CD, 3DO, Neo Geo CD), a etiqueta do volume
   ou uma marca tirada do índice de faixas (número de faixas e tamanhos), para dois jogos sem código não caírem na
   mesma pasta.
9. **tos-jogar**: aceita ROM `cdrom://...` e o leitor do PS2, além de arquivo. A pasta de saves do disco é
   `"$SAVES/Discos/<nome>"`. Os arquivos de save de um disco ficam com um nome que não depende do número do leitor
   (o RetroArch nomeia pelo `drive<N>`). Quem constrói escolhe como (por exemplo, renomear `drive<N>.*` de e para um
   nome fixo em volta do jogo, ou um link fixo para o `sg`). Exigência: o mesmo jogo acha o seu save de novo, e dois
   jogos nunca dividem um.
10. **PS2, experimento primeiro**: testar o LRPS2 lendo o leitor. Deu certo, entra. Não deu, disco de PS2 mostra
    "PS2: por enquanto, só por arquivo", e o ROTEIRO registra. Sem mexer no código do núcleo nesta versão. *(Minha
    decisão.)*
11. **ARM**: nada no menu nem no `tos-jogar` depende do x86. O PS2 não existe lá (o emulador exige x86).

## Testes

- **Sem tela, no PC que compila**: as regras de reconhecimento com setores montados no próprio teste (PlayStation
  com e sem `SYSTEM.CNF`, PS2 com `BOOT2`, Sega CD, Saturn, 3DO, Neo Geo CD, PC Engine CD pelo índice de faixas, CD
  de música, DVD de filme, desconhecido); o código tirado do `BOOT`; a busca de código para nome; e a regra do item
  na fileira (entra na frente, sai, para onde vai a seleção) no `teste_fileira`.
- **Bateria no QEMU (64 e 32 bits)**: um leitor de CD emulado, com imagens falsas montadas na hora por um script
  Python do próprio repositório, sem baixar nada.
  - Pôr o disco: a foto mostra o item Disco.
  - Tirar o disco: o item some.
  - DVD de filme: aparece o aviso.
  - Abrir o disco: o `tos-jogar` chama o RetroArch com `cdrom://`, e o registro mostra o `.cue` virtual lido. O jogo
    não precisa abrir, porque a imagem é falsa. Se o leitor emulado do QEMU não responder a algum comando que o
    RetroArch usa, este item vira a conferência da linha de comando, e o resto fica para o leitor de verdade.
  - PC sem leitor: as fotos de hoje continuam passando.
  - Limite: o leitor do QEMU só tem uma faixa de dados, sem faixas de áudio. Música de CD e o PC Engine CD só se
    testam com leitor de verdade.
- **Jogo abrindo de verdade**: com homebrew de licença livre no leitor do QEMU, onde existir (cada download pede o ok
  do usuário, com nome, origem e tamanho), e com os discos do usuário num leitor de verdade. Cobre um disco de cada
  console que ele tiver, a troca de disco e o PS2.
- **Na hora de publicar**: o que não foi testado com jogo abrindo de verdade fica listado, e o usuário decide, como
  nos desvios da v0.23.

## O que fica para quem constrói

- As posições exatas dos cabeçalhos e dos campos de título e código.
- O formato do índice de códigos e o script que o gera.
- Onde o menu guarda o estado do disco e como a fileira refaz as listas quando ele muda.
- Como o menu passa a pasta de saves ao `tos-jogar`.
- O texto final dos avisos, no tom dos que já existem, com a tradução no `data/en.txt`.
- README, ROTEIRO, CHANGELOG e site.
