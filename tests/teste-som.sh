#!/bin/sh
# O som de reserva (servico S12som) numa raiz falsa, sem QEMU, no PC que compila e no CI: sh tests/teste-som.sh
# Cada caso monta uma raiz nova (TOS_RAIZ) com os cartoes e os codecs do ALSA (proc/asound/card*/codec#*) e os aparelhos
# PCI (sys/bus/pci/devices/*: vendor, class, o atalho driver e sound/card*). Comandos falsos no comeco do PATH anotam a
# chamada em $RAIZ/chamadas: modprobe, udevadm, sleep (que roda $RAIZ/ao-dormir, se existir) e rmmod (que tambem tira o
# modulo de sys/module e da lista de quem usa cada modulo, como o nucleo).
cd "$(dirname "$0")/.." || exit 1
S12=$PWD/external/board/common/rootfs-overlay/etc/init.d/S12som
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
for c in modprobe udevadm; do printf '#!/bin/sh\necho "%s $*" >> "$TOS_RAIZ/chamadas"\n' $c > "$F/$c"; done
cat > "$F/sleep" <<'X'
#!/bin/sh
echo "sleep $*" >> "$TOS_RAIZ/chamadas"
[ -f "$TOS_RAIZ/ao-dormir" ] && . "$TOS_RAIZ/ao-dormir"
exit 0
X
cat > "$F/rmmod" <<'X'
#!/bin/sh
echo "rmmod $*" >> "$TOS_RAIZ/chamadas"
rm -rf "$TOS_RAIZ/sys/module/$1"
rm -f "$TOS_RAIZ"/sys/module/*/holders/"$1"
X
chmod +x "$F"/*

raiz() {   # raiz nova, sem cartao, aparelho nem modulo
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX")
  mkdir -p "$RAIZ/proc/asound" "$RAIZ/sys/bus/pci/devices" "$RAIZ/sys/module" "$RAIZ/run"
  : > "$RAIZ/chamadas"
}
aparelho() {   # aparelho <endereco> <vendor> <class> [<driver>]: aparelho PCI, ligado ao driver dado
  a=$RAIZ/sys/bus/pci/devices/$1; mkdir -p "$a"
  echo "$2" > "$a/vendor"; echo "$3" > "$a/class"
  [ -z "$4" ] || ln -s "../../../bus/pci/drivers/$4" "$a/driver"
}
cartao() {   # cartao <n> [<endereco do aparelho> [<vendor id do codec>...]]: cartao do ALSA, um codec por vendor id
  n=$1; c=$RAIZ/proc/asound/card$n; mkdir -p "$c"; shift
  [ $# -gt 0 ] || return 0
  mkdir -p "$RAIZ/sys/bus/pci/devices/$1/sound/card$n"; shift
  i=0
  for v in "$@"; do printf 'Codec: Teste %s\nAddress: %s\nVendor Id: %s\n' "$v" $i "$v" > "$c/codec#$i"; i=$((i + 1)); done
}
modulo() {   # modulo <nome> [<quem usa>...]: modulo carregado e a lista de quem usa (holders)
  m=$RAIZ/sys/module/$1; mkdir -p "$m/holders"; shift
  for h in "$@"; do : > "$m/holders/$h"; done
}
decide() { TOS_RAIZ=$RAIZ PATH="$F:$PATH" sh "$S12" decidir; }
inicia() { TOS_RAIZ=$RAIZ PATH="$F:$PATH" sh "$S12" start; }
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
dormiu() { [ "$(grep -c '^sleep' "$RAIZ/chamadas")" = "$1" ]; }
I=0000:00:1f.3     # o som Intel
NV=0000:01:00.1    # o HDMI de uma placa de video NVIDIA

# notebook comum: HDA com alto-falante (Realtek) e HDMI (Intel)
raiz; aparelho $I 0x8086 0x040300 snd_hda_intel; cartao 0 $I 0x10ec0257 0x8086280b
confere realtek '[ "$(decide)" = "nada: tem codec analogico" ] && dormiu 0'

# desktop Intel com processador de som e so o HDMI no HDA
raiz; aparelho $I 0x8086 0x040380 snd_hda_intel; cartao 0 $I 0x8086280b
confere so_hdmi '[ "$(decide)" = recarregar ] && dormiu 0'

# o mesmo, depois da recarga desta partida
: > "$RAIZ/run/tos-som-tentou"
confere ja_tentou '[ "$(decide)" = "nada: ja tentou nesta partida" ] && dormiu 0'

# nenhum codec; o processador de som Intel sem driver
raiz; aparelho $I 0x8086 0x040100
confere sem_placa '[ "$(decide)" = recarregar ] && dormiu 0'

# o HDMI da placa de video AMD (HDA) e o processador de som AMD (ACP, que poe o cartao num aparelho filho: sem espera)
raiz; aparelho 0000:03:00.1 0x1002 0x040300 snd_hda_intel; cartao 0 0000:03:00.1 0x1002aa01
aparelho 0000:04:00.5 0x1022 0x048000 snd_pci_acp6x
confere amd_so_hdmi '[ "$(decide)" = "nada: AMD ja usa o modo automatico" ] && dormiu 0'

# som so por USB: cartao sem codec, nenhum som Intel nem AMD
raiz; cartao 1
confere so_usb '[ "$(decide)" = "nada: sem processador de som Intel" ] && dormiu 0'

# HDA comum da Intel (sem processador de som), so com HDMI
raiz; aparelho $I 0x8086 0x040300 snd_hda_intel; cartao 0 $I 0x8086280b
confere hda_comum '[ "$(decide)" = "nada: sem processador de som Intel" ] && dormiu 0'

# o HDA ainda procura os codecs (sem cartao): espera os 10 s e decide
raiz; aparelho $I 0x8086 0x040380 snd_hda_intel
confere sem_cartao '[ "$(decide)" = recarregar ] && dormiu 10'

# o cartao aparece no segundo segundo: a espera para ali, e o codec Realtek dele conta
raiz; aparelho $I 0x8086 0x040380 snd_hda_intel
cat > "$RAIZ/ao-dormir" <<'X'
if [ "$(grep -c '^sleep' "$TOS_RAIZ/chamadas")" -ge 2 ]; then
  mkdir -p "$TOS_RAIZ/sys/bus/pci/devices/0000:00:1f.3/sound/card0" "$TOS_RAIZ/proc/asound/card0"
  printf 'Codec: Realtek ALC257\nVendor Id: 0x10ec0257\n' > "$TOS_RAIZ/proc/asound/card0/codec#0"
fi
X
confere cartao_aparece '[ "$(decide)" = "nada: tem codec analogico" ] && dormiu 2'

# o HDMI da NVIDIA tambem e do HDA: espera o cartao dele (o S36som liga as saidas de todo cartao, e o HDA agora e modulo)
raiz; aparelho $NV 0x10de 0x040300 snd_hda_intel
confere nvidia_espera '[ "$(decide)" = "nada: sem processador de som Intel" ] && dormiu 10'

# start sem recarga: so anota a decisao
raiz; aparelho $I 0x8086 0x040300 snd_hda_intel; cartao 0 $I 0x10ec0257 0x8086280b; inicia
confere start_nada '[ "$(cat "$RAIZ/run/tos-som.txt")" = "nada: tem codec analogico" ] && [ ! -e "$RAIZ/run/tos-som-tentou" ] && [ ! -e "$RAIZ/run/modprobe.d" ] && [ ! -s "$RAIZ/chamadas" ]'

# start com recarga: tira quem usa o snd_intel_dspcfg (de cima para baixo) e ele mesmo, carrega ele de novo no modo
# automatico e poe de volta todo aparelho de som PCI (o rmmod do HDA solta tambem o HDMI da NVIDIA)
raiz; aparelho $I 0x8086 0x040380 snd_hda_intel; cartao 0 $I 0x8086280b
aparelho $NV 0x10de 0x040300 snd_hda_intel; cartao 1 $NV 0x10de0084
modulo snd_intel_dspcfg snd_hda_intel snd_sof_intel_hda_common
modulo snd_hda_intel
modulo snd_sof_intel_hda_common snd_sof_intel_hda_generic
modulo snd_sof_intel_hda_generic snd_sof_pci_intel_tgl
modulo snd_sof_pci_intel_tgl
inicia
ESPERADO="rmmod snd_hda_intel
rmmod snd_sof_pci_intel_tgl
rmmod snd_sof_intel_hda_generic
rmmod snd_sof_intel_hda_common
rmmod snd_intel_dspcfg
modprobe snd_intel_dspcfg dsp_driver=0
udevadm trigger --action=add --subsystem-match=pci --sysname-match=$I
udevadm trigger --action=add --subsystem-match=pci --sysname-match=$NV
udevadm settle -t 10"
confere start_recarrega '[ "$(cat "$RAIZ/run/tos-som.txt")" = recarregar ] && [ -e "$RAIZ/run/tos-som-tentou" ] && [ "$(cat "$RAIZ/chamadas")" = "$ESPERADO" ] && [ "$(cat "$RAIZ/run/modprobe.d/tos-som.conf")" = "options snd-intel-dspcfg dsp_driver=0" ]'

# start de novo na mesma partida: nao recarrega outra vez (sem laco)
: > "$RAIZ/chamadas"; inicia
confere start_sem_laco '[ "$(cat "$RAIZ/run/tos-som.txt")" = "nada: ja tentou nesta partida" ] && [ ! -s "$RAIZ/chamadas" ]'

# start com recarga e o SOF subindo: o cartao dele aparece no terceiro segundo, num aparelho filho do som Intel (a placa
# de som da maquina, como o sof_sdw); a espera para ali e fica o modo automatico
raiz; aparelho $I 0x8086 0x040100
cat > "$RAIZ/ao-dormir" <<'X'
if [ "$(grep -c '^sleep' "$TOS_RAIZ/chamadas")" -ge 3 ]; then
  mkdir -p "$TOS_RAIZ/sys/bus/pci/devices/0000:00:1f.3/sof_sdw/sound/card0"
fi
X
inicia
ESPERADO="modprobe snd_intel_dspcfg dsp_driver=0
udevadm trigger --action=add --subsystem-match=pci --sysname-match=$I
udevadm settle -t 10
sleep 1
sleep 1
sleep 1"
confere start_sof_sobe '[ "$(cat "$RAIZ/run/tos-som.txt")" = recarregar ] && [ "$(cat "$RAIZ/chamadas")" = "$ESPERADO" ] && [ "$(cat "$RAIZ/run/modprobe.d/tos-som.conf")" = "options snd-intel-dspcfg dsp_driver=0" ]'

# start com recarga e o SOF sem subir (falta topologia ou firmware para o modelo): nenhum cartao no som Intel em 15 s.
# Volta ao HDA (dsp_driver=1), que tinha pelo menos o HDMI, em vez de deixar o PC sem som nenhum a cada partida
raiz; aparelho $I 0x8086 0x040100
inicia
ESPERADO="modprobe snd_intel_dspcfg dsp_driver=0
udevadm trigger --action=add --subsystem-match=pci --sysname-match=$I
udevadm settle -t 10
$(i=0; while [ $i -lt 15 ]; do echo "sleep 1"; i=$((i + 1)); done)
modprobe snd_intel_dspcfg dsp_driver=1
udevadm trigger --action=add --subsystem-match=pci --sysname-match=$I
udevadm settle -t 10"
confere start_sof_nao_sobe '[ "$(cat "$RAIZ/run/tos-som.txt")" = "recarregar: o SOF nao subiu, voltou ao HDA" ] && [ "$(cat "$RAIZ/chamadas")" = "$ESPERADO" ] && [ "$(cat "$RAIZ/run/modprobe.d/tos-som.conf")" = "options snd-intel-dspcfg dsp_driver=1" ]'

echo "teste-som: $falhas falhas"; exit $falhas
