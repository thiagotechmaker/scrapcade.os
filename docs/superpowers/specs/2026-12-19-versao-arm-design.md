# Versão ARM, começando pelo Raspberry Pi 4 e 5: desenho (v0.26)

Aprovado pelo usuário em 19/12/2026. O caminho ("um sistema só para os aparelhos ARM de 64 bits") foi escolhido por ele
no mesmo dia. O aparelho de teste é o Raspberry Pi 5 dele. Os drivers do PC de 64 bits são outro desenho e saem antes,
na v0.25; nada aqui depende deles.

## Para que serve

Levar o ScrapCade para fora do PC. Quem tem um Raspberry Pi grava um cartão, liga na TV e joga, sem configurar nada nem
ver terminal, como já é no PC. O Raspberry é o primeiro aparelho ARM: os próximos usam o mesmo sistema e trazem só a
parte que liga a placa. Também serve de base para a versão física em ARM que o usuário anunciou em 24/11/2026.

## O que a pessoa vê

- **Gravar.** Um arquivo só, `scrapcade-os-v0.26.0-beta-raspberry-pi.img.xz`, para o Pi 4 e o Pi 5. Grava com o
  Raspberry Pi Imager ou o balenaEtcher num cartão SD, pen drive ou SSD de 4 GB ou mais.
- **Ligar.** Aparece a logo do ScrapCade e depois o menu, sem o arco-íris do Raspberry e sem texto. No primeiro boot, o
  resto do cartão vira a partição de jogos (SCRAP-DADOS), como no pen drive do PC.
- **Menu.** O mesmo do PC: fileira 3D, painel, página do celular, português e inglês, CD e DVD num leitor USB.
- **Painel Sistema.** Sem "Instalar no disco do computador" (o cartão já é o sistema) e sem "Suspender" (o Pi não
  suspende). Os avisos dizem "este aparelho", e as informações mostram o modelo, como "Raspberry Pi 5 Model B".
- **Botão de energia do Pi 5.** No menu, abre as opções de energia. Jogando, fecha o jogo e volta ao menu; o ponto do
  jogo é salvo sozinho, como hoje ao sair. *(Minha decisão: no PC ele suspende, e o Pi não suspende.)*
- **Atualizar.** A mesma tela do PC. Se a versão nova não ligar, o Pi volta sozinho para a de antes, e o menu avisa:
  "A versão nova não ligou neste aparelho. O ScrapCade voltou para a v0.26.0-beta." Antes de reiniciar, a tela diz: "Se
  ficar tudo preto por mais de 5 minutos, tire da tomada e ligue de novo: a versão de antes volta."
- **Voltar para a versão anterior.** Item novo na tela de atualização, só no ARM. *(Minha decisão: no PC isso fica no
  menu do GRUB, que o Pi não tem.)*
- **TV 4K.** O menu e os jogos usam 1080p, e a TV amplia. *(Minha decisão: 4K tem quatro vezes mais pontos para o vídeo
  do Pi desenhar, sem ganho num jogo antigo.)*
- **Pi que não liga pelo cartão.** O site ensina a atualizar o firmware gravado na placa com o Raspberry Pi Imager. O
  ScrapCade nunca mexe nesse firmware.

## Consoles

| Consoles | Pi 5 | Pi 4 |
|---|---|---|
| Os leves (de Atari a Neo Geo), MSX, C64, Amiga, Atari ST, DOS, ScummVM, RPG Maker | entram | entram |
| PlayStation, Nintendo DS | entram | entram |
| Nintendo 64, Dreamcast, PSP | entram | entram, com aviso de pesado |
| Saturn | entra; o aviso depende da medição | entra, com aviso de pesado |
| PS2, GameCube, Wii, 3DS | só pela regra abaixo | o mesmo que o Pi 5, com aviso |
| PS3, Xbox | fora | fora |
| Doom, Quake, Cave Story, Half-Life, PortMaster | entram | entram |

