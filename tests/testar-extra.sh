#!/bin/bash
# Parte 2 dos testes automaticos (chamada pelo tests/testar.sh): pen drive USB com jogo e imagem (navegador de
# arquivos, tema proprio), criar e apagar perfil, pergunta de instalar no HD e atualizacao de ponta a ponta com
# um servidor falso; a rede com cada modelo de placa, discos NVMe, SATA e cartao, e a atualizacao que volta
# sozinha (nucleo errado, sem a SCRAP-DADOS e o Sistema anterior). Usa as funcoes e variaveis do testar.sh
# (k, shot, senha, opt, fecha, log, Q, EFI, I, TOS).

usbpen() {   # pen drive de jogos (FAT32) com um jogo numa pasta e uma imagem para tema
  rm -f "$1"; truncate -s 64M "$1"; mkfs.vfat -n JOGOS "$1" >/dev/null
  mmd -i "$1" ::/jogos
  mcopy -i "$1" "$TOS/tests/roms/nes/Aventura de Teste.nes" ::/jogos/
  mcopy -i "$1" "$TOS/tests/roms/n64/images/Jogo de Teste 64.png" ::/fundo-praia.png
}

# ---------------------------------------------------------------- pen drive: navegador, tema proprio, perfis
for tentativa in 1 2; do   # o QEMU as vezes sai sozinho no inicio: uma segunda tentativa
  D=teste/x-pen.img; cp $I/disk.img $D; truncate -s 3G $D
  U=teste/x-usb.img; usbpen $U
  W=http://127.0.0.1:18082   # porta propria: a parte principal pode rodar ao mesmo tempo
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    opt 22; k right; sleep 2; fecha   # "Todos os jogos" (fica gravado no perfil): o bloco anda no carrossel, como ate a v0.22
    opt 3; k ret; sleep 4; shot x_nav_raiz
    k ret; sleep 3; k ret; sleep 3; shot x_nav_jogo; k ret; sleep 15; shot x_nav_copiou
    k esc; sleep 1; k esc; sleep 1; k esc; sleep 1; k esc; sleep 20; shot x_carrossel_pen
    # (a lista do pen drive demora a montar com a maquina ocupada: o A de 1 s depois as vezes se perdia)
    opt 23; k ret; sleep 3; k ret; sleep 4; k down; sleep 2; k ret; sleep 12; shot x_tema_proprio
    opt 0; k ret; sleep 3; k right; k ret; sleep 3; k m a r i a; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15
    sleep 3; shot x_maria_fileira   # perfil novo: cai na fileira (o thiago continua em Todos os jogos)
    # perfil novo: o nivel de desempenho e o que o menu mediu ao ligar (linha "desempenho N"), nao o Fraco de um perfil vazio
    t=$(curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/scrapcade.log)")
    m=$(printf '%s\n' "$t" | sed -n 's/.*scrapcade: desempenho \([0-9]\)\( (parado para teste)\)\{0,1\}$/\1/p' | tail -1)
    p=$(printf '%s\n' "$t" | sed -n 's/.*scrapcade: desempenho \([0-9]\) no perfil.*/\1/p' | tail -1)
    log "perfil novo: desempenho ${p:-?} (medido ${m:-?})"
    opt 0; k ret; sleep 3; shot x_perfis_dois
    k delete; sleep 2; shot x_perfil_confirma; k ret; sleep 4; shot x_perfil_apagado
    echo quit ) | timeout 700 $Q $EFI -drive file=$D,format=raw,if=virtio \
      -device qemu-xhci -drive if=none,id=pen,file=$U,format=raw -device usb-storage,drive=pen \
      -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q8.log 2>&1
  log "pen drive: QEMU saiu com ${PIPESTATUS[1]} (tentativa $tentativa)"
  [ -f teste/z_x_nav_raiz.ppm ] && break
done

# ---------------------------------------------------------------- rodando de um pen drive USB com HD vazio: pergunta
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-pen-usb.img; cp $I/disk.img $D; truncate -s 3G $D
  H=teste/x-hd.img; rm -f $H; truncate -s 8G $H
  ( sleep 40; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
    shot x_pergunta_hd; k ret; sleep 4; shot x_discos; fecha
    echo quit ) | timeout 400 $Q $EFI -device qemu-xhci \
      -drive if=none,id=pen,file=$D,format=raw -device usb-storage,drive=pen,bootindex=0 \
      -drive file=$H,format=raw,if=virtio > teste/q9.log 2>&1
  [ -f teste/z_x_discos.ppm ] && break
  log "QEMU caiu antes de x_discos (tentativa $tentativa), repetindo"
