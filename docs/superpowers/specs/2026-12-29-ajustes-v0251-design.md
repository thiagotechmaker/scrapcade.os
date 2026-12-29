# Bluetooth dos notebooks Dell e os ajustes da v0.25: desenho (v0.25.1)

Escrito em 29/12/2026. A proposta foi mostrada ao usuário em 24/12/2026 e aprovada com "Pode seguir". A lista vem da
v0.25.0-beta: o Bluetooth do notebook Dell de 2010 (escolha dele, em 24/12) e os sete ajustes que a revisão final deixou
para depois. O nome de quem compila, gravado no núcleo, foi achado na leitura do código e entrou na mesma proposta.

## Para que serve

Fechar a v0.25 sem defeito conhecido antes da versão ARM (v0.26). Nenhuma tela nova, nenhum download.

## O que a pessoa vê

- **Bluetooth nos notebooks Dell antigos.** O módulo que liga como teclado e mouse (no notebook de teste, 413c:8161 e
  413c:8162) passa a funcionar como Bluetooth e aparece no painel. O teclado e o touchpad do notebook não mudam.
- **O som não vai mais para o HDMI** nos notebooks com o som Intel novo (SOF) ligados a um monitor com som: sai pelas
  caixas ou pelo fone, como nos outros PCs. Quando o HDMI é a única saída, o som continua saindo por ele.
- **O diagnóstico diz de que PC ele é** (fabricante, modelo e placa-mãe). O do último PC diferente fica em
  Registros/diagnostico-anterior.txt: ligar de novo no mesmo PC não apaga o do outro.
- **"Firmwares que faltaram" sem falso alarme.** As tentativas do driver que acharam outra versão na imagem (o Wi-Fi 7
  da Intel tenta -c99 e -101 antes do -100) não aparecem mais.
- **O pen drive de 32 bits liga mais rápido nos PCs antigos:** o initrd cai de 11,3 MB para uns 2,7 MB.
- **Sem nada visível, mas corrigido:** o Syncthing cadastra a pasta de saves mesmo quando liga no boot; o config.yml do
  PS3 não fica cortado com a SCRAP-DADOS cheia; o pen drive de 1 GB que atualizou sem achar a SCRAP-DADOS volta para a
  versão anterior, em vez de ligar o núcleo novo com o sistema velho; o /proc/version e a primeira linha das mensagens
  do núcleo mostram "scrapcade" no lugar do usuário e do nome do PC de quem compilou.

## Objetivos, não objetivos e anti-objetivos

- **Objetivo:** as nove correções, nas versões de 64 e de 32 bits, cada uma com um teste que falha antes da correção.
  O Bluetooth também é testado pelo usuário no notebook, inclusive depois de suspender e voltar.
- **Não objetivos:** núcleo novo (continua o 6.18.70), driver oficial da NVIDIA, HIGH_RES_TIMERS, aviso aos autores do
  PrBoom, versão ARM, mudança no initrd de 64 bits.
- **Anti-objetivos:** a conferência do par recusar um par certo (partida normal que reinicia ou volta para a anterior
  sem motivo); a versão de 64 bits perder microcódigo; o HDMI deixar de tocar quando é a única saída; regra feita para
  um modelo de PC só.

## Restrições

- Buildroot 2026.02.3, núcleo 6.18.70 sem LOCALVERSION e sem MODVERSIONS, BusyBox (sh, awk e start-stop-daemon),
  eudev, PipeWire 1.2.8 e o WirePlumber da imagem.
- O awk do BusyBox não acusa erro de escrita: o teste do disco cheio precisa rodar com ele, não com o awk do PC.
- O Bluetooth Dell só existe no notebook do usuário: a máquina virtual não tem o módulo.
- Os testes novos rodam sem máquina virtual, no PC que compila e no CI (verificar.yml).

## Caminhos considerados

- **Conferência do par núcleo e sistema.** (a) O número da compilação (TOS_BUILD_ID) no initrd e no sistema, como a
  revisão sugeriu: muda a cada compilação mesmo quando o núcleo é o mesmo, e o S02nucleo não teria como ler o do
  núcleo. (b) O TOS_BUILD_ID gravado no próprio núcleo: obrigaria a recompilar o núcleo em toda compilação.
  (c) **Escolhido:** a marca que o núcleo já carrega, a do `uname -v` (o número e a data e hora da compilação do
  núcleo), copiada para o sistema na construção. O initrd e o S02nucleo comparam a mesma coisa, e nada é acusado quando
  o núcleo não foi recompilado.