**Regra para PS2, GameCube, Wii e 3DS** (a mesma ideia da decisão de 18/11 sobre o Xbox 360): o console entra se pelo
menos um jogo rodar no Pi 5 do usuário a 95% da velocidade ou mais, por 2 minutos seguidos, sem falha no som. Se só
parte dos jogos testados consegue, entra com o aviso de pesado. Se nenhum consegue, fica de fora.

Jogo de um console que não existe nesta versão mostra "O PlayStation 3 só roda no ScrapCade OS para PC de 64 bits.",
tanto na lista quanto no disco.

## Objetivos

- O Pi 5 do usuário liga pelo cartão SD e por USB e chega ao menu sem nenhum texto na tela.
- Funcionam nele: imagem e som pelo HDMI, rede por cabo, Wi-Fi, Bluetooth, controles USB e Bluetooth.
- Os consoles da tabela, com a velocidade de cada um medida no Pi 5 e escrita no site.
- A atualização pelo painel nunca deixa o cartão sem ligar, nem com falta de luz no meio. Isso é provado com versões
  quebradas de propósito.
- Outro aparelho ARM entra no futuro só com a pasta de partida dele, sem outro arquivo de sistema.
- As versões de PC continuam iguais para quem usa.

## Fora desta versão (não-objetivos)

- Outras placas ARM (Orange Pi, Rock), Pi 3 ou mais antigo, Pi Zero e ARM de 32 bits.
- Celular: nele não dá para trocar o sistema. Seria um app Android, outro projeto.
- PS3, Xbox e Switch no ARM. Os emuladores de PS3 e de Xbox já têm programa para ARM, mas o Pi é fraco para eles: pelos
  relatos, o PS3 no Pi 5 só roda alguns jogos, com overclock e imagem de 272 linhas, e não achei teste de Xbox. Voltam à
  conversa com uma placa ARM mais forte.
- Botões ligados direto nos pinos do Pi, telas pequenas de pinos e TV de tubo. Se a versão física precisar de botões
  nos pinos, isso vira um desenho próprio.
- Overclock e copiar o sistema do cartão para um SSD pelo menu. Quem quer SSD grava a imagem direto nele.

## O que faria isto falhar, mesmo funcionando (anti-objetivos)

- Um cartão que não liga depois de atualizar. Regravar apaga o cartão inteiro, com os jogos e os saves.
- Tela preta sem explicação, ou texto de sistema aparecendo.
- O Pi baixar arquivos do PC, ou o PC baixar os do Pi.
- A versão de PC mudar, ficar maior ou atrasar por causa do ARM.
- Prometer console que roda mal sem avisar.

## Regras que continuam valendo

- Nenhum jogo, BIOS ou firmware de console vai junto.
- Nada de terminal na tela, e todo texto em português e inglês.
- Nada ajustado para um aparelho só: o que muda por aparelho fica na pasta de partida dele ou no `aparelho.h`.
- Imagens e ícones com licença livre, sem logotipo de marca.
- Tela nova ou diferente passa antes pela aprovação do usuário.
- Só sai o que passou nos testes, e junto com a versão de PC.

## Como está hoje (o que a construção usa)

- **Compilação.** Buildroot 2026.02.3, uma receita por tipo de PC em `external/configs/`, e os scripts
  `build-x86_64.sh` e `build-i686.sh`. O compilador pronto é o do Bootlin 2025.08-1; existe o mesmo para aarch64. A
  primeira compilação de tudo somou 1,9 h na de 64 bits e 3,4 h na de 32.
- **Pastas.** `external/board/common/rootfs-overlay` já vale para todos. `external/board/x86_64/` tem o que é do PC,
  mas também o que o Pi usaria igual: o `initramfs/` e parte do `post-build.sh` e do `post-image-efi.sh`.
- **Partida.** O `init` procura `boot/tos.squashfs` em todos os discos, inclusive `mmcblk` (cartão SD). Ele prefere USB
  e só olha os outros discos depois de 8 s, a menos que o GRUB diga a partição certa (`tos.uuid=`).
- **Dados.** O `S00dados` cria a SCRAP-DADOS no espaço livre do disco do sistema e já trata `mmcblk` e `nvme`. Para
  achar uma que já existe, pega a primeira com esse nome em qualquer disco.
