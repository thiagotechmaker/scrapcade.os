#!/bin/bash
# Bateria do ScrapCade na maquina virtual ARM (qemu-system-aarch64, maquina virt), depois do bash build-arm64.sh:
#   bash tests/testar-arm64.sh                 confere as telas com tests/referencias-arm64; se tudo passa, grava
#                                              teste/aprovado-arm64 com o BUILD_ID (a trava da publicacao)
#   bash tests/testar-arm64.sh --referencias   grava as telas desta rodada como as novas referencias
# O teste faz o papel do firmware do Raspberry Pi a cada ligada: le o config.txt do cartao, ou o tryboot.txt quando o
# registro serial da ligada anterior tem o pedido de tentativa unica ("Restarting system with command '0 tryboot'"),
# tira da pasta do os_prefix o Image, o initrd.gz e o cmdline.txt (mcopy) e liga a QEMU com eles; na tentativa, junta
# tos.tentativa=1 ao cmdline. O ignore_loglevel do cmdline e so do teste: o init cala o console do nucleo, e sem ele o
# pedido de tentativa unica nao chega ao registro serial.
# O cartao e uma copia esparsa do sdcard.img em teste/arm64.img, com 8 GiB. O servidor falso da atualizacao
# (10.0.2.2:18099 de dentro da maquina virtual, no tos-servidor-teste do cartao) fica de pe a bateria inteira: a
# maquina virtual nunca pergunta ao GitHub. As etapas da atualizacao seguem no mesmo cartao, uma depois da outra, e
# cada uma anuncia uma versao propria (v99.0.<n>-beta): a que nao ligou nao barra a seguinte.
# Telas e resumo em teste/arm64-telas/, conferidos no fim pelo tests/conferir.py --arm64.
TOS=$(cd "$(dirname "$0")/.." && pwd); cd $TOS
# o host/bin do ARM depois das pastas do sistema: o python3 e o do sistema (com o PIL); o mtools so existe la
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:$TOS/output/arm64/host/bin
export MTOOLS_SKIP_CHECK=1
H=$TOS/output/arm64/host/bin   # mksquashfs, unsquashfs e fakeroot da compilacao
I=output/arm64/images
if ps -eo args | grep -q -E '^qem[u]-system|^make -[C]'; then echo "Outra maquina virtual ou compilacao rodando: espere terminar"; exit 1; fi
[ -f $I/sdcard.img ] || { echo "Falta $I/sdcard.img: rode antes o bash build-arm64.sh"; exit 1; }
curl -s -m 2 -o /dev/null http://127.0.0.1:18099/ && { echo "A porta 18099 (servidor falso) esta ocupada"; exit 1; }
INICIO=$(date +%s)
T=teste/arm64-telas; rm -rf $T; mkdir -p $T
R=$T/resumo.txt; : > $R
rm -f teste/arm64-serial-*.log teste/arm64-q*.log teste/arm64-x-*
log() { echo "$*" | tee -a $R >&2; }
B0=$(sed -n 's/^BUILD_ID=//p' output/arm64/target/etc/os-release)
V0=$(sed -n 's/^VERSION="\{0,1\}\([^"]*\)"\{0,1\}$/\1/p' output/arm64/target/etc/os-release)

# ---------------------------------------------------------------- ajudantes (os mesmos do tests/testar.sh)
W=http://127.0.0.1:18082
k() { local c; for c in "$@"; do echo "sendkey $c"; sleep 0.5; done; }
shot() { echo "screendump $TOS/$T/z_$1.ppm"; }      # telas comparadas com tests/referencias-arm64
foto() { echo "screendump $TOS/$T/foto-$1.ppm"; }   # so para olhar quando algo falha
opt() { local i; k tab; sleep 2; for i in $(seq $1); do echo "sendkey down"; sleep 0.25; done; sleep 1; }   # painel Sistema
fecha() { k esc; sleep 1; k esc; sleep 1; }
enc() { python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1],safe=""))' "$1"; }
up() { curl -g -s -m 60 -T "$1" "$W/$2" -o /dev/null -w "%{http_code}"; }
baixar() { curl -s -m 10 "$W/fs/baixar?p=$(enc "$1")"; }
pagina() { curl -s -m 3 -o /dev/null -w '%{http_code}' "$W/"; }
espera_pagina() {   # espera_pagina <segundos>: ate a pagina do sistema responder (o menu de pe); a QEMU que saiu nao espera
  local ini=$(date +%s); local fim=$((ini + $1))
  while [ $(date +%s) -lt $fim ]; do
    [ "$(pagina)" = 200 ] && return 0
    [ $(( $(date +%s) - ini )) -gt 10 ] && ! viva && return 1
    sleep 2
  done; return 1; }
