#!/bin/bash
# Testes automaticos do ScrapCade no QEMU (depois de compilar): bash tests/testar.sh
# Liga a imagem em BIOS e UEFI, passa por cada tela e opcao, confere rede, envio e som, e no fim compara cada
# tela com tests/referencias. Mostra so o resumo; as telas que mudaram vao para teste/falhas.png.
#   bash tests/testar.sh --referencias   grava as telas desta rodada como as novas referencias
#   PARTE=principal ou PARTE=extras: so metade (tests/testar-rapido.sh roda as duas juntas e confere no fim)
#   PARTE=disco: so o bloco do leitor de CD e DVD (tests/testar-disco.sh, que tambem roda na parte principal)
TOS=$(cd "$(dirname "$0")/.." && pwd); cd $TOS;
export PATH=$TOS/output/x86_64/host/sbin:$TOS/output/x86_64/host/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
mkdir -p teste; I=output/x86_64/images; ISO=$(ls -t $I/*.iso | head -1)   # o .iso mais novo
PARTE=${PARTE:-tudo}
R=teste/resumo.txt; [ "$PARTE" = tudo ] || R=teste/resumo-$PARTE.txt; : > $R
log() { echo "$*" | tee -a $R >&2; }
rotulos() {   # nomes das particoes de um disco (sem precisar de root)
  sfdisk -d "$1" 2>/dev/null | sed -n 's/.*start= *\([0-9]*\).*/\1/p' | while read st; do
    blkid -p -o value -s LABEL -O $((st * 512)) "$1" 2>/dev/null; done | tr '\n' ' '; }