- **initrd de 32 bits.** (a) Medir num PC antigo: não há um (o notebook de 2010 lê o pen drive bem mais rápido que um
  Pentium 4). (b) Manter tudo: segundos a mais em cada partida no público da versão de 32 bits (Pentium 4, Pentium M,
  Atom, como diz o README), com a BIOS lendo o pen drive devagar, para levar correções de processadores que esse
  público não tem. (c) **Escolhido:** na versão de 32 bits, só o microcódigo dos processadores até 2015.
- **Diagnóstico anterior.** (a) Guardar o anterior a cada partida, como a revisão sugeriu: duas partidas no mesmo PC
  apagam o do outro. (b) **Escolhido:** guardar o anterior só quando o PC muda.
- Os outros itens têm um caminho só, descrito abaixo.

## Como fica cada item

1. **Bluetooth Dell:** `BR2_PACKAGE_BLUEZ5_UTILS_TOOLS_HID2HCI=y` nos dois defconfigs. Vem com a regra
   97-hid2hci.rules do BlueZ (Dell, CSR e Logitech), que o eudev roda quando o módulo aparece. A imagem precisa ter o
   /lib/udev/hid2hci e a regra.
2. **Syncthing no boot:** o S48syncthing ignora o SIGHUP antes de criar o subshell que cadastra a pasta de saves, como
   o S98diagnostico faz desde o 26bdfec. O Syncthing em si já escapa: o start-stop-daemon -b do BusyBox chama setsid.
3. **Par núcleo e sistema:** a construção copia a marca do núcleo (o UTS_VERSION de include/generated/utsversion.h)
   para um arquivo do sistema, junto dos módulos. O confere_par compara a marca do núcleo que ligou (`uname -v`) com a
   do sistema montado. Marca diferente, ou sistema sem a marca (anterior à v0.25.1), conta como par errado, pelo mesmo
   caminho de hoje para os módulos que faltam. O S02nucleo faz a mesma comparação, para quem liga com um initrd antigo.
   A entrada "Versão anterior" do menu de boot liga o núcleo e o initrd anteriores, que nunca encontram o confere_par
   novo.
4. **HDMI:** a regra 50 do WirePlumber passa a casar "hdmi" e "HDMI" no node.name (a expressão regular é POSIX e
   diferencia maiúsculas) e põe o HDMI abaixo de qualquer caixa ou fone, com ou sem as receitas do ALSA. O número sai
   da conta do WirePlumber da imagem.
5. **Firmwares que faltaram:** uma tentativa que falhou só entra na lista quando a imagem não tem nenhum arquivo da
   mesma família, isto é, o mesmo nome sem o número da versão no fim (-N ou -cN), comprimido ou não. A regra vale para
   todo driver, não só para o iwlwifi.
6. **Desenho do PS3:** o tos-rpcs3-desenho só troca o config.yml quando o .novo é igual a uma segunda passada do mesmo
   awk, lida por um cano (que não depende do espaço no disco). Diferente: apaga o .novo, sai 1 e não mexe no config.yml.
7. **initrd de 32 bits:** só na versão de 32 bits, ficam de fora o microcódigo Intel da família 6 a partir do modelo
   0x4e (Skylake, 2015) e o AMD das famílias 17h, 19h e 1Ah (Zen). Ficam a família 15 (Pentium 4), a família 6 antes
   do 0x4e (do Pentium Pro ao Broadwell, e os Atom até o Cherry Trail) e o AMD até a família 16h. A versão de 64 bits
   continua igual.
8. **Diagnóstico:** a primeira linha passa a ser a do aparelho (fabricante, modelo e placa-mãe, de /sys/class/dmi/id).
   Antes de gravar, se o diagnóstico que está lá é de outro PC (outra linha do aparelho ou outro processador), ele vira
   diagnostico-anterior.txt; se é do mesmo PC, é regravado.
9. **Nome no núcleo:** as duas construções compilam o núcleo com KBUILD_BUILD_USER e KBUILD_BUILD_HOST iguais a
   "scrapcade". O núcleo é recompilado uma vez nesta versão. As versões já publicadas continuam com o nome.

## O que fica para quem constrói

- O número da prioridade do HDMI, tirado do WirePlumber da imagem, e o jeito de testar a regra sem um notebook SOF.
- O nome e o lugar do arquivo com a marca do núcleo, e o jeito de testar a comparação na raiz falsa do teste-par.sh.
- Como o teste do disco cheio roda com o awk do BusyBox, no PC que compila e no CI.
- O texto da linha do aparelho, e o que mostrar quando o /sys/class/dmi/id não existe.
- O CHANGELOG, o README e o site, pelas regras do repositório: só conta como testado o que alguém testou numa máquina
  de verdade.