entra() {   # entra [segundos]: com o menu de pe, entra no perfil teste e espera (de fabrica, 55 s: passa a procura de
            # versao nova que o menu faz sozinho aos 40 s, e o aviso dela)
  espera_pagina 400 || return 1; sleep 3; k ret; sleep "${1:-55}"; }
versao() { baixar Registros/diagnostico.txt | sed -n 's/^== ScrapCade "\([^"]*\)".*/\1/p' | head -1; }   # a que ligou
qual() { [ "$1" = "$V0" ] && echo "desta compilacao" || echo "${1:-nenhuma}"; }
rotulos() {   # nomes das particoes de um disco (sem precisar de root)
  sfdisk -d "$1" 2>/dev/null | sed -n 's/.*start= *\([0-9]*\).*/\1/p' | while read st; do
    blkid -p -o value -s LABEL -O $((st * 512)) "$1" 2>/dev/null; done | tr '\n' ' '; }

# ---------------------------------------------------------------- o cartao e o papel do firmware
C=teste/arm64.img
cartao() { mtype -i $C@@1048576 "::$1" 2>/dev/null; }          # um arquivo da FAT do cartao
tem() { mtype -i $C@@1048576 "::$1" > /dev/null 2>&1; }        # o arquivo existe na FAT?
simnao() { tem "$1" && echo sim || echo nao; }
prefixo() { cartao "$1" | sed -n 's|^os_prefix=\([ab]\)/[[:space:]]*$|\1|p' | head -1; }   # a pasta que ele liga
manifesto_a() {   # o sha256 de todos os arquivos da pasta a/ do cartao, num numero so
  rm -rf teste/arm64-a; mkdir -p teste/arm64-a
  mcopy -s -n -i $C@@1048576 ::a teste/arm64-a/ 2>/dev/null
  ( cd teste/arm64-a && find . -type f | LC_ALL=C sort | xargs -d '\n' sha256sum ) | sha256sum | cut -c1-64; }
N=0   # numero da ligada: o registro serial dela e teste/arm64-serial-<n>.log
partida() {   # o firmware do Pi: o arquivo de partida que vale nesta ligada e o que a QEMU liga
  local f   # local: o liga() guarda no f a funcao da ligada
  CFG=config.txt; TENT=""
  # pedido de tentativa unica na ligada anterior: vale o tryboot.txt (sem ele, o config.txt; o pedido continua valendo)
  if grep -qs "Restarting system with command '0 tryboot'" teste/arm64-serial-$N.log; then
    TENT=" tos.tentativa=1"; tem tryboot.txt && CFG=tryboot.txt
  fi
  PASTA=$(prefixo $CFG)
  rm -rf teste/arm64-partida; mkdir -p teste/arm64-partida
  for f in Image initrd.gz cmdline.txt; do mcopy -n -i $C@@1048576 "::$PASTA/$f" teste/arm64-partida/$f 2>/dev/null; done
  CMD="$(head -n 1 teste/arm64-partida/cmdline.txt 2>/dev/null) console=ttyAMA0 scrapcade-parado ignore_loglevel$TENT"
}
SAIU=0; DUROU=0
GPU=virtio-gpu-pci,xres=1280,yres=720   # a tela da maquina virtual: 720p (a etapa da TV 4K liga com 3840x2160)
liga() {   # liga <segundos no maximo> <funcao que comanda a QEMU> [mais opcoes da QEMU]: uma ligada do cartao
  local max=$1 f=$2; shift 2
  partida; N=$((N + 1))
  log "ligada $N: pasta ${PASTA:-nenhuma} pelo $CFG${TENT:+ (tentativa unica)}"
  T0=$(date +%s)
  ( $f ) | timeout $max qemu-system-aarch64 -M virt -cpu cortex-a72 -smp 4 -m 2048 -accel tcg,thread=multi \
      -kernel teste/arm64-partida/Image -initrd teste/arm64-partida/initrd.gz -append "$CMD" \
      -drive file=$C,format=raw,if=none,id=d -device virtio-blk-pci,drive=d \
      -device $GPU -device i6300esb -device qemu-xhci -device usb-kbd \
      -nic user,model=virtio-net-pci,hostfwd=tcp:127.0.0.1:18082-:8080 \
      -serial file:teste/arm64-serial-$N.log -display none -monitor stdio -no-reboot "$@" > teste/arm64-q$N.log 2>&1
  SAIU=${PIPESTATUS[1]}; DUROU=$(( $(date +%s) - T0 ))
}
viva() { pgrep -f "^qemu-system-aarch64 .*arm64-serial-$N\.log" > /dev/null; }
espera_sair() {   # espera_sair <segundos>: ate a QEMU sair sozinha (o sistema reiniciou, ou o vigia agiu)
  local fim=$(( $(date +%s) + $1 )); sleep 3
  while [ $(date +%s) -lt $fim ]; do viva || return 0; sleep 1; done
  touch teste/arm64-x-quit-$N; return 1; }   # nao saiu: quem fecha e o teste