done

# ---------------------------------------------------------------- instalar ao lado do Windows (disco que imita o Windows)
# GPT com particao EFI (o "Windows" e o teste de memoria no lugar do bootmgfw.efi), MSR e uma de dados; o resto livre.
# UEFI com variaveis guardadas (pflash), para a entrada "ScrapCade OS" da placa-mae valer no boot seguinte.
W=teste/x-windows.img; rm -f $W; truncate -s 16G $W
printf 'label: gpt\nsize=200MiB, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B\nsize=16MiB, type=E3C9E316-0B5C-4DB8-817D-F92DF00215AE\nsize=3GiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7\n' | sfdisk -q $W
E=teste/x-windows-esp.img; rm -f $E; truncate -s 200M $E; mkfs.vfat -F 32 -n SYSTEM $E >/dev/null
mmd -i $E ::/EFI ::/EFI/Microsoft ::/EFI/Microsoft/Boot ::/EFI/Boot
mcopy -i $E $I/memtest.efi ::/EFI/Microsoft/Boot/bootmgfw.efi; mcopy -i $E $I/memtest.efi ::/EFI/Boot/bootx64.efi
dd if=$E of=$W bs=1M seek=1 conv=notrunc status=none
cp /usr/share/OVMF/OVMF_VARS_4M.fd teste/x-windows-vars.fd
UEFI="-drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd -drive if=pflash,format=raw,file=teste/x-windows-vars.fd"
D=teste/x-pen-lado.img; cp $I/disk.img $D; truncate -s 3G $D
( sleep 40; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
  k ret; sleep 4; k ret; sleep 3; shot x_lado_confirma
  k ret; sleep 90; shot x_lado_pronto
  echo quit ) | timeout 400 $Q $UEFI -device qemu-xhci \
    -drive if=none,id=pen,file=$D,format=raw -device usb-storage,drive=pen,bootindex=0 \
    -drive file=$W,format=raw,if=virtio > teste/q9b.log 2>&1
log "ao lado do Windows: $(sfdisk -d $W | grep -c '^teste') particoes (eram 3)"
# boot so com o disco: menu de 3 s com ScrapCade e Windows; escolhe Windows; no boot seguinte ele vem marcado
( sleep 2; echo "sendkey up"; sleep 1; shot x_lado_menu; k down; sleep 1; k ret; sleep 12; shot x_lado_windows
  echo system_reset; sleep 2.5; shot x_lado_ultimo
  echo quit ) | timeout 120 $Q $UEFI -drive file=$W,format=raw,if=virtio > teste/q9c.log 2>&1

# ---------------------------------------------------------------- atualizacao de ponta a ponta (servidor falso)
F=/tmp/scrapcade-ota; rm -rf $F; mkdir -p $F; cp $I/atualizacao/{tos.squashfs,bzImage,initrd.gz,SHA256SUMS} $F/
sz=$(stat -c %s $F/tos.squashfs)
echo 999999999999 > $F/BUILD_ID   # como no GitHub: tag SemVer e o numero da compilacao num arquivo da versao
cat > $F/latest <<J
{ "tag_name": "v99.0.0-beta", "assets": [
 { "name": "BUILD_ID", "size": 13, "browser_download_url": "http://10.0.2.2:18099/BUILD_ID" },
 { "name": "tos.squashfs", "size": $sz, "browser_download_url": "http://10.0.2.2:18099/tos.squashfs" },
 { "name": "bzImage", "size": 1, "browser_download_url": "http://10.0.2.2:18099/bzImage" },
 { "name": "initrd.gz", "size": 1, "browser_download_url": "http://10.0.2.2:18099/initrd.gz" },
 { "name": "SHA256SUMS", "size": 1, "browser_download_url": "http://10.0.2.2:18099/SHA256SUMS" } ] }