k() { for c in "$@"; do echo "sendkey $c"; sleep 0.5; done; }
shot() { echo "screendump $TOS/teste/z_$1.ppm"; }
# Espera o menu de boot estar na tela antes de apertar qualquer tecla (no maximo 60 s), na BIOS antiga e no UEFI.
# BIOS antigo (SeaBIOS): tecla apertada enquanto ela prepara o teclado enche o buffer dele: ela desiste do teclado
# ("Timeout at i8042_flush" no registro) e o menu nao responde mais, liga sozinho (o Linux depois liga o teclado por
# conta propria). Com a maquina lenta (a primeira da bateria) as 4 primeiras teclas ja chegavam antes disso, e o
# primeiro teste caia (12/12/2026). UEFI: as teclas iam por tempo (24 toques em 7 s); num boot mais lento o firmware
# ainda mostrava a logo, a primeira seta se perdeu e o Enter ligou o sistema no lugar do teste de memoria (15/12/2026).
# Menu do SYSLINUX: 640x480 com o fundo inteiro claro; do GRUB em texto: 720x400 com a caixa do menu; do GRUB no UEFI
# (1280x800 no OVMF): a borda da caixa, um trecho claro continuo de mais de 40% da largura numa linha (na logo do
# firmware o maior trecho tem 15%; a barra de progresso dele, quando existe, fica embaixo, fora das linhas olhadas).
espera_menu() {
  for i in $(seq 120); do
    rm -f $TOS/teste/espera.ppm; echo "screendump $TOS/teste/espera.ppm"; sleep 0.5
    /usr/bin/python3 - $TOS/teste/espera.ppm > /dev/null 2>&1 <<'P' && break
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
px = list(im.resize((80, 60)).getdata())
claro = sum(1 for p in px if max(p) > 30) / len(px)
def faixa():   # maior trecho claro continuo numa linha (entre 15% e 75% da altura), em fracao da largura
    w, h = im.size; d = im.convert("L").point(lambda v: 255 if v >= 100 else 0).tobytes()
    return max(len(t) for y in range(h * 15 // 100, h * 75 // 100) for t in d[y * w:(y + 1) * w].split(b"\0")) / w
sys.exit(0 if (im.size == (640, 480) and claro > 0.5) or (im.size == (720, 400) and 0.1 < claro < 0.6)
         or (im.size[0] >= 800 and faixa() > 0.4) else 1)
P
  done
  rm -f $TOS/teste/espera.ppm
  k up up   # para a contagem
}
# Tela que depende da internet (o PortMaster baixando e abrindo): espera ficar como a referencia, olhando a cada 2 s,
# no maximo $2 s, em vez de um tempo fixo (15/12/2026: com a internet lenta, aos 30 s ainda "Fetching latest info";
# 2 min depois a tela estava igual). Mesma conta e mesmo limite do tests/conferir.py.
espera_tela() {
  for i in $(seq $(($2 / 2))); do
    rm -f $TOS/teste/espera.ppm; echo "screendump $TOS/teste/espera.ppm"; sleep 2
    /usr/bin/python3 - $TOS/teste/espera.ppm $TOS/tests/referencias/$1.png > /dev/null 2>&1 <<'P' && break
import sys
from PIL import Image, ImageChops, ImageStat
a, b = Image.open(sys.argv[1]).convert("L").resize((160, 100)), Image.open(sys.argv[2]).convert("L")
sys.exit(0 if ImageStat.Stat(ImageChops.difference(a, b)).mean[0] / 2.55 <= 9.0 else 1)
P
  done
  rm -f $TOS/teste/espera.ppm
}
seabios() { echo "-chardev file,id=seabios,path=$TOS/teste/$1-seabios.log -device isa-debugcon,iobase=0x402,chardev=seabios"; }   # registro da BIOS
senha() { sleep 2; }   # o boot nao pede mais senha: ela e criada no painel, ao ligar o SSH
Q0="qemu-system-x86_64 -accel kvm -accel tcg -m 2048 -smp 4 -vga std -display none -monitor stdio"
Q="$Q0 -smbios type=1,serial=scrapcade-parado"   # o S99scrapcade ve o serial e para o giro das miniaturas (fotos iguais)
EFI="-bios /usr/share/ovmf/OVMF.fd"
# ajudantes usados pelas duas partes
porta() {   # aberta = conecta e nao fecha na hora (Samba espera, SSH manda a saudacao)
  python3 - "$1" <<'P'
import socket,sys,time
s=socket.socket(); s.settimeout(3)
try:
    s.connect(("127.0.0.1",int(sys.argv[1]))); t=time.time()
    try: d=s.recv(64)
    except socket.timeout: print("aberta"); sys.exit()
    print("aberta" if d else "fechada")
except Exception as e: print("fechada")
P
}
opt() { k tab; sleep 2;   # painel em secoes: conta so as opcoes (os titulos sao pulados)
  for i in $(seq $1); do echo "sendkey down"; sleep 0.25; done; sleep 1; }
fecha() { k esc; sleep 1; k esc; sleep 1; }
up() { curl -g -s -m 30 -T "$1" "$W/$2" -o /dev/null -w "%{http_code}"; }
enc() { python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1],safe=""))' "$1"; }
RO=$TOS/tests/roms
[ "$PARTE" = tudo ] && rm -f teste/z_*.ppm   # nas metades, quem apaga e o testar-rapido.sh
if [ "$PARTE" = tudo ] || [ "$PARTE" = principal ]; then

# ---------------------------------------------------------------- menu de boot e teste de memoria
D=teste/t-bios.img; cp $I/disk.img $D; truncate -s 3G $D
( espera_menu; k down; sleep 1; k down down down; sleep 1; shot boot_bios_memsel; k ret; sleep 25; shot boot_bios_memtest; echo quit ) | timeout 120 $Q $(seabios q1) -drive file=$D,format=raw > teste/q1.log 2>&1
( espera_menu; k down; k ret; sleep 9; shot boot_logo_kernel; sleep 36; senha; sleep 70; shot boot_bios_compat; echo quit ) | timeout 230 $Q $(seabios q2) -drive file=$D,format=raw > teste/q2.log 2>&1
cp $I/disk.img $D; truncate -s 3G $D
( espera_menu; shot boot_uefi_menu; k down; sleep 1; k down; sleep 1; k down; sleep 1; shot boot_uefi_memsel; k ret; sleep 25; shot boot_uefi_memtest; echo quit ) | timeout 90 $Q $EFI -drive file=$D,format=raw,if=virtio > teste/q3.log 2>&1
# .iso gravado direto: arruma no 1o boot; no 2o boot (BIOS, GRUB) o teste de memoria
for tentativa in 1 2; do   # o QEMU as vezes cai (segfault): uma segunda tentativa, com o .iso intacto de novo
  D=teste/t-iso.img; cp $ISO $D; truncate -s 4G $D
  ( sleep 40; senha; sleep 60; echo quit ) | timeout 200 $Q $EFI -drive file=$D,format=raw,if=virtio > teste/q4.log 2>&1
  rotulos $D | grep -q SCRAP-DADOS && break
  log "iso: o primeiro boot nao arrumou (tentativa $tentativa), repetindo"