sozinha() { [ -f teste/arm64-x-quit-$N ] && echo nao || echo sim; }
tentou() { grep -c "Restarting system with command '0 tryboot'" teste/arm64-serial-$N.log; }

# ---------------------------------------------------------------- o servidor falso da atualizacao
O=teste/arm64-ota; rm -rf $O; mkdir -p $O
echo '{"tag_name":"v0.0.1-beta","assets":[]}' > $O/latest   # nada publicado para o ARM: em dia
python3 -I -m http.server 18099 --bind 127.0.0.1 --directory $TOS/$O > teste/arm64-ota.log 2>&1 & SRV=$!
trap 'kill $SRV 2>/dev/null' EXIT
pediu() { grep -c "\"GET /$1 HTTP" teste/arm64-ota.log; }    # quantas vezes a maquina virtual pediu o arquivo
anuncia() {   # anuncia <versao> <BUILD_ID> <squashfs> <partida> [SHA256SUMS-arm64]: a versao seguinte, no formato do GitHub
  rm -f $O/BUILD_ID $O/tos-arm64.squashfs $O/partida-arm64-rpi.tar.gz $O/SHA256SUMS-arm64
  echo "$2" > $O/BUILD_ID
  ln -s "$TOS/$3" $O/tos-arm64.squashfs; ln -s "$TOS/$4" $O/partida-arm64-rpi.tar.gz
  if [ -n "$5" ]; then cp "$5" $O/SHA256SUMS-arm64
  else ( cd $O && sha256sum tos-arm64.squashfs partida-arm64-rpi.tar.gz > SHA256SUMS-arm64 ); fi
  local a s=""
  { printf '{"url":"https://api.github.com/repos/x/y/releases/1","tag_name":"%s","name":"%s","assets":[' "$1" "$1"
    for a in BUILD_ID tos-arm64.squashfs partida-arm64-rpi.tar.gz SHA256SUMS-arm64; do   # o "uploader" fica no meio
      printf '%s{"url":"https://api.github.com/repos/x/y/releases/assets/1","id":1,"name":"%s","label":"",' "$s" "$a"
      printf '"uploader":{"login":"x","id":1,"type":"User","site_admin":false},"content_type":"application/octet-stream",'
      printf '"state":"uploaded","size":%s,"download_count":0,"browser_download_url":"http://10.0.2.2:18099/%s"}' \
        "$(stat -L -c %s $O/$a)" "$a"
      s=,
    done
    printf '],"body":"Notas, com virgulas, da versao"}\n'; } > $O/latest.novo && mv -f $O/latest.novo $O/latest
}
prontas() { baixar Registros/atualizar.log | grep -c '^pronta$'; }   # instalacoes que terminaram nesta SCRAP-DADOS
espera_pronta() {   # espera_pronta <segundos> <quantas havia>: ate o tos-atualizar instalar escrever "pronta"
  local fim=$(( $(date +%s) + $1 ))
  while [ $(date +%s) -lt $fim ]; do [ "$(prontas)" -gt "$2" ] && return 0; viva || return 1; sleep 5; done; return 1; }