- **Atualização.** O `tos-atualizar` escolhe os arquivos pelo `uname -m` e troca os nomes dentro de `/boot/boot`. O
  `init` conta três tentativas e desfaz a troca. Se nem o núcleo novo liga, a saída é o menu do GRUB.
- **Emuladores.** 46 núcleos. Só `citra`, `dolphin` e `lrps2` dizem depender de `BR2_x86_64`, e isso é regra da nossa
  receita: o código dos três tem ARM de 64 bits. O do PS2 (`lrps2`) ganhou recompilador para ARM, e o projeto dele já
  compila para Linux ARM com OpenGL ES 3.1, que o Pi tem. (O desenho do CD/DVD, de 15/12, dizia que o PS2 não existe no
  ARM; vale este.) O `pcsx_rearmed`, o `mupen64plus-next`, o `melonds` e o `picodrive` também têm recompilador para ARM
  de 64 bits, mas o `platform=unix` de hoje não liga todos.
- **RetroArch.** Compilado com OpenGL de PC, sem OpenGL ES e sem Vulkan.
- **Menu.** Só entende PC em: nome do processador (`model name`, que não existe no ARM); nota de desempenho (núcleos
  vezes GHz, que dá "Médio" tanto no Pi 5 quanto no Pi 4); avisos "este PC" e "só roda no ScrapCade OS de 64 bits"
  (este decidido por `sizeof(void *) == 4`); instalar e suspender.
- **Raspberry no Buildroot.** Núcleo do Raspberry Pi fixado num commit (Linux 6.12.61, a mesma série do PC, que usa a
  6.12.47). Pela documentação oficial, o `bcm2711_defconfig` gera um núcleo que liga no Pi 4 e no Pi 5, com páginas de
  4 KB. Nele, SquashFS, OverlayFS, exFAT e o leitor de CD são módulos, e não há suspensão.
- **Vídeo do Pi.** O Mesa 26.0.1, que já usamos, dá OpenGL ES 3.1 e Vulkan 1.3 no Pi 4 e no Pi 5.
- **Tentativa única do Pi.** O reinício com a marca `tryboot` faz o Pi ler o `tryboot.txt` no lugar do `config.txt` uma
  vez só. A marca some antes de o sistema ligar; qualquer queda volta ao `config.txt`. A opção `os_prefix` escolhe a
  pasta de onde saem o núcleo, o initrd, o `cmdline.txt` e as descrições da placa.
- **Firmware do Pi.** No Pi 5 ele fica gravado na placa, e cada aparelho tem uma versão. Os de 2025 e do primeiro
  semestre de 2026 tiveram defeito com o initrd que o Pi procura sozinho (`auto_initramfs`) junto do `os_prefix`. Com a
  linha `initramfs` escrita no `config.txt`, um usuário do fórum do Raspberry relatou que funciona.

## Caminhos considerados

1. **Escolhido pelo usuário: um sistema só para ARM de 64 bits, com a partida trocada por aparelho.** A primeira imagem
   já serve para o Pi 4 e o Pi 5, e outra placa entra sem refazer o sistema. Em troca, não fica afinado para o
   processador do Pi 5.
2. Um sistema feito só para o Pi 5. Tira o máximo do processador dele, mas cada aparelho novo pede compilar tudo de
   novo, mais um arquivo de uns 500 MB e mais uma bateria por versão.
3. O menu do ScrapCade por cima do Raspberry Pi OS. Descartado: liga mais devagar, mostra texto na tela, e as
   atualizações dele podem quebrar as nossas.

Para atualizar sem risco havia dois jeitos: duas pastas na mesma partição (escolhido) ou duas partições de sistema, que é
o modo oficial do Pi. Duas partições separam melhor uma versão da outra, mas mostram uma unidade a mais no Windows e
gastam mais uma das quatro partições da tabela. *(Minha decisão.)*

## Decisões de como fazer