done
log "iso arrumado: $(sfdisk -l $D 2>/dev/null | grep -c "^$D")"
log "iso particoes: $(rotulos $D)"
( espera_menu; shot boot_grubbios_menu; k down; sleep 2; shot boot_grubbios_d1; k down down; sleep 2; shot boot_grubbios_d3; k ret; sleep 25; shot boot_grubbios_memtest; echo quit ) | timeout 120 $Q $(seabios q5) -drive file=$D,format=raw > teste/q5.log 2>&1
( sleep 8; shot boot_logo_grubbios; echo quit ) | timeout 40 $Q -drive file=$D,format=raw > teste/q5b.log 2>&1   # com KVM o boot e mais rapido

# ---------------------------------------------------------------- ScrapCade e painel Sistema
D=teste/t-sc.img; cp $I/disk.img $D; truncate -s 3G $D
W=http://127.0.0.1:18080
(
  sleep 30; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15
  shot sc_instalacao_nova   # fileira de uma instalacao nova: Todos e Ports (so o PortMaster)
  log "pagina web: $(curl -s -m 10 -o /dev/null -w '%{http_code}' $W/)  lista de arquivos: $(curl -s -m 10 "$W/fs/lista?a=" | head -c 60)"
  for f in nes/"Aventura de Teste.nes" snes/"Corrida de Teste (U) [!].sfc" n64/"Jogo de Teste 64.z64" gb/"Quebra-Cabeça de Teste.gb" megadrive/"Plataforma Sem Capa.md" psx/"Disco de Teste.cue"; do
    log "envio $(basename "$f"): $(up "$RO/$f" "envio/$(enc "$(basename "$f")")")"; done
  # consoles novos da v0.21 e da v0.22: cada extensao vai para a pasta do seu console
  for n in "Teste Master.sms" "Teste Engine.pce" "Teste Atari.a26" "Teste MSX.mx2" "Teste C64.d64" "Teste Amiga.adf" \
           "Teste ST.st" "Teste SG.sg" "Teste Coleco.col"; do
    head -c 32768 /dev/urandom > "teste/$n"; up "teste/$n" "envio/$(enc "$n")" >/dev/null; done
  # CD de Sega CD (.cue + .bin com "SEGADISCSYSTEM"): ate a v0.21 ia para a pasta do PlayStation
  { printf 'SEGADISCSYSTEM  '; head -c 65520 /dev/urandom; } > "teste/Teste SegaCD.bin"
  printf 'FILE "Teste SegaCD.bin" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n' > "teste/Teste SegaCD.cue"
  up "teste/Teste SegaCD.bin" "envio/$(enc "Teste SegaCD.bin")" >/dev/null; up "teste/Teste SegaCD.cue" "envio/$(enc "Teste SegaCD.cue")" >/dev/null
  sleep 40
  # o organizador espera cada arquivo ficar 10 s parado e divide a vez com o download das capas: com a internet lenta
  # os ultimos chegaram a levar quase 1 min (13/12/2026). Depois dos 40 s, confere de 5 em 5 s, ate mais 80 s.
  for t in $(seq 17); do
    ok=""; for p in mastersystem/"Teste Master.sms" pcengine/"Teste Engine.pce" atari2600/"Teste Atari.a26" msx/"Teste MSX.mx2" \
                    c64/"Teste C64.d64" amiga/"Teste Amiga.adf" atarist/"Teste ST.st" sg1000/"Teste SG.sg" \
                    colecovision/"Teste Coleco.col" segacd/"Teste SegaCD.cue"; do
      curl -s -m 10 "$W/fs/lista?p=$(enc "roms/${p%%/*}")" | grep -qF "${p#*/}" && ok="$ok ${p%%/*}"; done
    [ $(echo $ok | wc -w) -eq 10 ] && break
    sleep 5
  done
  log "consoles novos:$ok"
  for f in nes/"Aventura de Teste" snes/"Corrida de Teste (U) [!]" n64/"Jogo de Teste 64" gb/"Quebra-Cabeça de Teste" psx/"Disco de Teste"; do
    s=${f%%/*}; b=$(basename "$f"); x=$(ls "$RO/$s" | grep -F "$b." | head -1)
    log "capa $b: $(up "$RO/$s/images/$b.png" "capa/$(enc "$s/$x")")"; done
  sleep 30; k right; sleep 1; k left; sleep 4; shot sc_consoles             # fileira em Todos (os jogos chegaram com ela na tela)
  k right right; sleep 3; shot sc_consoles_andou                             # Super Nintendo
  k ret; sleep 3; shot sc_console_jogos                                      # A: os jogos do Super Nintendo
  k e; sleep 3; shot sc_console_proximo                                      # RB: Nintendo 64
  k esc; sleep 3; shot sc_consoles_volta                                     # B: fileira no Nintendo 64
  k left left left; sleep 2; k ret; sleep 3; shot sc_carrossel               # Todos
  k right right; sleep 3; shot sc_andou; k left left; sleep 2
  k e; sleep 3; shot sc_filtro_fav; k e; sleep 3; shot sc_filtro_mais; k e; sleep 3; shot sc_filtro_console; k q q q; sleep 2
  k x; sleep 2; shot sc_favorito
  k d; sleep 3; shot sc_detalhes; k ret; sleep 2; shot sc_colecoes; k ret; sleep 2; k r p g; k ret; sleep 3; shot sc_colecao_nova; k esc; sleep 1; k d; sleep 2
  k ret; sleep 30; shot sc_jogando; echo "sendkey esc 1000"; sleep 75; shot sc_voltou_do_jogo   # volta para Todos
  k c; sleep 3; shot sc_continuar; k c; sleep 3; shot sc_continuar_fileira   # Start: Continuar jogando; Start de novo: fileira
  opt 7; k right; sleep 2; fecha; k left left left; sleep 3; shot sc_consoles_vazios; k right right right; opt 7; k left; sleep 2; fecha   # Half-Life, vazio (o último é Ports, com o PortMaster)
  opt 22; k right; sleep 2; shot p_inicio; fecha; sleep 3; shot sc_inicio_todos; opt 22; k left; sleep 2; fecha
  log "samba antes: $(porta 18445)  ssh antes: $(porta 18022)"
  opt 0; k ret; sleep 3; shot p_perfil; fecha
  opt 34; k right; sleep 2; shot p_energia; fecha
  opt 23; k right; sleep 3; shot p_tema; k esc; sleep 4; shot sc_tema_8bits; opt 23; k left; sleep 1; fecha
  opt 25; k right; sleep 2; shot p_anim; k left; fecha
  opt 26; k right; sleep 3; shot p_capas_off; k left; sleep 2; fecha
  opt 27; k right; sleep 2; shot p_fundo_off; k left; fecha
  opt 47; sleep 1; shot p_motor; fecha
  opt 38; k ret; sleep 8; shot p_rede; fecha
  opt 31; k ret; sleep 12; shot p_bluetooth; fecha
  opt 39; k right; sleep 6; log "samba desligado: $(porta 18445)"; shot p_samba_off; k right; sleep 6; log "samba religado: $(porta 18445)"; fecha
  opt 40; k right; sleep 3; k t e s t e 1 2 3 ret; sleep 2; k t e s t e 1 2 3 ret; sleep 6; log "ssh ligado: $(porta 18022)"; shot p_ssh_on; k right; sleep 6; log "ssh desligado de novo: $(porta 18022)"; fecha
  opt 29; k ret; sleep 3; shot p_controle; fecha
  opt 49; k ret; sleep 3; shot p_comojogar; fecha
  opt 10; k ret; sleep 4; shot p_bios; fecha
  opt 44; k ret; sleep 20; shot p_atualizar; fecha
  opt 46; k ret; sleep 4; shot p_instalar; fecha
  opt 43; k right; sleep 3; shot p_ingles; k left; sleep 2; fecha
  opt 50; k ret; sleep 4; shot p_info; fecha
  echo quit
) | timeout 1200 $Q $EFI -drive file=$D,format=raw,if=virtio \
    -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080,hostfwd=tcp:127.0.0.1:18445-:445,hostfwd=tcp:127.0.0.1:18022-:22 \
    > teste/q6.log 2>&1
# o que ficou gravado na SCRAP-DADOS (perfil, preferencias, jogos)
log "disco particoes: $(rotulos $D)"
for tentativa in 1 2; do   # o QEMU as vezes cai ao ligar ("dumped core"): uma segunda tentativa
  D=teste/t-som.img; cp $I/disk.img $D; truncate -s 3G $D; rm -f teste/t-som-diagnostico.txt
  ( sleep 30; senha; sleep 60; k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15
    opt 30; k left; sleep 2; shot p_volume; k ret; sleep 4
    # o diagnostico (escrito 15 s depois do boot) diz o que o S12som decidiu e o que o PipeWire montou
    curl -sf -m 10 "$W/fs/baixar?p=$(enc Registros/diagnostico.txt)" > teste/t-som-diagnostico.txt
    echo quit ) | timeout 300 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080 \
    -audiodev wav,id=s0,path=$TOS/teste/som2.wav -device intel-hda -device hda-output,audiodev=s0 > teste/q7.log 2>&1
  [ -s teste/som2.wav ] && [ -f teste/z_p_volume.ppm ] && break
  log "som: QEMU caiu (tentativa $tentativa), repetindo"
done
log "som: $(python3 -c 'import wave,struct,sys
w=wave.open(sys.argv[1]);d=w.readframes(w.getnframes());s=struct.unpack("<%dh"%(len(d)//2),d[:len(d)//2*2]);print("tocou" if max(map(abs,s or [0]))>1000 else "silencio")' teste/som2.wav)"
# o HDA da QEMU (codec hda-output, de fora da Intel) fica no driver classico, sem recarga, e o cartao dele sem as receitas
# do ALSA (regra 51 do WirePlumber): a saida continua com o nome de sempre (analog-stereo)
s=$(sed -n '/^== som/,/^== rede/p' teste/t-som-diagnostico.txt 2>/dev/null)
log "som: diagnostico: $(echo "$s" | grep -E '^reserva:|alsa_output|alsa_card' | sed 's/^[^a-z]*//' | tr '\n' ';')"
echo "$s" | grep -q '^reserva: nada: tem codec analogico' && echo "$s" | grep -q 'alsa_output\..*\.analog-stereo' && log "som: saida analog-stereo"
echo "$s" | grep -q 'alsa_card.*api.alsa.use-ucm="false"' && log "som: HDA sem as receitas do ALSA"
# ---------------------------------------------------------------- Xbox e PS3: o X abre so para os dois emuladores
# Arquivos falsos (bytes aleatorios criados agora e um HD vazio do qemu-img; nada da Microsoft ou da Sony). O que aprova e o
# registro que o tos-jogar grava em logs/<sistema>.log (saida do xinit): o X abriu, o emulador ligou dentro dele e nenhum
# programa pediu biblioteca que falta. O registro e lido pela pagina na mesma ligada, depois que o Esc segurado fecha o
# emulador e o menu volta: o que o tos-jogar escreve demora a chegar ao disco, e com a QEMU desligada antes ele sumia.
# Processador "max": o xemu usa instrucoes que o processador padrao da QEMU nao tem e fecharia na hora, sem dizer nada.
# As fotos ficam fora do z_*: com BIOS falsa a tela do emulador muda de uma vez para outra (quem olha e uma pessoa).
registro() {   # logs/$1.log pela pagina, depois que o menu volta
  local t i
  for i in $(seq 12); do t=$(curl -sf -m 10 "$W/fs/baixar?p=$(enc "Registros/$1.log")") && break; sleep 5; done
  echo "$t"; }
resumo_x() {   # $1 = sistema, $2 = o que o emulador escreve no registro quando liga
  local t; t=$(registro "$1")
  if echo "$t" | grep -qE "error while loading shared libraries|cannot open shared object"; then echo "biblioteca faltando: $(echo "$t" | grep -m1 -oE '[^ ]+\.so[^ :]*')"
  elif ! echo "$t" | grep -q "X.Org X Server"; then echo "X nao abriu: $(echo "$t" | tail -2 | tr '\n' ' ' | cut -c1-120)"
  elif ! echo "$t" | grep -q "$2"; then echo "X abriu, mas o emulador nao ligou: $(echo "$t" | tail -2 | tr '\n' ' ' | cut -c1-120)"
  else echo "X abriu, sem biblioteca faltando"; fi; }
pasta() { curl -s -m 10 -X POST "$W/fs/pasta?a=$(enc "$1")&n=$(enc "$2")" -o /dev/null; }   # como o "Nova pasta"
mkdir -p teste/x
for f in Complex_4627.bin PS3UPDAT.PUP "Teste Xbox.iso" EBOOT.BIN; do head -c 1048576 /dev/urandom > "teste/x/$f"; done
head -c 512 /dev/urandom > teste/x/mcpx_1.0.bin                                      # do tamanho do de verdade
rm -f teste/x/xbox_hdd.qcow2; qemu-img create -q -f qcow2 teste/x/xbox_hdd.qcow2 8G   # HD vazio
D=teste/t-x.img; cp $I/disk.img $D; truncate -s 3G $D
NX="-cpu max -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080"
(
  sleep 30; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15
  opt 22; k right; sleep 2; fecha   # "Todos os jogos" (fica gravado no perfil): o bloco anda no carrossel, como ate a v0.22
  pasta roms xbox; pasta roms ps3   # num disco novo so existe a pasta roms/ports
  for f in mcpx_1.0.bin Complex_4627.bin xbox_hdd.qcow2 PS3UPDAT.PUP; do
    log "envio bios/$f: $(up "teste/x/$f" "fs/enviar?a=bios&n=$(enc "$f")")"; done
  log "envio xbox/Teste Xbox.iso: $(up "teste/x/Teste Xbox.iso" "fs/enviar?a=$(enc roms/xbox)&n=$(enc "Teste Xbox.iso")")"
  # PS3: o jogo e uma pasta com PS3_GAME/USRDIR/EBOOT.BIN, e o menu cria sozinho o atalho Teste PS3.ps3 (atalho sem a
  # pasta ele apaga)
  pasta roms/ps3 "Teste PS3"; pasta "roms/ps3/Teste PS3" PS3_GAME; pasta "roms/ps3/Teste PS3/PS3_GAME" USRDIR
  log "envio ps3/Teste PS3: $(up teste/x/EBOOT.BIN "fs/enviar?a=$(enc "roms/ps3/Teste PS3/PS3_GAME/USRDIR")&n=EBOOT.BIN")"
  sleep 15   # Todos: Teste PS3, Teste Xbox, PortMaster; o carrossel continua no PortMaster (estava na tela antes dos envios)
  k left; sleep 2; k ret; sleep 40; echo "screendump $TOS/teste/emu_xbox.ppm"; sleep 1
  echo "sendkey esc 3000"; sleep 15; log "xbox: $(resumo_x xbox xemu_version)"
  # o menu volta no ultimo jogo aberto (Teste Xbox), com o PS3 a esquerda. O RPCS3 pergunta se instala o firmware (falso):
  # o Esc segurado fecha a pergunta, e sem firmware ele recusa o EBOOT.BIN falso e volta para o menu
  k left; sleep 2; k ret; sleep 40; echo "screendump $TOS/teste/emu_ps3.ppm"; sleep 1
  echo "sendkey esc 3000"; sleep 15; log "ps3: $(resumo_x ps3 "RPCS3: SYS")"
  # a placa padrao da QEMU nao tem Vulkan (so o lavapipe, no processador): o tos-jogar escolhe o OpenGL para o RPCS3
  p=$(registro ps3 | grep -m1 '^ps3: desenho')
  [ "$p" = "ps3: desenho OpenGL (vulkan: processador)" ] && log "ps3 sem vulkan de placa: OpenGL" || log "ps3 desenho: ${p:-sem a linha}"
  echo quit
) | timeout 600 $Q $EFI -drive file=$D,format=raw,if=virtio $NX > teste/q-x.log 2>&1
# O Xbox de novo, na placa virtual com 3D (virtio-vga-gl, como o tests/telas.py faz para virtio3d; o QEMU desenha numa
# janela que nao aparece): o X tem de ligar o glamor (desenhar pela placa), e nada pode cair no llvmpipe (o OpenGL no
# processador). Mesmos arquivos e teclas, so com o Xbox: no carrossel ficam Teste Xbox e PortMaster, e ele continua
# no PortMaster. O llvmpipe procurado e o da maquina virtual, em minusculas: a QEMU do WSL desenha a virgl no
# llvmpipe dela, e a virgl escreve esse nome em maiusculas ("virgl (LLVMPIPE ...)"), sem que o X recuse o glamor.
x3d() {   # o que o registro do Xbox mostra na placa com 3D
  local t; t=$(registro xbox)
  if ! echo "$t" | grep -q xemu_version; then echo "o xemu nao ligou: $(echo "$t" | tail -2 | tr '\n' ' ' | cut -c1-120)"
  elif ! echo "$t" | grep -q "glamor initialized"; then echo "sem glamor: $(echo "$t" | grep -m1 -iE 'glamor|llvmpipe' | cut -c1-120)"
  elif echo "$t" | grep -q llvmpipe; then echo "llvmpipe: $(echo "$t" | grep -m1 llvmpipe | cut -c1-120)"
  else echo "glamor, sem llvmpipe"; fi; }
Q3D=${Q/-vga std -display none/-vga none -device virtio-vga-gl -display sdl,gl=on}
D=teste/t-x3d.img; cp $I/disk.img $D; truncate -s 3G $D
(
  sleep 30; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15
  opt 22; k right; sleep 2; fecha
  pasta roms xbox
  for f in mcpx_1.0.bin Complex_4627.bin xbox_hdd.qcow2; do
    log "envio 3d bios/$f: $(up "teste/x/$f" "fs/enviar?a=bios&n=$(enc "$f")")"; done
  log "envio 3d xbox/Teste Xbox.iso: $(up "teste/x/Teste Xbox.iso" "fs/enviar?a=$(enc roms/xbox)&n=$(enc "Teste Xbox.iso")")"
  sleep 15
  k left; sleep 2; k ret; sleep 40
  echo "sendkey esc 3000"; sleep 15; log "xbox 3d: $(x3d)"
  echo quit
) | SDL_VIDEODRIVER=offscreen timeout 600 $Q3D $EFI -drive file=$D,format=raw,if=virtio $NX > teste/q-x3d.log 2>&1
# ---------------------------------------------------------------- processador: fileira no medio, carrossel e fileira no leve
# Copia do disco do bloco principal (perfil thiago em Consoles), sem o interruptor de parar o giro ($Q0). O nivel do perfil
# vem do registro (a linha do login: scrapcade: desempenho N no perfil ...) e e posto no medio e depois no leve. A maquina
# virtual nao tem aceleracao de video, entao a miniatura fica parada nos dois e o processador tem de ficar baixo (girando
# sem aceleracao, ela ocupava todos os nucleos). Os numeros vao para o resumo; sem a linha do login, nao ha medicao.
cpu() {   # % de um núcleo usado pela QEMU do disco $1 em $2 segundos
  local p t0 t1; p=$(pgrep -f "^qemu-system.*$1" | head -1)
  t0=$(awk '{print $14+$15}' /proc/$p/stat); sleep $2; t1=$(awk '{print $14+$15}' /proc/$p/stat)
  echo $(( (t1 - t0) * 100 / ($(getconf CLK_TCK) * $2) )); }
D=teste/t-cpu.img; cp teste/t-sc.img $D
(
  sleep 30; senha; sleep 60; k ret; sleep 20   # perfil: a fileira abre no console do ultimo jogo
  d=$(curl -s -m 10 "$W/fs/baixar?p=$(enc Registros/scrapcade.log)" | sed -n 's/.*scrapcade: desempenho \([0-9]\) no perfil.*/\1/p' | tail -1)
  if [ -z "$d" ]; then log "cpu: o registro nao tem o nivel do perfil (a linha do login)"; else
  opt 48; for i in $(seq $(( (4 - d) % 3 ))); do k right; done; fecha   # da a volta: 0 leve, 1 medio, 2 forte
  sleep 10; log "cpu fileira (medio): $(cpu t-cpu.img 20)%"
  k ret; sleep 10; log "cpu carrossel: $(cpu t-cpu.img 20)%"
  opt 48; k right; k right; fecha   # medio, forte, leve; o segundo Esc volta da lista para a fileira
  sleep 10; log "cpu fileira (leve): $(cpu t-cpu.img 20)%"; fi
  echo quit
) | timeout 400 $Q0 $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080 > teste/q-cpu.log 2>&1
# ---------------------------------------------------------------- telas: as placas de video virtuais (tests/telas.py)
/usr/bin/python3 "$TOS/tests/telas.py" x86_64 2>&1 | tee -a $R >&2
log "fim: $(ls teste/z_*.ppm | wc -l) capturas"
fi   # fim da parte principal
[ "$PARTE" = extras ] || source "$TOS/tests/testar-disco.sh"   # CD e DVD: com tudo, principal ou disco
{ [ "$PARTE" = tudo ] || [ "$PARTE" = extras ]; } && source "$TOS/tests/testar-extra.sh"   # pen drive, tema proprio, perfis, instalar no HD, atualizacao
[ "$PARTE" = tudo ] || exit 0   # as metades nao conferem: o testar-rapido.sh confere tudo junto
# cobertura: drivers, firmwares e Vulkan contra a lista publica de pecas (o conferir.py confere a linha final)
/usr/bin/python3 "$TOS/tests/cobertura.py" "$TOS/output/x86_64" --arch x86_64 \
  --anterior "$TOS/tests/dados/cobertura-anterior.txt" 2>&1 | tee -a $R >&2
# firmwares: so o que o WHENCE cita, com as licencas, e nada da lista de fora (o conferir.py confere a linha final)
/usr/bin/python3 "$TOS/tests/conferir-firmware.py" "$TOS/output/x86_64" 2>&1 | tee -a $R >&2
# microcodigo na frente do initrd, sem os modelos de servidor, e as licencas dele no sistema (o conferir.py confere a linha)
/usr/bin/python3 "$TOS/tests/conferir-initrd.py" "$TOS/output/x86_64/images/atualizacao/initrd.gz" \
  --fora "$TOS/external/board/x86_64/microcodigo-fora.txt" --alvo "$TOS/output/x86_64/target" 2>&1 | tee -a $R >&2
# o hid2hci e a regra da Dell, o nucleo compilado como scrapcade@scrapcade e a marca dele no sistema (o conferir.py confere a linha)
/usr/bin/python3 "$TOS/tests/conferir-imagem.py" "$TOS/output/x86_64" 2>&1 | tee -a $R >&2
if /usr/bin/python3 -c "import PIL" 2>/dev/null; then
  rm -f teste/aprovado
  if /usr/bin/python3 "$TOS/tests/conferir.py" "$TOS/teste" "$TOS/tests/referencias" "$1" && \
     /usr/bin/python3 "$TOS/tests/conferir-bibliotecas.py" "$TOS/output/x86_64/target"; then
    # trava da publicacao: o scripts/publicar-versao.ps1 so sobe a compilacao que passou aqui
    sed -n 's/^BUILD_ID=//p' output/x86_64/target/etc/os-release > teste/aprovado
    echo "APROVADO: compilacao $(cat teste/aprovado) pode ser publicada"
  else
    echo "REPROVADO: corrija antes de publicar"
  fi
else
  echo "Para conferir as telas: sudo apt install python3-pil (ou rode tests/conferir.py num Python com Pillow)"
fi