J
( cd $F && exec python3 -m http.server 18099 --bind 127.0.0.1 > /tmp/scrapcade-ota.log 2>&1 ) & SRV=$!
# teste/anterior.img: o disk.img da ultima versao publicada, guardado antes de compilar a nova. Com ele, a
# atualizacao parte da versao publicada, como na casa de quem usa; sem ele, desta compilacao mesmo.
ORIGEM=$I/disk.img; [ -f teste/anterior.img ] && ORIGEM=teste/anterior.img
log "ota de: $([ "$ORIGEM" = teste/anterior.img ] && echo "versao publicada" || echo "esta compilacao")"
for tentativa in 1 2; do   # o QEMU as vezes cai ao reiniciar depois de outros testes: uma segunda tentativa
  D=teste/x-ota.img; cp --sparse=always $ORIGEM $D; truncate -s 3G $D
  O=$(( $(fdisk -l -o Start $D | tail -1 | tr -d ' ') * 512 ))   # disk.img novo: so a particao do sistema
  echo "http://10.0.2.2:18099/latest" > /tmp/srvt; mcopy -i $D@@$O /tmp/srvt ::boot/tos-servidor-teste
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
    sleep 150; shot x_ota_avisou                     # de fabrica so avisa que ha versao nova (nao baixa sozinho)
    opt 44; k ret; sleep 20; shot x_ota_versao_nova  # Atualizar: mostra a versao nova
    k ret; sleep 180; shot x_ota_baixou              # A: baixa, confere e troca (a de agora fica como anterior)
    rm -f $F/latest                                  # o servidor falso para de anunciar (como depois de publicar)
    k ret; sleep 200; shot x_ota_reiniciou           # A: reinicia na versao nova
    echo quit ) | timeout 900 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000 > teste/q10.log 2>&1
  mdir -b -i $D@@$O ::boot 2>/dev/null | grep -q tos-testando || break
  log "atualizacao: tentativa $tentativa sem confirmar, repetindo"
done
kill $SRV 2>/dev/null
log "ota baixou: $(grep -c '"GET /tos.squashfs HTTP/1.1" 200' /tmp/scrapcade-ota.log)"
B=$(mdir -b -i $D@@$O ::boot 2>/dev/null)
# pen drive de 1 GB (como os antigos): a anterior vai para a SCRAP-DADOS e fica um aviso no lugar (tos-anterior-nos-dados)
log "ota anterior guardada: $(echo "$B" | grep -qE 'tos-anterior.squashfs|tos-anterior-nos-dados' && echo sim || echo nao)"
log "ota confirmada: $(echo "$B" | grep -q tos-testando && echo nao || echo sim)"

# ---------------------------------------------------------------- ajudantes dos blocos de rede, discos e atualizacao
W=http://127.0.0.1:18082   # porta propria: a parte principal pode rodar ao mesmo tempo
pagina() { curl -s -m 3 -o /dev/null -w '%{http_code}' "$W/"; }
espera_pagina() {   # espera_pagina <segundos>: ate a pagina do sistema responder
  local i; for i in $(seq $(( $1 / 3 ))); do [ "$(pagina)" = 200 ] && return 0; sleep 3; done; return 1; }
espera_pagina_cair() {   # espera_pagina_cair <segundos>: ate a pagina parar de responder (o sistema reiniciando)
  local i; for i in $(seq $(( $1 / 3 ))); do [ "$(pagina)" = 200 ] || return 0; sleep 3; done; return 1; }
foto() { echo "screendump $TOS/teste/foto-$1.ppm"; }   # fora das telas comparadas (z_*): para olhar quando falha
servidor() {   # servidor <pasta>: o servidor falso da atualizacao (10.0.2.2:18099 de dentro da maquina virtual)
  ( cd "$1" && exec python3 -m http.server 18099 --bind 127.0.0.1 > /tmp/scrapcade-ota.log 2>&1 ) & SRV=$!; sleep 1; }
anuncia() {   # anuncia <pasta> <BUILD_ID>: a versao nova no "latest", como no GitHub, com os arquivos da pasta
  echo "$2" > "$1/BUILD_ID"
  cat > "$1/latest" <<J
{ "tag_name": "v99.0.0-beta", "assets": [
 { "name": "BUILD_ID", "size": 13, "browser_download_url": "http://10.0.2.2:18099/BUILD_ID" },
 { "name": "tos.squashfs", "size": $(stat -c %s "$1/tos.squashfs"), "browser_download_url": "http://10.0.2.2:18099/tos.squashfs" },
 { "name": "bzImage", "size": 1, "browser_download_url": "http://10.0.2.2:18099/bzImage" },
 { "name": "initrd.gz", "size": 1, "browser_download_url": "http://10.0.2.2:18099/initrd.gz" },
 { "name": "SHA256SUMS", "size": 1, "browser_download_url": "http://10.0.2.2:18099/SHA256SUMS" } ] }
J
}
servidor_teste() {   # servidor_teste <disco>: o sistema do disco pergunta pela versao nova ao servidor falso
  echo "http://10.0.2.2:18099/latest" > /tmp/srvt; mcopy -o -i $1@@1048576 /tmp/srvt ::boot/tos-servidor-teste; }
