# Drivers do PC e tela em qualquer computador: desenho (v0.25)

Escrito em 19/12/2026, para a aprovação do usuário. O caminho (núcleo 6.18 com os drivers abertos) vem da resposta dele
no mesmo dia: não tem placa de vídeo para testar o driver oficial da NVIDIA, que fica para depois. O aparelho de teste é
o PC dele. A versão ARM é outro desenho e sai depois desta, na v0.26.

## Para que serve

O ScrapCade tem que ligar e funcionar no maior número de PCs possível, sem a pessoa procurar driver nem ver terminal.
Hoje faltam drivers de peças comuns, e em alguns PCs o menu nem aparece: a tela para em "CARREGANDO...". Este desenho
conserta a tela, troca o núcleo do Linux por um mais novo e completa os drivers, nas versões de 64 e de 32 bits.

## O que a pessoa vê

- **O menu aparece em todo PC que mostra a tela de partida.** Se a placa de vídeo não tem driver, ou se o driver falha,
  o processador desenha a imagem, e o painel diz "vídeo sem aceleração", como já diz hoje. Vale também nas máquinas
  virtuais, um jeito comum de experimentar antes de gravar o pen drive.
- **3D na NVIDIA da GTX 900 em diante**, 12% das placas da lista pública. Na GTX 900 e na GTX 1000 o driver aberto não
  sobe a velocidade da placa, e os consoles pesados continuam lentos.
- **Xbox e PS3 desenhados pela placa de vídeo.** Hoje o Xbox é desenhado pelo processador em qualquer PC, e o PS3
  também, nos PCs com AMD ou NVIDIA.
- **O SSD aparece** nos notebooks Intel que o escondem atrás do VMD, e o ScrapCade pode ser instalado neles.
- **Mais rede por cabo, Wi-Fi, som e controles**, inclusive os adaptadores USB de Wi-Fi mais comuns.
- **Modo de compatibilidade que resolve.** Ele deixa o driver da placa de vídeo de lado e usa a tela que o próprio PC
  montou. Hoje ele só troca quem desenha e continua dependendo do driver.
- **Nenhuma tela nova.** Só a atualização de 64 bits fica maior: cerca de 850 MB, contra 717 MB. A de 32 quase não muda
  (484 MB).

## Objetivos, com medida

| O que | Hoje | Meta |
|---|---|---|
| Placas virtuais em que o menu aparece | 2 de 7 | 7 de 7, também no modo de compatibilidade |
| Placas de vídeo da lista sem nenhum driver | 1,3% | todas com o menu, na tela simples |
| Placas de vídeo com Vulkan, na de 64 bits | 20% | 50% |
| Redes por cabo sem driver | 3,4% | menos de 0,5% |
| Wi-Fi interno que não funciona | 7,9% | cerca de 3,5% |
| Quem desenha o Xbox numa placa virtual com 3D | o processador | a placa |
| Tamanho do sistema de 64 bits | 717 MB | até 950 MB; a conta dá 850 |