# ---------------------------------------------------------------- as versoes seguintes que o servidor entrega
# boa: o sistema desta compilacao com o BUILD_ID + 1 e a versao 99.0.1-beta; sem-menu: o mesmo, com o menu trocado por
# um sleep e sem os nucleos (fica menor); os dois refeitos pelo mksquashfs da compilacao, no fakeroot (como o Buildroot:
# donos e permissoes iguais). pequeno: um sistema minimo, onde o conteudo nao importa. quebrado: um sistema pequeno e
# valido cortado ao meio (as tabelas do fim faltam). lixo-partida: a partida desta compilacao com o Image trocado por
# zeros. Ficam guardados enquanto o rootfs.squashfs for o mesmo.
P=teste/arm64-pecas
if [ "$(cat $P/origem 2>/dev/null)" != "$(sha256sum < $I/rootfs.squashfs)" ]; then
  rm -rf $P; mkdir -p $P
  $H/fakeroot -- /bin/sh -e -c '
    H=$1; P=$2; I=$3
    $H/unsquashfs -n -d $P/raiz $I/rootfs.squashfs
    sed -i "s/^BUILD_ID=.*/BUILD_ID=$4/; s/^VERSION=.*/VERSION=\"99.0.1-beta\"/; s/^VERSION_ID=.*/VERSION_ID=99.0.1-beta/; s/^PRETTY_NAME=.*/PRETTY_NAME=\"ScrapCade OS v99.0.1-beta\"/" $P/raiz/etc/os-release
    $H/mksquashfs $P/raiz $P/boa.squashfs -noappend -processors $(nproc) -b 128K -comp zstd -no-progress
    printf "#!/bin/sh\nexec sleep 100000\n" > $P/raiz/usr/bin/scrapcade
    rm -rf $P/raiz/usr/lib/libretro
    $H/mksquashfs $P/raiz $P/sem-menu.squashfs -noappend -processors $(nproc) -b 128K -comp zstd -no-progress
  ' sh "$H" "$P" "$I" "$((B0 + 1))" > teste/arm64-pecas.log 2>&1 || { echo "Nao deu para refazer o sistema: teste/arm64-pecas.log"; exit 1; }
  rm -rf $P/raiz
  mkdir -p $P/peq; echo "ScrapCade: sistema de teste" > $P/peq/leia-me.txt
  $H/mksquashfs $P/peq $P/pequeno.squashfs -noappend -comp zstd -no-progress >> teste/arm64-pecas.log 2>&1
  head -c 4194304 $I/rootfs.squashfs > $P/peq/dados.bin   # 4 MB que nao comprimem
  $H/mksquashfs $P/peq $P/inteiro.squashfs -noappend -comp zstd -no-progress >> teste/arm64-pecas.log 2>&1
  head -c $(( $(stat -c %s $P/inteiro.squashfs) / 2 )) $P/inteiro.squashfs > $P/quebrado.squashfs
  $H/unsquashfs -l $P/quebrado.squashfs > /dev/null 2>&1 && { echo "O sistema cortado ao meio ainda abre"; exit 1; }
  mkdir -p $P/lixo; tar -xzf $I/atualizacao/partida-arm64-rpi.tar.gz -C $P/lixo
  head -c 4194304 /dev/zero > $P/lixo/Image
  ( cd $P/lixo && tar --format=ustar --owner=0 --group=0 -czf ../lixo-partida.tar.gz * )   # como a partida de verdade
  sha256sum < $I/rootfs.squashfs > $P/origem
fi
PART=$I/atualizacao/partida-arm64-rpi.tar.gz
{ printf '%064d  tos-arm64.squashfs\n' 0; ( cd $I/atualizacao && sha256sum partida-arm64-rpi.tar.gz ); } > $P/sums-errado
log "versoes seguintes: boa $(( $(stat -c %s $P/boa.squashfs) / 1048576 )) MB, sem menu $(( $(stat -c %s $P/sem-menu.squashfs) / 1048576 )) MB"

# ---------------------------------------------------------------- o cartao de teste
cp --sparse=always $I/sdcard.img $C; truncate -s 8G $C
echo "http://10.0.2.2:18099/latest" > teste/arm64-x-srvt; mcopy -o -i $C@@1048576 teste/arm64-x-srvt ::tos-servidor-teste
A00=$(manifesto_a)   # a pasta a/ de fabrica