marcas() {   # marcas <disco>: as marcas da atualizacao que estao na particao do sistema
  mdir -b -i $1@@1048576 ::boot 2>/dev/null | grep -o -E 'tos-(testando|nova-versao|trocar-pelos-dados|anterior-nos-dados)' |
    sort | tr '\n' ' ' | sed 's/ $//'; }
soma() {   # soma <disco> <arquivo da pasta boot>: o sha256 dele
  rm -f /tmp/x-soma; mcopy -o -i $1@@1048576 ::boot/$2 /tmp/x-soma 2>/dev/null && sha256sum /tmp/x-soma | cut -c1-64; }
e_lista() { case $# in 0) echo nenhum ;; 1) echo "$1" ;; 2) echo "$1 e $2" ;; *) echo "$1, $2 e $3" ;; esac; }

# ---------------------------------------------------------------- rede: cada modelo de placa da QEMU, uma por vez
# Disco novo para cada placa. Passa quando a pagina responde (o redirecionamento so chega ao sistema pelo 10.0.2.15,
# que ele pegou) e o Atualizar pede a versao ao servidor falso (o sistema saiu para a rede). Para ver falhar:
# PLACAS_ORIGEM=teste/anterior.img (a versao publicada) nos blocos da rede e dos discos.
F=/tmp/scrapcade-rede; rm -rf $F; mkdir -p $F; echo '{ "tag_name": "v0.0.1-beta", "assets": [] }' > $F/latest
servidor $F
ok=0; n=0
for m in e1000 e1000e igb rtl8139 pcnet vmxnet3 tulip virtio-net-pci; do
  n=$((n + 1))
  for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
    D=teste/x-rede.img; cp --sparse=always ${PLACAS_ORIGEM:-$I/disk.img} $D; truncate -s 3G $D; servidor_teste $D
    antes=$(grep -c 'GET /latest' /tmp/scrapcade-ota.log); rm -f teste/x-rede-pagina
    ( sleep 30; senha; sleep 60
      k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
      espera_pagina 120 && touch teste/x-rede-pagina
      opt 44; k ret; sleep 20; foto rede-$m
      echo quit ) | timeout 500 $Q $EFI -drive file=$D,format=raw,if=virtio \
        -nic user,model=$m,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q-rede-$m.log 2>&1
    [ ${PIPESTATUS[1]} = 0 ] && break
    log "rede $m: QEMU saiu com erro (tentativa $tentativa)"
  done
  pediu=$(( $(grep -c 'GET /latest' /tmp/scrapcade-ota.log) - antes ))
  pg=nao; [ -f teste/x-rede-pagina ] && pg=sim
  log "rede $m: pagina $pg, pediu a versao $pediu vez(es)"
  [ $pg = sim ] && [ $pediu -gt 0 ] && ok=$((ok + 1))
done
kill $SRV 2>/dev/null
log "rede: $ok de $n placas com endereco e internet"

# ---------------------------------------------------------------- discos: NVMe, SATA e cartao de memoria
# NVMe e SATA: o sistema liga por eles e a pagina responde. Cartao: liga pelo virtio com um cartao SD de 64 MB no
# leitor da QEMU (sdhci-pci), e o diagnostico lista o mmcblk0.
C=teste/x-cartao.img; rm -f $C; truncate -s 64M $C; mkfs.vfat -n CARTAO $C > /dev/null
achou=""
for disco in nvme sata cartao; do
  D=teste/x-disco.img
  case $disco in
    nvme) DEV="-drive file=$D,if=none,id=d0,format=raw -device nvme,drive=d0,serial=scrapcade" ;;
    sata) DEV="-drive file=$D,if=none,id=d0,format=raw -device ahci,id=a0 -device ide-hd,drive=d0,bus=a0.0" ;;
    *) DEV="-drive file=$D,format=raw,if=virtio -device sdhci-pci -device sd-card,drive=c0 -drive file=$C,if=none,id=c0,format=raw" ;;
  esac
  for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
    cp --sparse=always ${PLACAS_ORIGEM:-$I/disk.img} $D; truncate -s 3G $D
    rm -f teste/x-disco-pagina teste/x-disco-diagnostico.txt
    ( sleep 30; senha; sleep 60
      k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
      espera_pagina 120 && touch teste/x-disco-pagina
      curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/diagnostico.txt)" > teste/x-disco-diagnostico.txt
      foto disco-$disco; echo quit ) | timeout 400 $Q $EFI $DEV \
        -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q-disco-$disco.log 2>&1
    [ ${PIPESTATUS[1]} = 0 ] && break
    log "disco $disco: QEMU saiu com erro (tentativa $tentativa)"
  done
  case $disco in
    cartao) grep -q '^mmcblk0 ' teste/x-disco-diagnostico.txt && achou="$achou cartao" ;;
    *) [ -f teste/x-disco-pagina ] && achou="$achou $disco" ;;
  esac
  log "disco $disco: pagina $([ -f teste/x-disco-pagina ] && echo sim || echo nao), discos no diagnostico:" \
      "$(sed -n '/^== discos/,/^== /p' teste/x-disco-diagnostico.txt | sed '1d;$d' | tr '\n' ';')"