A lista é a [linuxhw/DevicePopulation](https://github.com/linuxhw/DevicePopulation), de março de 2023: peças mais novas
não estão nela, e essas são justamente as que ganham com o núcleo novo.

## Fora desta versão (não-objetivos)

- Driver oficial da NVIDIA. Ele cabe por cima deste desenho quando houver uma placa para testar. Aceitar a licença dele
  é decisão do usuário.
- Velocidade cheia na GTX 900 e na GTX 1000: o driver aberto não consegue.
- Wi-Fi Broadcom antigo (BCM4311, 4312, 4318, 4321 e 4322), 3% das placas da lista: o firmware não pode ser distribuído.
- PC de 64 bits com UEFI de 32 bits (tablets e mini-PCs Atom de 2013 a 2015) na imagem de 64: eles usam a versão de 32
  bits, que já traz o carregador deles.
- Vulkan das Intel de 3ª a 5ª geração. Só o PS3 usa Vulkan, e esses PCs são fracos para ele. *(Minha decisão.)*
- Secure Boot, adaptador sem fio oficial do Xbox One, escolher a placa em notebook com duas, touchpad, tela de toque,
  webcam e leitor de digital.
- Vulkan no RetroArch e versões separadas por modelo de processador.

## O que faria isto falhar, mesmo funcionando (anti-objetivos)

- Um PC que funciona hoje deixar de ligar, ficar sem som ou perder o controle configurado.
- A tela parar em "CARREGANDO..." ou ficar preta sem saída.
- Um driver sumir sem ninguém ver, como aconteceu com o do VMD.
- O sistema passar de 950 MB: a partição de 2 GB deixa de guardar duas versões, e a volta automática se perde.
- Dizer que uma placa funciona sem alguém ter testado.

## Regras que continuam valendo

- Nenhum jogo, BIOS ou firmware de console vai junto. Firmware de placa, só o que pode ser distribuído, com a licença.
- Nada de terminal na tela, e todo texto em português e inglês.
- Nada ajustado para um modelo de PC só.
- Só sai o que passou nos testes, as duas versões de PC juntas.

## Como está hoje (o que a construção usa)

- **Receitas.** `external/configs/tos_x86_64_defconfig` e `tos_i686_defconfig`, com a mesma base de núcleo
  (`external/board/x86_64/linux.config` e `linux-tos.fragment`; a de 32 bits soma `linux-i686.fragment`) e a mesma lista
  de firmwares, escolhidos um a um. Núcleo 6.12.47, sem módulo de fora. O Buildroot 2026.02.3 já conhece a série 6.18.
- **Quem pede a tela.** O menu (SDL 2.32.10) pede o formato com transparência, ARGB8888, em `SDL_kmsdrmvideo.c`. O
  RetroArch pede sem, XRGB8888. Há drivers que só aceitam o segundo: o virtio, o das GeForce até a série 7 e, com imagem
  desenhada pelo processador, o das Intel até a 5ª geração.
- **Placas virtuais, medido na v0.24.2 em 19/12/2026:**

  | Placa virtual | Modo normal | Modo de compatibilidade |
  |---|---|---|
  | Padrão | aparece | aparece |
  | QXL | aparece | não medido |
  | virtio | parado em "CARREGANDO..."; os jogos aparecem | parado |
  | virtio com 3D | não aparece, pelo registro (não dá para fotografar) | não medido |
  | VMware ([padrão do VirtualBox para Linux](https://docs.oracle.com/en/virtualization/virtualbox/6.0/user/settings-display.html)) | parado; a página do celular também não abre | parado |
  | Cirrus | tela preta | não medido |
  | Só a tela do firmware, como num PC sem driver | parado | não medido |

  Na virtio, com as mesmas teclas, o menu deu 2.596 erros de troca de tela e nunca apareceu, e um jogo do RetroArch
  apareceu normalmente: a causa é o formato pedido.

- **Tela simples.** O `simpledrm` já está no núcleo, mas o `SYSFB_SIMPLEFB` está desligado, e ele nunca recebe a tela
  que a BIOS ou o UEFI montou.
- **Modo de compatibilidade.** A entrada do menu de partida só acrescenta `tos.seguro=1`; o `S99scrapcade` liga o
  desenho pelo processador, mas o driver da placa carrega do mesmo jeito. A bateria só testa isso na placa padrão, onde
  o modo normal também funciona.
- **X, só para o Xbox e o PS3.** O servidor não tem glamor nem DRI3, e por isso todo programa 3D dentro dele cai no
  processador. Medido com a placa virtio com 3D: o menu usa a placa, e o registro do Xbox diz `llvmpipe`.
- **Vulkan.** Só das Intel da 6ª geração em diante e o do processador (lavapipe). O RPCS3 usa Vulkan por padrão, e o
  `tos-jogar` não escolhe nada.
- **Núcleo.** `PCI_MSI` desligado, e o VMD, que o nosso fragmento pede, some da configuração sem aviso. Sem `X2APIC`, o
  próprio Linux avisa que alguns PCs Intel de 2022 em diante ligam com função reduzida.
- **Firmwares.** Do linux-firmware 20251011. Nenhum dos 431 arquivos que o driver aberto da NVIDIA pede está na imagem;
  faltam também os de Wi-Fi comuns (Intel AX210 e AX211, Qualcomm QCA6174). Os textos de licença não vão no sistema.
- **Microcódigo.** 17 MB de correções de processador vão na imagem, mas o `S02microcodigo` usa um jeito que o núcleo
  desligou: elas nunca são aplicadas.
- **Ordem da partida.** O `S00dados` monta a SCRAP-DADOS antes de o `S10udevd` carregar os drivers, e o `S10udevd`
  espera todos terminarem. O menu só abre no `S99scrapcade`.
- **Espaço.** A partição do sistema tem 2 GB (1 GB em pen drives antigos, caso em que o atualizador guarda a versão
  anterior na SCRAP-DADOS). Uma versão nova que não chega ao menu em três tentativas volta sozinha para a anterior.
- **Atualização.** O `tos-atualizar` troca o sistema, o núcleo e o initrd, e a versão anterior guarda os três dela. Ele
  não troca o menu de partida: opção nova do núcleo posta lá só chega a quem instala do zero. O núcleo é o 6.12.47 desde
  a primeira versão: atualizar mudando de núcleo nunca aconteceu.

## Caminhos considerados

1. Ficar no núcleo 6.12 e só ligar o que falta. Muda menos, mas deixa de fora os adaptadores USB de Wi-Fi mais comuns,
   as RTX 50 e parte dos notebooks novos.
2. **Escolhido: núcleo 6.18 com os drivers abertos.** É a série de longa duração mais nova, com correções até dezembro
   de 2028, e muda mais coisas de uma vez: pede mais teste.
3. O caminho 2 com o driver oficial da NVIDIA. Só vale com uma placa NVIDIA para testar.

Para escolher os drivers havia três jeitos: um a um, como hoje (foi assim que faltou tanto); todos os que existem (maior
e mais lento, com peça de servidor e de celular); ou, por tipo de peça, os que uma distribuição grande já liga, menos
uma lista de exclusões. *(Minha decisão: o terceiro. São drivers que muita gente já usa todo dia, e a lista se refaz
sozinha na próxima troca de núcleo.)*

## Decisões de como fazer

1. **Tela em quatro camadas.** Vale para as duas versões.
   - *Com driver.* O SDL pede o formato sem transparência, e só se o driver recusar pede o de hoje. É o formato que o
     RetroArch já usa em todos os jogos. Remendo em `external/board/x86_64/patches/sdl2/`.
   - *Sem driver.* `SYSFB_SIMPLEFB` ligado: a tela que a BIOS ou o UEFI montou vira a tela simples do núcleo, e o menu
     desenha nela pelo processador. A entrada "Iniciar mostrando as mensagens" da BIOS passa a pedir modo gráfico, como
     as outras: sem ele não há tela simples.
   - *Driver que falha.* Alguns drivers desligam a tela simples antes de saber se conseguem usar a placa: VMware, placas
     de servidor e as Intel mais novas. Logo depois do `S10udevd`, se havia tela simples e não sobrou nenhuma
     `/dev/dri/card*`, o sistema guarda o código da placa na SCRAP-DADOS e reinicia uma vez, agora sem carregar driver
     de placa de vídeo. Guarda por placa porque o pen drive anda de um PC para outro, e esquece quando a versão do
     ScrapCade muda, para a nova tentar de novo. Só reinicia se a anotação ficou gravada em disco: sem isso (dados só na
     memória), ele reiniciaria sem parar. Esse reinício conta como uma das três tentativas de uma versão nova, e por
     isso só pode acontecer uma vez. *(Minha decisão: custa uma partida a mais e garante a imagem sem depender de cada
     driver.)*
   - *Modo de compatibilidade.* Usa o mesmo mecanismo: com `tos.seguro=1`, nenhum driver de placa de vídeo carrega. Quem
     decide é um serviço antes do `S10udevd`, e não o menu de partida, para valer também em quem só atualiza. Sem tela
     simples (BIOS antiga sem modo gráfico), continua como hoje.
   - *Exceção: VirtualBox.* A placa padrão dele se apresenta como VMware, mas o driver avisa que fora do VMware a
     configuração "provavelmente não funciona", e nós não temos como testar. Lá ele não carrega, e fica a tela simples.
     Quem decide é o mesmo serviço, pelo nome que a máquina informa. *(Minha decisão.)*
   - Para isso, todos os drivers de placa de vídeo viram módulos, inclusive os de máquina virtual, que hoje são
     embutidos.
   - Junto vai um conserto pequeno, achado nos testes: tecla apertada durante o "CARREGANDO..." sai escrita no canto da
     tela (`^[[B`). O eco do teclado passa a ser desligado na partida.
2. **Núcleo.** A versão mais nova da série 6.18 no dia da construção (hoje 6.18.68), igual nas duas versões, com as
   opções que todo PC atual espera: `PCI_MSI`, `X2APIC`, `IRQ_REMAP`, `VMD` e IOMMU em modo de passagem.
   - *Núcleo e sistema sempre do mesmo par.* Um sistema ligado com o núcleo de outra versão fica sem nenhum módulo: sem
     imagem, rede nem som. Isso só acontece em pen drive antigo, de 1 GB, em dois casos: o initrd novo não acha a
     SCRAP-DADOS para terminar a troca, ou a pessoa escolhe "Sistema anterior" no menu da BIOS, que não sabe que ele
     está na SCRAP-DADOS. O `init` passa a conferir se o sistema tem os módulos do núcleo que está rodando; se não tem,
     põe de volta o núcleo que combina e reinicia. No segundo caso quem roda é o initrd da versão anterior, já
     publicado: por isso um serviço no começo da partida faz a mesma conferência e reinicia na entrada normal.
3. **Lista de drivers.** Um script compara a nossa configuração com a do Arch Linux da mesma série e escreve
   `external/board/x86_64/linux-drivers.fragment`, que fica no repositório. O script roda à mão, quando a série muda; a
   construção usa só o arquivo pronto.
   - *Entram, por tipo:* rede por cabo, por USB e Wi-Fi; Bluetooth; som PCI, HDA, USB, Intel e AMD; discos, cartões e
     leitores de cartão; controles; vídeo; teclas, bateria e energia de notebook; os chips dos tablets e mini-PCs Atom;
     frequência do processador; disco, rede, vídeo e teclado das máquinas virtuais (KVM, VMware, VirtualBox e Hyper-V).
   - *Ficam de fora:* rede e disco só de servidor, InfiniBand, chips de placa ARM, sensores, TV, webcam e o que só serve
     para apontar.
   - *Embutido* é só o que o initrd precisa para achar o próprio sistema (discos, USB, leitor de CD, cartão, VMD, discos
     virtuais e sistemas de arquivos), porque ele não carrega módulos. O resto é módulo.
   - A construção para se uma opção pedida não estiver na configuração final. As que não existem em 32 bits ficam numa
     lista curta, com o motivo.
4. **Firmwares.** Vai o que os drivers da imagem pedem (`modinfo -F firmware`), com os atalhos do `WHENCE`. Uma lista
   escrita completa os que não declaram direito: Wi-Fi da Intel (a versão mais nova que existir), Qualcomm e som SOF.
   Fica de fora o que é de servidor. Arquivo que faltar no pacote de hoje vem avulso do repositório oficial, com o hash
   conferido. A de 32 bits não leva os firmwares de peças que nunca saíram em PC de 32 bits (NVIDIA da GTX 16 em diante,
   Wi-Fi 6E e 7, Intel Xe). Os textos de licença vão para dentro do sistema.
5. **3D, na de 64 bits.**
   - O Mesa ganha o Vulkan da AMD (RADV), o da NVIDIA (NVK) e o Zink, que ele mesmo usa para o OpenGL da GTX 16 em
     diante. O Buildroot tem opção só para o Zink; os dois Vulkan entram pelo `external/external.mk`, sem mexer na pasta
     do Buildroot. O NVK é escrito em Rust: precisa do `bindgen`, que tem receita, do `cbindgen`, que ganha uma, e de
     seis bibliotecas pequenas.
   - O servidor X ganha glamor e DRI3 (falta a `libepoxy`).
   - O PS3 usa Vulkan quando existe uma placa com Vulkan de verdade e OpenGL quando não existe; nunca o Vulkan do
     processador. Quem responde é um programa pequeno, `tos-video`, que pergunta ao Vulkan e ao OpenGL que placa está em
     uso. O `tos-jogar` muda só essa opção do RPCS3 e respeita o resto. O Xbox continua em OpenGL.
6. **AMD de 2012 a 2015** (GCN 1 e 2, 3,9% da lista). Continuam no driver `radeon`, como hoje, e isso fica escrito na
   configuração, para uma versão futura do núcleo não trocar sozinha. Em troca, ficam sem Vulkan. *(Minha decisão: não
   trocar o driver de quem já funciona.)*
7. **Som.** O jeito clássico (HDA) continua sendo o primeiro, e nada muda onde ele funciona. Se nenhum alto-falante
   aparece e o PC tem processador de som da Intel ou da AMD, um serviço recarrega o som no modo automático do núcleo,
   com o firmware SOF e as receitas do ALSA (UCM). Nenhum PC nosso tem esse som: sai sem teste, e o site diz isso.
8. **Controles.** Entram os drivers que faltam. Os mapas de botões da comunidade vêm de sistemas comuns, que já têm
   esses drivers. O acesso direto aos controles (`HIDRAW`) continua desligado: o menu não usa, e o RPCS3 e o xemu, que
   têm biblioteca própria, passariam a ver alguns controles com outro nome. O `tos-jogar` acha o jogador 1 do PS3 pelo
   nome.
9. **Correções de processador.** Intel e AMD, sem os chips de servidor, na frente do initrd, que é onde o núcleo as
   aplica cedo. Saem de dentro do sistema, junto com o `S02microcodigo`.
10. **Otimizações.**
    - Saem 54 MB de bibliotecas que só servem para compilar (Clang e parentes).
    - Processadores antigos ganham o controle de velocidade que falta (`X86_ACPI_CPUFREQ`): menos calor e barulho.
    - Notebooks AMD e Intel recentes gastam menos quando suspensos (`AMD_PMC`, `INTEL_PMC_CORE`).
    - Memória comprimida (zram) só entra se, numa máquina virtual de 1 GB, evitar que um jogo feche por falta de
      memória.
11. **Tamanho.** A construção para se o sistema passar de 950 MB.
12. **Diagnóstico.** O `diagnostico.txt` passa a dizer qual das quatro camadas está na tela e por quê, o resultado do
    `tos-video`, as saídas de som e cada firmware que um driver pediu e não achou. É o arquivo que a pessoa manda quando
    algo não funciona.
13. **Documentos e site.** README, `docs/COMPOSICAO.md`, `docs/DETALHES.md` e o site dizem hoje que a NVIDIA funciona:
    passam a dizer o que foi testado, o que deve funcionar e o que não funciona. Bloco novo no site passa antes pela
    aprovação do usuário. O `docs/ROTEIRO.md` ganha a v0.25 com os drivers e a v0.26 com o ARM.

**Ordem.** Tela; núcleo; lista de drivers; firmwares; 3D; som, controles e otimizações; diagnóstico e documentos. Cada
parte termina testada. A da tela não depende das outras e sai antes, sozinha, como v0.24.3-beta, ainda no núcleo 6.12.
Leva o driver da VMware, que o teste do driver que falha usa, e já corrige o que os documentos dizem da NVIDIA. *(Minha
decisão: hoje quem experimenta o ScrapCade numa máquina virtual pode nem ver o menu.)*

## Testes

Cada conserto começa pelo teste que falha hoje.

- **Sem máquina virtual.** Opções pedidas e presentes; tamanho; licenças; e o `tests/cobertura.py`, que cruza uma lista
  compacta de peças (tirada da lista pública, com a atribuição que a licença CC-BY-4.0 pede) com os drivers e os
  firmwares da imagem. As metas de rede, Wi-Fi e Vulkan saem dele, e a bateria falha se uma piorar.
- **Máquina virtual, junto das baterias de hoje.**
  - Telas: nas 7 placas virtuais, abrir o menu, abrir um jogo e voltar; e abrir o menu no modo de compatibilidade. Com
    BIOS e com UEFI, onde a placa virtual permitir. Na virtio com 3D, que não dá para fotografar, vale o registro do
    menu.
  - Driver que falha: a placa VMware do QEMU é incompleta, e pelo código o driver de verdade a recusa depois de desligar
    a tela simples. Serve de teste: o sistema tem que reiniciar uma vez e abrir o menu. Com o QEMU se apresentando como
    VirtualBox, tem que abrir direto.
  - Rede: as placas por cabo que o QEMU imita (Intel, Realtek, AMD, VMware, DEC), cada uma com endereço e internet.
  - Discos: NVMe, SATA e cartão.
  - Xbox com a placa virtio com 3D: o registro não pode dizer `llvmpipe`. PS3 sem Vulkan de placa: tem que escolher
    OpenGL.
  - Atualizar da última versão publicada para a nova, e para uma nova com o núcleo quebrado, que tem que voltar sozinha.
    Num pen drive de 1 GB, também: atualizar com e sem a SCRAP-DADOS, e depois escolher "Sistema anterior".
  - As baterias de 64 e de 32 bits sem nenhuma tela diferente.
- **No PC do usuário, por pen drive, sem tocar no disco do Windows.** Tem vídeo AMD do processador, uma rede por cabo
  que hoje não tem driver, Wi-Fi, Bluetooth e som USB. Ele confere imagem, som, rede, controle e suspender. O
  `diagnostico.txt` e os registros dizem se o Xbox e o PS3 usam a placa de vídeo, mesmo sem BIOS nem jogo. É obrigatório
  antes de publicar.
- **Sem como testar aqui:** NVIDIA, VMD (o QEMU não imita), notebooks, som SOF, VirtualBox, VMware e Hyper-V de verdade.
  O site diz isso até alguém confirmar.

## O que depende do usuário

- O ok para baixar, cerca de 180 MB: núcleo 6.18 (156 MB, cdn.kernel.org), firmware de som SOF (18 MB,
  github.com/thesofproject), receitas do ALSA (78 KB, alsa-project.org) e o que o NVK e o X pedem para compilar (uns 5
  MB, estimativa minha; crates.io e os endereços das receitas do Buildroot). O Rust, os firmwares das placas e as
  correções de processador já estão aqui. Se faltar algum firmware, o pedido é à parte, com o tamanho.
- Um pen drive de 8 GB ou mais que possa ser apagado e meia hora no PC dele.

## O que fica para quem constrói

- Os nomes exatos das opções que mudaram entre a 6.12 e a 6.18 (o som HDA foi dividido) e a lista fina de exclusões.
- Como bloquear os módulos (o `udevd` daqui lê `/run/modprobe.d`) e como não confundir um PC sem monitor com um PC sem
  tela.
- Se a foto da logo na partida mudar só de tamanho, por causa da tela simples, a referência nova.
- A forma do `tos-video` e onde o RPCS3 guarda a opção de desenho.
- Como perceber que não há alto-falante sem errar em PC que só tem som por HDMI ou USB.
- Se o limite de 950 MB apertar, o que sai primeiro: os firmwares da NVIDIA são a maior parcela nova (67 MB).