# ---------------------------------------------------------------- ligada 1: primeiro boot, pagina, painel, jogo leve, disco
python3 -I tests/disco-falso.py teste/arm64-ps1.iso psx SLUS-99999   # fora do indice: "Disco de PlayStation"
RO=$TOS/tests/roms
um() {
  espera_pagina 400 || { log "primeiro boot: a pagina nao respondeu"; echo quit; return; }
  touch teste/arm64-x-menu
  log "primeiro boot: pagina em $(( $(date +%s) - T0 )) s"
  sleep 8; shot boas_vindas
  k ret; sleep 3; k t e s t e; k ret; sleep 3; k ret; sleep 3; k ret; sleep 30
  shot menu                                                   # fileira de uma instalacao nova, sem o aviso do controle
  log "pagina: $(pagina)"
  baixar Registros/diagnostico.txt > $TOS/$T/diagnostico.txt
  log "diagnostico: $(grep -m1 '^== aparelho:' $TOS/$T/diagnostico.txt)"
  log "diagnostico arm: $(grep -m1 '^== processador:' $TOS/$T/diagnostico.txt) | $(grep -m1 '^== firmware da placa:' $TOS/$T/diagnostico.txt)"
  log "lista de arquivos: $(curl -s -m 10 "$W/fs/lista?p=" | head -c 60)"
  opt 44; sleep 1; shot p_sistema; fecha                      # Atualizar: sem Instalar no HD por perto
  opt 52; sleep 1; shot p_sistema_fim; fecha                  # o fim do painel: Reiniciar e Desligar, sem Suspender
  opt 49; k ret; sleep 4; shot p_info; fecha                  # Informacoes: a linha do aparelho
  log "envio Aventura de Teste.nes: $(up "$RO/nes/Aventura de Teste.nes" "envio/$(enc "Aventura de Teste.nes")")"
  for t in $(seq 24); do curl -s -m 10 "$W/fs/lista?p=$(enc roms/nes)" | grep -q "Aventura de Teste" && break; sleep 5; done
  sleep 20; k right; sleep 1; k left; sleep 3; shot fileira_nes      # Todos e o NES
  k right; sleep 3; k ret; sleep 4; shot nes_jogos                    # A: os jogos do NES
  k ret; sleep 45; shot jogando                                       # A: o jogo abre
  echo "sendkey esc 1000"; sleep 5                                    # Esc segurado: fecha o jogo
  espera_pagina 300; sleep 10; shot voltou_do_jogo
  baixar Registros/retroarch.log > $TOS/$T/retroarch.log
  # o RetroArch escreve no idioma do menu ("Carregando arquivo de conteudo"): vale a linha do [Content] com o jogo
  log "jogo leve: $(head -1 $TOS/$T/retroarch.log | cut -d' ' -f4-5)," \
      "conteudo $(grep -c '\[Content\].*/roms/nes/Aventura de Teste\.nes' $TOS/$T/retroarch.log)," \
      "rodou $(grep -c 'Content ran for a total of' $TOS/$T/retroarch.log), menu $(pagina)"
  echo "change cd $TOS/teste/arm64-ps1.iso raw"; sleep 12; shot disco_entrou   # o disco no leitor USB
  log "disco aviso: $(baixar Registros/scrapcade.log | grep -o 'aviso Disco de PlayStation no leitor' | tail -1)"
  # o botao de energia (o system_powerdown chega ao acpid pelo gpio-keys da maquina virt): no menu, as opcoes de
  # energia, sem Suspender; jogando, o jogo fecha como no Select + Start e o menu volta. Nada desliga a maquina
  sleep 10; echo system_powerdown; sleep 5; shot energia     # o menu: Reiniciar e Desligar
  k esc; sleep 3
  log "botao no menu: pagina $(pagina), maquina $(viva && echo ligada || echo desligada)"
  k ret; sleep 45                                             # A: o jogo de NES de novo
  local p; p=$(pagina)
  echo system_powerdown
  if [ "$p" != 200 ] && espera_pagina 120; then log "botao jogando: o jogo fechou e o menu voltou"
  else log "botao jogando: pagina $p no jogo, o menu $([ "$(pagina)" = 200 ] && echo voltou || echo nao voltou)"; fi
  sleep 10; foto botao_voltou
  echo quit
}
liga 1800 um -drive if=none,id=cd,media=cdrom -device usb-bot,id=b -device scsi-cd,bus=b.0,drive=cd
log "cartao particoes: $(rotulos $C)"
A0=$(manifesto_a)   # dai em diante a a/ nunca muda: a atualizacao so escreve na outra pasta
log "primeiro boot: a/ $([ "$A0" = "$A00" ] && echo igual a de fabrica || echo diferente da de fabrica)"
[ -f teste/arm64-x-menu ] || { log "o menu nao abriu: as etapas da atualizacao nao rodam"; PULA=1; }