done
log "discos: $(e_lista $achou)"

# ---------------------------------------------------------------- atualizacao com o nucleo errado (SCRAPCADE de 1 GB)
# O servidor falso entrega o sistema e o initrd desta compilacao com o nucleo da versao publicada (6.12), sem modulos
# no sistema novo. Depois de baixar e reiniciar, o initrd faz a troca pela SCRAP-DADOS, ve que o par nao combina,
# volta sozinho para a versao de antes (esta compilacao) e reinicia. Sem essa conferencia, a maquina ficaria parada
# sem modulos e a pagina nunca responderia.
if [ -f teste/anterior.img ]; then
  F=/tmp/scrapcade-ota; rm -rf $F; mkdir -p $F; cp $I/atualizacao/{tos.squashfs,initrd.gz} $F/
  mcopy -i teste/anterior.img@@1048576 ::boot/bzImage $F/bzImage
  ( cd $F && sha256sum tos.squashfs bzImage initrd.gz > SHA256SUMS ); anuncia $F 299912312359
  servidor $F
  D=teste/x-nucleo.img; cp --sparse=always $I/disk.img $D; truncate -s 3G $D; servidor_teste $D
  rm -f teste/x-nucleo-pagina
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
    sleep 150
    opt 44; k ret; sleep 20; foto nucleo-versao-nova  # Atualizar: mostra a versao nova
    k ret; sleep 180; foto nucleo-baixou               # A: baixa, confere e troca
    rm -f $F/latest                                    # o servidor falso para de anunciar
    k ret                                              # A: reinicia na versao nova
    espera_pagina_cair 120 && espera_pagina 600 && touch teste/x-nucleo-pagina   # caiu e voltou
    foto nucleo-fim; echo quit ) | timeout 1400 $Q $EFI -drive file=$D,format=raw,if=virtio \
      -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q-nucleo.log 2>&1
  kill $SRV 2>/dev/null
  pg=nao; [ -f teste/x-nucleo-pagina ] && pg=sim
  nz=igual; [ "$(soma $D bzImage)" = "$(sha256sum $I/atualizacao/bzImage | cut -c1-64)" ] || nz=diferente
  mc=$(marcas $D)
  log "ota nucleo quebrado: pagina $pg, nucleo $nz ao desta compilacao, marcas [$mc]"
  [ $pg = sim ] && [ $nz = igual ] && ! echo "$mc" | grep -q -E 'tos-testando|tos-anterior-nos-dados' &&
    log "ota nucleo quebrado: voltou sozinha"
fi