1. **Pastas e nomes.**
   - Receita `external/configs/tos_arm64_defconfig`, script `build-arm64.sh [BUILD_ID]` (como o de 32 bits) e saída em
     `output/arm64`.
   - `external/board/arm64/` guarda o que vale para todo ARM. `external/board/arm64/rpi/` guarda a família Raspberry:
     `config.txt`, `cmdline.txt` e a montagem da imagem. A família se chama `rpi`, e esse nome fica gravado no cartão
     para o atualizador saber o que baixar.
   - O que PC e ARM usam igual sai de `external/board/x86_64/` para `external/board/common/`: o `initramfs/`, a montagem
     do initrd e a parte do `post-build.sh` sem GRUB. O initrd do PC tem que sair com os mesmos arquivos de antes, fora
     o `init`, que ganha a decisão 6.
2. **Processador.** Compilar para o Cortex-A72 (Pi 4): roda também no Pi 5 e nas placas de 64 bits mais novas. Se um
   emulador pesado, compilado para o Cortex-A76 (Pi 5), render 10% a mais num jogo que não chega à velocidade normal,
   entra uma segunda cópia só dele, e o `tos-jogar` escolhe pelo processador.
3. **Núcleo do Linux.** O do Raspberry que o Buildroot fixa, com o `bcm2711_defconfig` e um fragmento nosso. O
   fragmento leva, embutido no núcleo (o nosso initrd não carrega módulos), tudo o que o `init` usa: SquashFS com zstd,
   OverlayFS, exFAT, FAT, leitor de CD e cartão SD. Leva também os controles, o som USB e os adaptadores USB de Wi-Fi,
   Bluetooth e rede do fragmento do PC, e o que a máquina virtual de teste pede (PCI genérico e virtio). Vão junto as
   descrições de placa de todas as variantes do Pi 4 e do Pi 5, inclusive a do chip mais novo do Pi 5 (D0). Os módulos
   do núcleo ficam dentro do sistema, como no PC. Quando houver outra família, os dela entram ao lado, porque cada
   núcleo usa uma pasta com o nome da sua versão.
4. **Vídeo.**
   - Mesa com os drivers do Raspberry (V3D e VC4) e o desenho pelo processador, para a máquina virtual. Sem X11.
   - Tudo em OpenGL ES 3.1: menu, RetroArch e os núcleos que usam a placa de vídeo. A receita do PC não muda.
   - Os núcleos com recompilador para ARM de 64 bits são compilados com ele ligado; a construção confere um por um.
   - Vulkan só entra se a medição mostrar que um emulador pesado precisa dele.
   - Os drivers de vídeo de outras placas entram junto com a família delas, no mesmo sistema.
5. **Organização do cartão.**

   ```
   SCRAPCADE (FAT32, 2 GB, tabela MBR, tipo 0x0C)
     config.txt       qual pasta liga (os_prefix=a/)
     tryboot.txt      só existe quando há uma versão para experimentar
     start4.elf, fixup4.dat e a licença deles     partida do Pi 4; a atualização nunca mexe neles
     a/  b/           uma versão completa em cada: tos.squashfs, núcleo, initrd, descrições da placa, cmdline.txt e a
                      cópia do config.txt dela
   SCRAP-DADOS (exFAT, o resto): criada no primeiro boot
   ```

   O `config.txt` e o `tryboot.txt` dizem o initrd por extenso (linha `initramfs`), nunca pelo modo automático, por
   causa do defeito do firmware descrito acima. O `config.txt` tem sempre 512 bytes, completados com comentário: trocar
   o conteúdo é gravar um setor só, e ele nunca fica pela metade.

6. **Achar o sistema e os jogos certos.**
   - Cada `cmdline.txt` diz a pasta (`tos.pasta=a`), e é o atualizador que escreve a letra ao gravar a versão. O `init`
     monta o `tos.squashfs` dela, sem a espera de 8 s. Um pen drive do ScrapCade de PC ligado no Pi nunca é confundido
     com o sistema, porque nele o arquivo fica em `boot/`.
   - Com dois ScrapCade de ARM ligados (cartão e USB), vale o de onde o Pi ligou. O próprio Pi informa isso ao Linux, em
     `/proc/device-tree/chosen/bootloader/boot-mode`.
   - No ARM, o `S00dados` prefere a SCRAP-DADOS do mesmo disco do sistema. No PC a escolha continua como hoje, para os
     jogos de ninguém trocarem de disco depois de atualizar.