if [ -z "$PULA" ]; then
# ---------------------------------------------------------------- TV 4K: o menu e o jogo no maior modo ate 1920x1080
quatro_k() {
  # da segunda ligada em diante o menu abre em "Quem vai jogar?": o entra escolhe o perfil teste, como nas outras
  entra || { log "TV 4K: a pagina nao respondeu"; echo quit; return; }
  foto tela_4k
  log "TV 4K: $(baixar Registros/scrapcade.log | grep -o 'tela de [0-9]*x[0-9]*: o menu e os jogos em [0-9x]* a [0-9]* Hz' | tail -1)"
  k ret; sleep 4; k ret; sleep 45                             # A: os jogos do NES; A: o jogo, no modo do menu
  local p; p=$(pagina); foto jogo_4k                          # com o jogo aberto o menu nao roda: a pagina cai
  echo "sendkey esc 1000"; sleep 5                            # Esc segurado: fecha o jogo
  espera_pagina 300
  log "TV 4K: o jogo em $(head -c 32 $TOS/$T/foto-jogo_4k.ppm 2>/dev/null | sed -n 2p | tr ' ' x), pagina $p durante o jogo"
  echo quit
}
GPU=virtio-gpu-pci,xres=3840,yres=2160; liga 900 quatro_k; GPU=virtio-gpu-pci,xres=1280,yres=720
log "TV 4K: o menu em $(head -c 32 $T/foto-tela_4k.ppm 2>/dev/null | sed -n 2p | tr ' ' x)"
# ---------------------------------------------------------------- atualizacao boa: baixa, reinicia, liga pela b/
anuncia v99.0.1-beta $((B0 + 1)) $P/boa.squashfs $PART
dois() {
  entra || { echo quit; return; }
  local n; n=$(prontas)
  opt 44; k ret; sleep 15; shot upd_nova                      # Atualizar: a versao seguinte
  k ret                                                       # A: baixa para a outra pasta (b/)
  espera_pronta 900 $n && log "atualizacao boa: baixou" || log "atualizacao boa: nao terminou de baixar"
  sleep 4; shot upd_terminou                                  # a: reiniciar agora / b: depois
  k esc; sleep 2; fecha; sleep 3
  opt 44; k ret; sleep 15; shot upd_pronta                    # de novo: ja baixada, falta reiniciar
  k ret                                                       # A: reinicia na tentativa unica da b/
  espera_sair 240 || echo quit
}
liga 1500 dois
log "atualizacao boa: tryboot.txt na $(prefixo tryboot.txt)/, pedido de tentativa: $(tentou)"
log "atualizacao boa: a/ $([ "$(manifesto_a)" = "$A0" ] && echo igual || echo diferente)"
tres() {   # a b/ na tentativa unica: chega ao menu e fica confirmada (aos 15 s do menu); depois, y: versao anterior
  entra 30 || { echo quit; return; }
  log "atualizacao boa: ligou a $(versao) pela $PASTA/, config.txt na $(prefixo config.txt)/, tryboot.txt $(simnao tryboot.txt)"
  opt 44; k ret; sleep 15; shot upd_anterior                  # em dia, com a versao anterior (y)
  k delete; sleep 10; shot upd_volta                          # y: a versao anterior na proxima partida
  k ret                                                       # a: reinicia na tentativa unica da a/
  espera_sair 240 || echo quit
}
liga 900 tres
log "voltar anterior: tryboot.txt na $(prefixo tryboot.txt)/, pedido de tentativa: $(tentou)"