# ---------------------------------------------------------------- atualizacao sem achar a SCRAP-DADOS (SCRAPCADE de 1 GB)
# Da versao publicada para esta, ate baixar; no lugar do reinicio, desliga. A SCRAP-DADOS some (a assinatura do exFAT
# zerada): o initrd novo nao faz a troca, ve que o sistema de antes nao tem os modulos do nucleo novo e devolve o
# nucleo e o initrd de antes (-no-reboot: a QEMU sai quando ele reinicia). Depois a SCRAP-DADOS volta e a versao
# publicada liga de novo.
if [ -f teste/anterior.img ]; then
  F=/tmp/scrapcade-ota; rm -rf $F; mkdir -p $F; cp $I/atualizacao/{tos.squashfs,bzImage,initrd.gz,SHA256SUMS} $F/
  anuncia $F 999999999999; servidor $F
  D=teste/x-semdados.img; cp --sparse=always teste/anterior.img $D; truncate -s 3G $D; servidor_teste $D
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
    sleep 150
    opt 44; k ret; sleep 20; foto semdados-versao-nova  # Atualizar: mostra a versao nova
    k ret; sleep 180; foto semdados-baixou               # A: baixa, confere e troca
    echo quit ) | timeout 900 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000 > teste/q-semdados.log 2>&1
  kill $SRV 2>/dev/null
  log "ota sem scrap-dados: depois de baixar, marcas [$(marcas $D)]"
  P=$(( $(sfdisk -d $D | sed -n "s|^$D""2 : start= *\([0-9]*\).*|\1|p") * 512 ))   # a SCRAP-DADOS: a segunda particao
  dd if=$D of=/tmp/x-assinatura bs=1 skip=$((P + 3)) count=8 status=none
  if [ $P -gt 0 ] && [ "$(cat /tmp/x-assinatura)" = "EXFAT   " ]; then
    dd if=/dev/zero of=$D bs=1 seek=$((P + 3)) count=8 conv=notrunc status=none
    ( sleep 300; echo quit ) | timeout 320 $Q $EFI -no-reboot -drive file=$D,format=raw,if=virtio > teste/q-semdados2.log 2>&1
    nz=igual; [ "$(soma $D bzImage)" = "$(soma teste/anterior.img bzImage)" ] || nz=diferente
    ni=igual; [ "$(soma $D initrd.gz)" = "$(soma teste/anterior.img initrd.gz)" ] || ni=diferente
    mc=$(marcas $D)
    dd if=/tmp/x-assinatura of=$D bs=1 seek=$((P + 3)) count=8 conv=notrunc status=none
    rm -f teste/x-semdados-pagina
    ( sleep 30; espera_pagina 240 && touch teste/x-semdados-pagina; foto semdados-fim; echo quit ) |
      timeout 330 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 \
      > teste/q-semdados3.log 2>&1
    pg=nao; [ -f teste/x-semdados-pagina ] && pg=sim
    log "ota sem scrap-dados: nucleo $nz e initrd $ni aos da versao publicada, marcas [$mc], pagina $pg"
    [ $nz = igual ] && [ $ni = igual ] && [ $pg = sim ] &&
      ! echo "$mc" | grep -q -E 'tos-trocar-pelos-dados|tos-testando|tos-nova-versao' && log "ota sem scrap-dados: voltou sozinha"
  else
    log "ota sem scrap-dados: SCRAP-DADOS nao achada (comeco $P, assinatura '$(cat /tmp/x-assinatura)')"
  fi
fi

# ---------------------------------------------------------------- "Sistema anterior" com a SCRAPCADE de 1 GB
# O disco que a atualizacao deixou: a versao nova, com a anterior na SCRAP-DADOS. Pela BIOS antiga, a entrada "Sistema
# anterior" do menu: o initrd antigo nao acha o sistema anterior na particao e cai no novo, de outro par de nucleo; a
# maquina reinicia, a partida seguinte vem pela entrada normal e a pagina responde. Quem reinicia depende da versao
# anterior: o initrd da v0.25.1 em diante confere o par pela marca do nucleo e reinicia antes do sistema, sem registro;
# o de antes nao conferia a compilacao do nucleo, e o S02nucleo do sistema novo anota em Registros/nucleo.log e
# reinicia. As partidas se contam no registro da BIOS: uma linha "Booting from Hard Disk" em cada uma (30/12/2026).
# O sync antes de ligar: com a copia ainda indo para o disco, a primeira conferencia do espera_menu levou 9 s, e o
# menu so fica 5 s na tela (23/12/2026).
if [ -f teste/x-ota.img ]; then
  D=teste/x-anterior.img; cp --sparse=always teste/x-ota.img $D; sync
  rm -f teste/x-anterior-pagina teste/x-anterior-nucleo.log teste/anterior-seabios.log
  ( espera_menu; k down down down; sleep 1; foto anterior-menu; k ret   # tos, compat, texto, anterior
    sleep 30; espera_pagina 400 && touch teste/x-anterior-pagina
    curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/nucleo.log)" > teste/x-anterior-nucleo.log
    foto anterior-fim; echo quit ) | timeout 600 $Q $(seabios anterior) -drive file=$D,format=raw,if=virtio \
      -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q-anterior.log 2>&1
  pg=nao; [ -f teste/x-anterior-pagina ] && pg=sim
  np=$(grep -c 'Booting from Hard Disk' teste/anterior-seabios.log 2>/dev/null); np=${np:-0}
  quem=ninguem; [ $np -ge 2 ] && quem=initrd && grep -q 'voltando para a entrada normal' teste/x-anterior-nucleo.log &&
    quem=S02nucleo
  log "sistema anterior em 1 GB: pagina $pg, $np partidas, reiniciou: $quem," \
      "nucleo.log: $(tail -1 teste/x-anterior-nucleo.log | cut -c1-120)"
  [ $pg = sim ] && [ $np = 2 ] && log "sistema anterior em 1 GB: voltou para a normal"
fi

