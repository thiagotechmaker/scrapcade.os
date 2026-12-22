#!/bin/sh
# O tos-tela (a tela de cada partida) numa raiz falsa, sem QEMU, no PC que compila e no CI: sh tests/teste-tela.sh
# Cada caso monta uma raiz nova (TOS_RAIZ) e usa comandos falsos no comeco do PATH: reboot, umount, mount e
# tos-carregando anotam a chamada em $RAIZ/chamadas; udevadm e sync nao fazem nada; dmesg imprime uma linha;
# sleep volta na hora.
cd "$(dirname "$0")/.." || exit 1
TELA=$PWD/external/board/common/rootfs-overlay/usr/bin/tos-tela
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
for c in reboot mount tos-carregando; do printf '#!/bin/sh\necho "%s $*" >> "$TOS_RAIZ/chamadas"\n' $c > "$F/$c"; done
cat > "$F/umount" <<'X'
#!/bin/sh
echo "umount $*" >> "$TOS_RAIZ/chamadas"
[ -f "$TOS_RAIZ/umount-falha" ] && [ "$1" = "$TOS_RAIZ/userdata" ] && exit 1   # SCRAP-DADOS presa
exit 0
X
cat > "$F/sleep" <<'X'
#!/bin/sh
# o driver lento: o que esta em $TOS_RAIZ/ao-dormir aparece na raiz na primeira espera
if [ -d "$TOS_RAIZ/ao-dormir" ]; then cp -RP "$TOS_RAIZ/ao-dormir/." "$TOS_RAIZ/"; rm -rf "$TOS_RAIZ/ao-dormir"; fi
exit 0
X
printf '#!/bin/sh\nexit 0\n' > "$F/udevadm"; cp "$F/udevadm" "$F/sync"
printf '#!/bin/sh\necho "[    1.000000] uma linha do dmesg"\n' > "$F/dmesg"
chmod +x "$F"/*

raiz() {   # raiz nova; A e onde os outros ajudantes montam (a raiz, ou o que aparece depois)
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX"); A=$RAIZ
  mkdir -p "$RAIZ/proc/sys/vm" "$RAIZ/etc" "$RAIZ/run" "$RAIZ/dev/dri" "$RAIZ/sys/class/drm" \
           "$RAIZ/sys/bus/pci/devices" "$RAIZ/userdata/system"
  : > "$RAIZ/proc/cmdline"; : > "$RAIZ/chamadas"
  echo "/dev/sda2 /userdata exfat rw 0 0" > "$RAIZ/proc/mounts"
  echo "BUILD_ID=202612220000" > "$RAIZ/etc/os-release"
  M=$RAIZ/lib/modules/6.12.47/kernel/drivers/gpu/drm
  mkdir -p "$M/i915" "$M/amd/amdgpu" "$M/virtio" "$M/vmwgfx"
  : > "$M/i915/i915.ko"; : > "$M/amd/amdgpu/amdgpu.ko"; : > "$M/virtio/virtio-gpu.ko.xz"; : > "$M/vmwgfx/vmwgfx.ko"
}
simples() {   # card0 da tela simples (simpledrm), com monitor
  mkdir -p "$A/sys/class/drm/card0/device" "$A/sys/class/drm/card0-Unknown-1" "$A/dev/dri"
  ln -s ../../../bus/platform/drivers/simple-framebuffer "$A/sys/class/drm/card0/device/driver"
  : > "$A/dev/dri/card0"; echo connected > "$A/sys/class/drm/card0-Unknown-1/status"
}
sem_simples() { rm -rf "$RAIZ"/sys/class/drm/card0 "$RAIZ"/sys/class/drm/card0-* "$RAIZ/dev/dri/card0"; }
placa() {   # placa <nome PCI> <classe> <fabricante> <modelo> [driver] [boot_vga]
  d=$A/sys/bus/pci/devices/$1; mkdir -p "$d"
  echo "$2" > "$d/class"; echo "$3" > "$d/vendor"; echo "$4" > "$d/device"
  [ -n "$5" ] && ln -s "../../../bus/pci/drivers/$5" "$d/driver"
  [ -n "$6" ] && echo "$6" > "$d/boot_vga"
  return 0
}
card() {    # card <n> <driver> <status...>: um cardN de driver de verdade, com uma saida por status
  n=$1; dr=$2; shift 2
  mkdir -p "$A/sys/class/drm/card$n/device" "$A/dev/dri"
  ln -s "../../../bus/pci/drivers/$dr" "$A/sys/class/drm/card$n/device/driver"; : > "$A/dev/dri/card$n"
  i=1; for s in "$@"; do mkdir -p "$A/sys/class/drm/card$n-Saida-$i"; echo "$s" > "$A/sys/class/drm/card$n-Saida-$i/status"; i=$((i + 1)); done
}
intel() { placa 0000:00:02.0 0x030000 0x8086 0x46a6 "$1" 1; }
som() { mkdir -p "$RAIZ/sys/module/snd_hda_core/parameters"; echo -1 > "$RAIZ/sys/module/snd_hda_core/parameters/gpu_bind"; }
nota() { mkdir -p "$RAIZ/userdata/system/configs"; echo "$1" >> "$RAIZ/userdata/system/configs/tela-simples.txt"; }
roda() { TOS_RAIZ=$RAIZ PATH="$F:$PATH" sh "$TELA" "$@"; }
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
estado() { grep -qx "$1" "$RAIZ/run/tos-tela"; }
bloqueado() { grep -qx "blacklist $1" "$RAIZ/run/modprobe.d/tos-tela.conf"; }
tudo() { bloqueado i915 && bloqueado amdgpu && bloqueado virtio_gpu && bloqueado vmwgfx; }
nada() { [ ! -e "$RAIZ/run/modprobe.d/tos-tela.conf" ]; }
reiniciou() { [ "$(tail -n 1 "$RAIZ/chamadas")" = "reboot -f" ]; }
anotou() { grep -qx "$1" "$RAIZ/userdata/system/configs/tela-simples.txt"; }
driver_falha() {   # a partida em que o driver derruba a tela simples e falha
  roda antes; sem_simples; roda depois
}

# antes: o que fica de lado
raiz; echo "tos.seguro=1" > "$RAIZ/proc/cmdline"; roda antes
confere sem_tela_simples 'estado antes=nao && nada'
raiz; simples; echo "quiet tos.seguro=1" > "$RAIZ/proc/cmdline"; som; roda antes
confere compatibilidade_bloqueia 'tudo'
confere compatibilidade_som '[ "$(cat "$RAIZ/sys/module/snd_hda_core/parameters/gpu_bind")" = 0 ]'
confere compatibilidade_motivo 'estado antes=sim && estado motivo=compatibilidade'
raiz; simples; intel; nota "202612220000 8086:46a6"; roda antes
confere anotado 'tudo && estado motivo=driver-falhou'
raiz; simples; intel; nota "202612170633 8086:46a6"; roda antes
confere anotado_outra_versao 'nada && estado motivo='
raiz; simples; som; mkdir -p "$RAIZ/sys/class/dmi/id"; echo VirtualBox > "$RAIZ/sys/class/dmi/id/product_name"; roda antes
confere virtualbox_so_vmware '[ "$(cat "$RAIZ/run/modprobe.d/tos-tela.conf")" = "blacklist vmwgfx" ]'
confere virtualbox_som '[ "$(cat "$RAIZ/sys/module/snd_hda_core/parameters/gpu_bind")" = -1 ]'
confere virtualbox_motivo 'estado motivo=virtualbox'

# depois: o driver que falha
raiz; simples; intel; driver_falha
confere driver_falhou_anota 'anotou "202612220000 8086:46a6"'
confere driver_falhou_registro '[ -s "$RAIZ/userdata/system/logs/tela-driver-falhou.log" ]'
confere driver_falhou_desmonta 'grep -qx "umount $RAIZ/var/lib/connman" "$RAIZ/chamadas" &&
  grep -qx "umount $RAIZ/var/lib/bluetooth" "$RAIZ/chamadas" && grep -qx "umount $RAIZ/userdata" "$RAIZ/chamadas"'
confere driver_falhou_reinicia 'reiniciou'
raiz; simples; intel; : > "$RAIZ/umount-falha"; driver_falha
confere userdata_presa 'grep -qx "mount -o remount,ro $RAIZ/userdata" "$RAIZ/chamadas" && reiniciou'
raiz; simples; intel; echo "tmpfs /userdata tmpfs rw 0 0" > "$RAIZ/proc/mounts"; driver_falha
confere dados_na_memoria '! grep -q reboot "$RAIZ/chamadas" && [ ! -e "$RAIZ/userdata/system/configs/tela-simples.txt" ] &&
  estado camada=nenhuma && estado motivo=falhou-sem-anotar'
raiz; simples; intel; : > "$RAIZ/proc/mounts"; driver_falha
confere sem_userdata '! grep -q reboot "$RAIZ/chamadas" && estado motivo=falhou-sem-anotar'
raiz; simples; intel; roda antes; nota "202612220000 8086:46a6"; sem_simples; roda depois
confere nunca_duas_vezes '! grep -q reboot "$RAIZ/chamadas" && estado camada=nenhuma && estado motivo=falhou-de-novo'
raiz; simples; intel; roda antes; sem_simples; card 1 nouveau disconnected; roda depois
confere notebook_duas_placas 'reiniciou'
raiz; simples; intel; roda antes; sem_simples; card 1 i915 disconnected; rm "$RAIZ/sys/bus/pci/devices/0000:00:02.0/boot_vga"
intel i915; roda depois
confere sem_monitor '! grep -q reboot "$RAIZ/chamadas" && estado camada=driver'
raiz; simples; intel; A=$RAIZ/ao-dormir card 1 i915 connected; A=$RAIZ; driver_falha
confere driver_lento '! grep -q reboot "$RAIZ/chamadas" && estado camada=driver'
raiz; simples; roda antes; sem_simples; card 1 bochs connected; roda depois
confere driver_assumiu 'estado camada=driver && grep -qx "tos-carregando 60" "$RAIZ/chamadas"'
raiz; simples; echo "quiet tos.seguro=1" > "$RAIZ/proc/cmdline"; som; placa 0000:00:1f.3 0x040300 0x8086 0x51c8
roda antes; roda depois
confere som_intel 'grep -qx 0000:00:1f.3 "$RAIZ/sys/bus/pci/drivers_probe" && estado camada=simples'
raiz; simples; intel; placa 0000:01:00.0 0x030000 0x1002 0x67df; driver_falha
confere placas_em_ordem 'anotou "202612220000 1002:67df,8086:46a6"'

# a linha do diagnostico.txt e a tela simples
descreve() {   # descreve <camada> <motivo> <texto esperado>
  raiz; printf 'antes=sim\nmotivo=%s\ncamada=%s\n' "$2" "$1" > "$RAIZ/run/tos-tela"; esperado="== tela: $3"
  confere "descrever_$1_${2:-vazio}" '[ "$(roda descrever)" = "$esperado" ]'
}
descreve driver "" "driver da placa de vídeo"
descreve driver compatibilidade "driver da placa de vídeo"
descreve simples "" "tela simples, sem driver para esta placa"
descreve simples compatibilidade "tela simples, modo de compatibilidade"
descreve simples driver-falhou "tela simples, o driver da placa falhou e o PC reiniciou sem ele"
descreve simples virtualbox "tela simples, VirtualBox (o driver da VMware fica de lado)"
descreve nenhuma falhou-sem-anotar "nenhuma, o driver da placa falhou e não deu para anotar na SCRAP-DADOS"
descreve nenhuma falhou-de-novo "nenhuma, o driver da placa falhou mesmo depois de reiniciar sem ele"
descreve nenhuma "" "nenhuma, o PC não montou tela gráfica e a placa não tem driver"
raiz; printf 'camada=simples\n' > "$RAIZ/run/tos-tela"
confere simples_sim 'roda simples'
raiz; printf 'camada=driver\n' > "$RAIZ/run/tos-tela"
confere simples_nao '! roda simples'
echo "teste-tela: $falhas falhas"; exit $falhas