# ---------------------------------------------------------------- nucleo que trava: a falta de luz devolve a a/
quatro() {
  entra 30 || { echo quit; return; }
  log "voltar anterior: ligou a $(qual "$(versao)") pela $PASTA/, config.txt na $(prefixo config.txt)/, tryboot.txt $(simnao tryboot.txt)"
  anuncia v99.0.2-beta $((B0 + 2)) $P/pequeno.squashfs $P/lixo-partida.tar.gz
  sleep 25                                                    # passa a procura sozinha e o aviso dela
  local n; n=$(prontas)
  opt 44; k ret; sleep 15; foto nucleo-nova; k ret
  espera_pronta 600 $n && log "nucleo que trava: baixou" || log "nucleo que trava: nao terminou de baixar"
  sleep 3; k ret                                              # a: reiniciar agora
  espera_sair 240 || echo quit
}
liga 1200 quatro
cinco() {   # o Image da b/ e lixo: nada no registro serial; 60 s depois, a falta de luz (o teste fecha a QEMU)
  sleep 60
  log "nucleo que trava: pela $PASTA/, $(stat -c %s teste/arm64-serial-$N.log) bytes no registro serial em 60 s"
  echo quit
}
liga 200 cinco

# ---------------------------------------------------------------- sistema sem menu: o vigia devolve a a/
seis() {
  espera_pagina 400 || { echo quit; return; }
  sleep 3; k ret; sleep 17; shot voltou                       # o aviso: aos 15 s do menu, por 15 s
  log "voltou aviso: $(baixar Registros/scrapcade.log | grep -o 'aviso A versão nova não ligou neste aparelho.*' | tail -1)"
  sleep 14
  log "nucleo que trava: depois ligou pela $PASTA/, b/tos-falhou: $(cartao b/tos-falhou), tryboot.txt $(simnao tryboot.txt), tos-tentou $(simnao tos-tentou)"
  sleep 15
  opt 44; k ret; sleep 15; shot upd_falhou                    # a publicada nao ligou aqui: a tenta de novo
  k esc; sleep 2; fecha
  anuncia v99.0.3-beta $((B0 + 3)) $P/sem-menu.squashfs $PART
  local n; n=$(prontas)
  opt 44; k ret; sleep 15; foto sem-menu-nova; k ret
  espera_pronta 900 $n && log "sistema sem menu: baixou" || log "sistema sem menu: nao terminou de baixar"
  sleep 3; k ret
  espera_sair 240 || echo quit
}
liga 1500 seis
sete() { espera_sair 600 || echo quit; }   # sem menu, ninguem confirma: depois do prazo, o vigia reinicia
liga 700 sete
PRAZO=$(tr ' ' '\n' < teste/arm64-partida/cmdline.txt | sed -n 's/^tos\.prazo=//p')
log "sistema sem menu: pela $PASTA/, prazo ${PRAZO:-?} s, a QEMU saiu em $DUROU s (sozinha: $(sozinha)), pedido de tentativa: $(tentou)"
[ -n "$PRAZO" ] && [ "$(sozinha)" = sim ] && [ $DUROU -lt $((PRAZO + 30)) ] && [ "$(tentou)" = 0 ] &&
  log "sistema sem menu: o vigia reiniciou antes do prazo + 30 s"

# ---------------------------------------------------------------- sistema quebrado: o init reinicia e a a/ volta
oito() {
  espera_pagina 400 || { echo quit; return; }
  sleep 3; k ret; sleep 17; foto sem-menu-voltou; sleep 12
  log "sistema sem menu: depois ligou pela $PASTA/, b/tos-falhou: $(cartao b/tos-falhou), tryboot.txt $(simnao tryboot.txt), tos-tentou $(simnao tos-tentou)"
  anuncia v99.0.4-beta $((B0 + 4)) $P/quebrado.squashfs $PART
  sleep 15
  local n; n=$(prontas)
  opt 44; k ret; sleep 15; foto quebrado-nova; k ret
  espera_pronta 600 $n && log "squashfs quebrado: baixou" || log "squashfs quebrado: nao terminou de baixar"
  sleep 3; k ret
  espera_sair 240 || echo quit
}
liga 1200 oito
nove() { espera_sair 300 || echo quit; }
liga 400 nove
log "squashfs quebrado: pela $PASTA/, a QEMU saiu em $DUROU s (sozinha: $(sozinha)), reinicio: $(grep -c 'reboot: Restarting system' teste/arm64-serial-$N.log), pedido de tentativa: $(tentou)"