# ---------------------------------------------------------------- pen drive + HD com o ScrapCade instalado: tem que ligar o do PEN
# (o sistema do "HD" e estragado de proposito: se ligar por ele, a tela nao chega ao ScrapCade)
H=teste/x-hd-instalado.img; cp $I/disk.img $H; truncate -s 3G $H
O=$(( $(fdisk -l -o Start $H | tail -1 | tr -d ' ') * 512 ))
head -c 1048576 /dev/zero > /tmp/estragado; mcopy -o -i $H@@$O /tmp/estragado ::boot/tos.squashfs
mlabel -i $H@@$O -N 1A2B3C4D ::SCRAPCADE   # instalacao de verdade: o HD tem identificacao (UUID) propria
for modo in uefi bios; do
  P=teste/x-pen-$modo.img; cp $I/disk.img $P; truncate -s 3G $P
  [ $modo = uefi ] && FW="$EFI" || FW=""
  ( sleep 40; senha; sleep 60; shot x_pen_e_hd_$modo; echo quit ) | timeout 300 $Q $FW \
      -drive file=$H,format=raw,if=virtio -device qemu-xhci \
      -drive if=none,id=pen,file=$P,format=raw -device usb-storage,drive=pen,bootindex=0 > teste/q11-$modo.log 2>&1
done

# ---------------------------------------------------------------- jogos gratis (baixa de verdade), copia dos saves, gerenciador
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-gratis.img; cp $I/disk.img $D; truncate -s 3G $D
  U=teste/x-usb2.img; usbpen $U
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    opt 22; k right; sleep 2; fecha   # "Todos os jogos" (fica gravado no perfil): o bloco anda no carrossel, como ate a v0.22
    opt 1; k ret; sleep 3; shot x_gratis
    k ret; sleep 40; k down; k ret; sleep 40; k down; k ret; sleep 40; shot x_gratis_baixou
    k esc; sleep 2; k esc; sleep 45; shot x_carrossel_gratis
    opt 11; k ret; sleep 25; shot x_copia_saves; fecha
    opt 4; k ret; sleep 3; shot x_arq_raizes; k ret; sleep 3; k delete; sleep 2; shot x_arq_acoes
    k ret; sleep 2; k esc; sleep 2; k down; k ret; sleep 3; shot x_arq_colar
    k x; sleep 10; shot x_arq_colou; k esc; sleep 1; fecha   # 3 Esc: pasta, raizes, painel
    opt 5; k ret; sleep 3; shot x_ejetou
    echo quit ) | timeout 900 $Q $EFI -drive file=$D,format=raw,if=virtio \
      -device qemu-xhci -drive if=none,id=pen,file=$U,format=raw -device usb-storage,drive=pen \
      -nic user,model=e1000 > teste/q12.log 2>&1
  [ -f teste/z_x_ejetou.ppm ] && break
  log "QEMU caiu antes de x_ejetou (tentativa $tentativa), repetindo"
done
log "copia dos saves no pen drive: $(mdir -/ -b -i $U ::ScrapCade-saves 2>/dev/null | grep -c saves)"

# ---------------------------------------------------------------- PortMaster: baixa a versao oficial e abre
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-portmaster.img; cp $I/disk.img $D; truncate -s 3G $D
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    opt 22; k right; sleep 2; fecha   # "Todos os jogos" (fica gravado no perfil): o bloco anda no carrossel, como ate a v0.22
    shot x_ports_carrossel; k ret; espera_tela x_portmaster_baixando 180; shot x_portmaster_baixando; sleep 120; shot x_portmaster
    echo quit ) | timeout 600 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000 > teste/q13.log 2>&1
  [ -f teste/z_x_portmaster.ppm ] && break
  log "QEMU caiu antes de x_portmaster (tentativa $tentativa), repetindo"
done