7. **Atualizar sem risco.** A pasta em uso nunca é alterada.
   - Baixar para a outra pasta, conferir o SHA-256, e só então criar o `tryboot.txt` apontando para ela. Ele é a cópia
     do `config.txt` que a versão nova traz, então cada versão pode mudar os próprios ajustes de partida.
   - Reiniciar pelo menu usa a tentativa única. Tirar da tomada antes disso liga a versão de sempre.
   - Quando a nova chega ao menu (o `tos-atualizar confirmar` de hoje), o conteúdo do `tryboot.txt` é gravado por cima
     do `config.txt`, no mesmo lugar do arquivo, e o `tryboot.txt` sai. A pasta antiga passa a ser a anterior.
   - Se ela não chega ao menu, o vigia de hardware reinicia o Pi, que volta à pasta antiga. O tempo é de 90 s ou três
     vezes o boot medido, o que for maior. *(Minha decisão: sem o vigia, a tela ficaria parada até alguém tirar da
     tomada.)*
   - Quem liga o vigia é o nosso `init`, e só na tentativa única. Pedir isso pelo `config.txt` não serve: os firmwares
     anteriores a junho de 2025 não têm o recurso. Se o núcleo travar antes do `init`, a tela fica preta até a pessoa
     tirar da tomada, e aí volta a versão antiga, porque a tentativa única já foi gasta.
   - Uma versão que falhou não é baixada nem tentada de novo sozinha, e não conta como anterior. Pelo painel, a pessoa
     pode insistir.
   - "Voltar para a versão anterior" usa o mesmo caminho: experimenta a outra pasta e confirma ao chegar ao menu. Só
     aparece quando existe uma anterior completa.
   - O PC continua com o jeito dele.
8. **Arquivos publicados.** O sistema é `tos-arm64.squashfs`, um para todo ARM. A partida da família é
   `partida-arm64-rpi.tar.gz`: núcleo, initrd, descrições da placa, `cmdline.txt` e `config.txt`. Mais o
   `SHA256SUMS-arm64` e a imagem. Se a versão publicada não traz os arquivos do aparelho, o atualizador responde "em
   dia". Vale para todos.
9. **Relógio.** O Pi perde a hora quando sai da tomada, e com a data errada os downloads por HTTPS falham. O sistema
   guarda a hora na SCRAP-DADOS ao desligar e de hora em hora. Ao ligar com a data atrasada, usa a maior entre a
   guardada e a da compilação, até a internet acertar.
10. **Menu.** Um módulo novo, `aparelho.h`, sem SDL como o `disco.h`, responde: PC ou ARM e de que família, modelo,
    processador, nota de desempenho, o que o painel mostra e quais consoles são pesados. No ARM a nota vem do
    processador: Pi 5 "Médio", Pi 4 "Fraco". A receita ARM leva também os núcleos leves do 32 bits (FCEUmm, Snes9x 2010
    e gpSP), que o "Fraco" usa. No PC, as respostas são as de hoje. O `S98diagnostico` passa a anotar também o modelo e
    a versão do firmware da placa.
11. **Programas prontos.** Syncthing no binário oficial para arm64, com o hash conferido. PortMaster com as informações
    do aparelho ARM no `control.txt`; os ports dele são feitos principalmente para ARM.
12. **Publicação.** O `publicar-versao.ps1` ganha o conjunto ARM, como já faz com o de 32 bits: exige a bateria aprovada
    e aceita publicar sem ele, com uma opção. README, ROTEIRO e site ganham a versão ARM. O botão novo do site passa
    antes pela aprovação do usuário.
13. **Licenças e marcas.** A licença do firmware do Raspberry permite distribuir sem mudança, com o aviso junto: ele
    vai no cartão. "Raspberry Pi" aparece só como texto, sem o logotipo.