# ---------------------------------------------------------------- falta de luz no meio do download
CFG_ANTES=$(cartao config.txt | sha256sum)
dez() {
  espera_pagina 400 || { echo quit; return; }
  sleep 3; k ret; sleep 30
  log "squashfs quebrado: depois ligou pela $PASTA/, b/tos-falhou: $(cartao b/tos-falhou), tryboot.txt $(simnao tryboot.txt), tos-tentou $(simnao tos-tentou)"
  anuncia v99.0.5-beta $((B0 + 5)) $P/boa.squashfs $PART
  sleep 15
  local g; g=$(pediu tos-arm64.squashfs)
  opt 44; k ret; sleep 15; k ret                              # A: comeca a baixar
  for i in $(seq 180); do [ "$(pediu tos-arm64.squashfs)" -gt "$g" ] && { touch teste/arm64-x-get-$N; break; }; sleep 1; done
  sleep 2; echo quit                                          # a luz cai no meio do download
}
cortes() { grep -c -E '^(BrokenPipeError|ConnectionResetError)' teste/arm64-ota.log; }   # downloads que o cliente cortou
E0=$(cortes)
liga 900 dez
rm -f teste/arm64-x-parcial; mcopy -n -i $C@@1048576 ::b/tos-arm64.squashfs teste/arm64-x-parcial 2>/dev/null
x=$(stat -c %s teste/arm64-x-parcial 2>/dev/null); x=${x:-0}
log "luz no download: config.txt $([ "$(cartao config.txt | sha256sum)" = "$CFG_ANTES" ] && echo igual || echo diferente)," \
    "a/ $([ "$(manifesto_a)" = "$A0" ] && echo igual || echo diferente), tryboot.txt $(simnao tryboot.txt)"
# o que a maquina virtual ainda nao tinha gravado no cartao se perdeu com a luz: a b/ pode ser a de antes, inteira
log "luz no download: no cartao, b/ $(tem b/tos-completa && echo "com o tos-completa $(cartao b/tos-completa)" || echo "sem tos-completa")," \
    "o squashfs novo com $((x / 1048576)) MB"
for i in 1 2 3 4 5; do [ "$(cortes)" -gt "$E0" ] && break; sleep 2; done   # o servidor ve o corte quando a QEMU sai
[ -f teste/arm64-x-get-$N ] && [ "$(cortes)" -gt "$E0" ] && log "luz no download: cortada no meio do download"

# ---------------------------------------------------------------- de novo a versao oferecida; o hash errado nao troca nada
onze() {
  entra || { echo quit; return; }
  opt 44; k ret; sleep 15; shot upd_oferece                   # depois da falta de luz, a versao seguinte de novo
  k esc; sleep 2; fecha
  anuncia v99.0.6-beta $((B0 + 6)) $P/pequeno.squashfs $PART $P/sums-errado
  local g; g=$(pediu SHA256SUMS-arm64)
  opt 44; k ret; sleep 15; k ret                              # A: baixa; o SHA256SUMS-arm64 nao confere
  for i in $(seq 300); do [ "$(pediu SHA256SUMS-arm64)" -gt "$g" ] && break; sleep 1; done
  sleep 20; shot upd_erro                                     # a mensagem de erro
  echo quit
}
liga 1200 onze
log "hash errado: config.txt $([ "$(cartao config.txt | sha256sum)" = "$CFG_ANTES" ] && echo igual || echo diferente)," \
    "a/ $([ "$(manifesto_a)" = "$A0" ] && echo igual || echo diferente), tryboot.txt $(simnao tryboot.txt)," \
    "b/ $(tem b/tos-completa && echo completa || echo sem tos-completa)"
fi   # fim das etapas da atualizacao

kill $SRV 2>/dev/null
log "fim: $(ls $T/z_*.ppm 2>/dev/null | wc -l) telas, $(( ($(date +%s) - INICIO) / 60 )) minutos"
if /usr/bin/python3 -c "import PIL" 2>/dev/null; then
  rm -f teste/aprovado-arm64
  if /usr/bin/python3 "$TOS/tests/conferir.py" "$TOS/$T" "$TOS/tests/referencias-arm64" --arm64 $1; then
    sed -n 's/^BUILD_ID=//p' output/arm64/target/etc/os-release > teste/aprovado-arm64
    echo "APROVADO: compilacao ARM $(cat teste/aprovado-arm64) pode ser publicada"
  else
    echo "REPROVADO: corrija antes de publicar"; exit 1
  fi
else
  echo "Para conferir as telas: sudo apt install python3-pil (ou rode tests/conferir.py num Python com Pillow)"; exit 1
fi