# ---------------------------------------------------------------- jogo que nao abre (aviso) e Freedoom no PrBoom
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-doom.img; cp $I/disk.img $D; truncate -s 3G $D
  head -c 1048576 /dev/zero > "/tmp/Jogo Quebrado.z64"   # N64 de mentira: o emulador fecha na hora
  W=http://127.0.0.1:18082   # porta propria: a parte principal pode rodar ao mesmo tempo
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    opt 22; k right; sleep 2; fecha   # "Todos os jogos" (fica gravado no perfil): o bloco anda no carrossel, como ate a v0.22
    log "envio Jogo Quebrado.z64: $(curl -g -s -m 30 -T "/tmp/Jogo Quebrado.z64" "$W/envio/Jogo%20Quebrado.z64" -o /dev/null -w '%{http_code}')"
    sleep 40; k right; sleep 3; shot x_quebrado_sel
    k ret; sleep 12; shot x_nao_abriu; sleep 10
    opt 1; k ret; sleep 3; k down down down; sleep 1; k ret; sleep 120; shot x_freedoom_baixou
    # central de downloads (v0.22): a opcao logo abaixo de Jogos gratis mostra o Freedoom que acabou de chegar
    k esc; sleep 2; k down; sleep 1; k ret; sleep 3; shot x_central; k esc; sleep 2
    k esc; sleep 45; k right; sleep 3; shot x_freedoom_carrossel
    # a abertura passa as demonstracoes, e a 2a (E2M4, uns 16 s depois de abrir) tem 3 jogadores: o PrBoom caia uns 10 s
    # depois, quando um deles renascia na partida de outro (23/12/2026; a v0.24.3 travava no mesmo ponto). A tela muda a
    # cada partida, entao sem referencia: duas fotos (conferidas depois do laco) mostram que o jogo segue na tela, e na
    # volta ao menu os registros contam as demonstracoes (3 ou mais: passou da de 3 jogadores sem travar) e as quedas.
    # Imagem parada nao reprova: o jogador da demonstracao morre logo e fica uns segundos caido, sem mexer a tela
    k ret; sleep 60; shot x_freedoom_jogando; sleep 15; shot x_freedoom_andando; echo "sendkey esc 1000"; sleep 60
    log "freedoom: $(curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/retroarch.log)" | grep -c G_DoPlayDemo) demonstracoes, $(curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/scrapcade.log)" | sed -n '/abrindo .*Freedoom/,$p' | grep -c 'Segmentation fault') quedas"
    k c; sleep 5; shot x_troca_rapida   # Start/C: Continuar jogando com a foto do ponto salvo
    echo quit ) | timeout 760 $Q $EFI -drive file=$D,format=raw,if=virtio \
      -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18082-:8080 > teste/q14.log 2>&1
  [ -f teste/z_x_freedoom_jogando.ppm ] && break
  log "QEMU caiu antes de x_freedoom_jogando (tentativa $tentativa), repetindo"
done
log "freedoom aos 60 e 75 s: $(/usr/bin/python3 - teste/z_x_freedoom_jogando.ppm teste/z_x_freedoom_andando.ppm \
  teste/z_x_freedoom_carrossel.ppm <<'P'
import sys
from PIL import Image, ImageChops, ImageStat
try:
    a, b, m = (Image.open(p).convert("L").resize((160, 100)) for p in sys.argv[1:4])
except OSError:
    print("sem foto")
    sys.exit()
d = lambda x, y: ImageStat.Stat(ImageChops.difference(x, y)).mean[0] / 2.55
menu, passo = min(d(a, m), d(b, m)), d(a, b)
# medido em 23/12/2026: menu depois da queda x carrossel 0%, jogo x menu 23 a 29%
print(("menu na tela" if menu < 15 else "jogo na tela") + f" ({menu:.0f}% diferente do menu, {passo:.1f}% entre as fotos)")
P
)"

# ---------------------------------------------------------------- painel em secoes: JOGANDO, ordenar, relogio, padrao
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-painel.img; cp $I/disk.img $D; truncate -s 3G $D
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    opt 13; sleep 1; shot x_painel_jogando; k right right; sleep 1; shot x_painel_filtro_tv; fecha
    opt 6; k right; sleep 2; shot x_painel_ordenar; k left; sleep 1; fecha
    opt 36; k right; sleep 2; fecha; sleep 2; shot x_relogio_12h
    opt 51; k ret; sleep 2; shot x_padrao_confirma; k esc; sleep 1; fecha
    echo system_powerdown; sleep 5; shot x_menu_energia; k esc; sleep 2   # botao de energia: menu
    echo quit ) | timeout 400 $Q $EFI -drive file=$D,format=raw,if=virtio > teste/q15.log 2>&1
  [ -f teste/z_x_padrao_confirma.ppm ] && break
  log "QEMU caiu antes de x_padrao_confirma (tentativa $tentativa), repetindo"
done

# ---------------------------------------------------------------- protecao de tela (5 min parado) e o botao que acorda
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa
  D=teste/x-protecao.img; cp $I/disk.img $D; truncate -s 3G $D
  ( sleep 30; senha; sleep 60
    k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 20
    sleep 320; shot x_protecao_tela                  # de fabrica a protecao entra com 5 min parado
    k down; sleep 3; shot x_protecao_acordou
    echo quit ) | timeout 700 $Q $EFI -drive file=$D,format=raw,if=virtio > teste/q16.log 2>&1
  [ -f teste/z_x_protecao_acordou.ppm ] && break
  log "QEMU caiu antes de x_protecao_acordou (tentativa $tentativa), repetindo"
done