## Testes

- **Sem tela, no PC que compila.**
  - `aparelho.h` com arquivos de exemplo de Pi 5, Pi 4, placa ARM desconhecida e PC.
  - O atualizador num cartão de mentira (uma pasta): para cada ponto em que a luz pode cair, o teste confere qual pasta
    ligaria e que ela está completa. Cobre também o hash errado, a versão publicada sem ARM, a versão que falhou e a
    volta para a anterior.
  - A escolha da SCRAP-DADOS com dois discos.
- **Máquina virtual ARM** (`tests/testar-arm64.sh`), com o núcleo, o initrd e o sistema da imagem de verdade. Aqui o PC
  traduz cada instrução ARM, então ela é bem mais lenta que as de PC, e a bateria é curta, com meta de 60 minutos:
  primeiro boot, menu, SCRAP-DADOS criada, página web, um jogo leve abrindo e fechando, disco falso de PlayStation,
  atualização boa e atualização quebrada pelo servidor falso, e as fotos comparadas com as referências. O teste faz o
  papel do firmware: lê o `config.txt` ou o `tryboot.txt` e liga a pasta que ele manda. Grava `teste/aprovado-arm64`.
- **No Pi 5 do usuário.** O que a máquina virtual não mostra.
  - Ele confere: ligar pelo cartão e por USB, logo sem texto, imagem e som, Wi-Fi, controle USB e Bluetooth, botão de
    energia e o cooler ligando sozinho.
  - Pela rede, daqui: registros pela página web e, com o SSH ligado por ele no painel, a velocidade de cada console, a
    temperatura depois de 10 minutos de jogo pesado e as atualizações quebradas (núcleo que trava cedo, sistema que não
    chega ao menu, tomada tirada no meio). A senha quem digita é ele. A versão do firmware da placa dele fica anotada.
  - A velocidade é medida com o limite de quadros desligado, com os jogos dele, três vezes por jogo e sem mais nada
    rodando. Medição com o processador reduzido por calor ou fonte fraca não vale.
  - É obrigatório na primeira versão e sempre que mudarem núcleo, vídeo ou emulador pesado. Nas outras, basta a máquina
    virtual.
- **PC.** As duas baterias de hoje, sem nenhuma tela diferente.
- **Pi 4.** Ninguém testou: o site diz isso até alguém confirmar.

## O que depende do usuário

- O ok para baixar, cerca de 530 MB: compilador aarch64 (87 MB, toolchains.bootlin.com), núcleo do Raspberry (uns
  230 MB, estimativa minha: o servidor não diz o tamanho; github.com/raspberrypi/linux), firmware de partida (190 MB,
  github.com/raspberrypi/firmware), Wi-Fi e Bluetooth do Pi (1 MB, github.com/LibreELEC), Syncthing arm64 (12 MB,
  github.com/syncthing) e a máquina virtual ARM (11 MB, pacote do Ubuntu).
- Um cartão SD ou pen drive de 8 GB ou mais que possa ser apagado, e o Pi 5 com cooler, HDMI e cabo de rede.

## O que fica para quem constrói

- Os nomes exatos das opções do núcleo, e como a logo aparece cedo (driver de vídeo embutido no núcleo, por exemplo).
- As opções de cada núcleo do RetroArch no ARM e quais saem se não compilarem, sempre avisando o usuário.
- Como limitar a 1080p sem apagar a tela de um monitor que não tem 1080p.
- Como passar a marca da tentativa única (o `reboot` do BusyBox não aceita argumento) e como desligar o vigia ao
  confirmar.
- Como o som sai pelo HDMI do Pi, que usa outro driver, e se o `acpid` recebe o botão de energia, que no Pi chega como
  tecla e não por ACPI.
- Como a chave do SSH dos testes chega ao Pi sem abrir brecha pela página web ou pelo compartilhamento.
- Se o Saturn fica com o emulador de hoje ou ganha um mais leve para ARM, conforme a medição.
- O texto final dos avisos, com a tradução no `data/en.txt`.
