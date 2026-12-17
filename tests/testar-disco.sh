#!/bin/bash
# Bloco do leitor de CD e DVD (chamado pelo tests/testar.sh; so ele: PARTE=disco bash tests/testar.sh): o item Disco
# na fileira e no carrossel, os avisos, o nome pelo indice de codigos, o Saturn e o PS2 pelo leitor, com discos falsos
# (tests/disco-falso.py) no leitor emulado da QEMU. Usa as funcoes e variaveis do testar.sh (k, shot, senha, opt, fecha, log, up, enc, Q, EFI,
# I, RO, TOS). O PS2 roda o disco so com BIOS_DO_USUARIO=<pasta das BIOS do usuario>: a BIOS de PS2 dele
# (pcsx2/bios/*.bin) vai so para a imagem de teste, em teste/, fora do repositorio.

# ---------------------------------------------------------------- CD e DVD: leitor emulado da QEMU
# O leitor emulado da QEMU so tem uma faixa de dados e nao atende o RetroArch como um leitor de verdade: o indice do
# disco que ele monta vem vazio, e o PCSX nao le setores por ele. Os nucleos pelo cdrom:// param ao abrir o disco;
# aqui se confere o menu e o nucleo certo abrindo o leitor, e o jogo rodando so no leitor de verdade. O PS2 le o leitor
# como arquivo (/dev/srN) e roda aqui. Entre dois discos o leitor fica vazio uns segundos, como numa troca de verdade
# (a vigia ve o leitor vazio).
baixar() { curl -s -m 10 "$W/fs/baixar?p=$(enc "$1")"; }
pasta() { curl -s -m 10 -X POST "$W/fs/pasta?a=$(enc "$1")&n=$(enc "$2")" -o /dev/null; }   # como o "Nova pasta"
python3 -I tests/disco-falso.py teste/disco-psx.iso psx SLUS-99999         # fora do indice: "Disco de PlayStation", sem capa
python3 -I tests/disco-falso.py teste/disco-psx-nome.iso psx SCUS-94163    # no indice: "Final Fantasy VII (USA) (Disc 1)"
python3 -I tests/disco-falso.py teste/disco-filme.iso filme
python3 -I tests/disco-falso.py teste/disco-saturn.iso saturn MK-99999    # Saturn: so a abertura do disco (sem BIOS)
python3 -I tests/disco-falso.py teste/disco-ps2.iso ps2 SLUS-99999        # PS2: o LRPS2 le o SYSTEM.CNF pelo leitor
head -c 131072 /dev/zero > teste/disco-cartao.srm                          # um cartao de memoria de PlayStation vazio
D=teste/t-disco.img; cp $I/disk.img $D; truncate -s 3G $D
W=http://127.0.0.1:18080
(
  sleep 30; senha; sleep 60
  k ret; sleep 3; k t h i a g o; k ret; sleep 3; k ret; sleep 3; k ret; sleep 15   # primeiro uso, como no bloco do ScrapCade
  up "$RO/nes/Aventura de Teste.nes" "envio/$(enc "Aventura de Teste.nes")" > /dev/null
  for t in $(seq 24); do curl -s -m 10 "$W/fs/lista?p=$(enc roms/nes)" | grep -q "Aventura de Teste" && break; sleep 5; done
  sleep 20; shot disco_vazio                                                       # leitor vazio: a fileira de sempre
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 10; shot disco_entrou      # Disco na frente, selecionado
  log "disco aviso: $(baixar Registros/scrapcade.log | grep -o 'aviso Disco de PlayStation no leitor' | tail -1)"
  # um disco.srm na pasta do jogo do disco: durante o jogo ele vira drive<D>.srm, e na volta, disco.srm de novo
  pasta saves psx; pasta saves/psx Discos; pasta saves/psx/Discos SLUS-99999
  log "disco cartao: $(up teste/disco-cartao.srm "fs/enviar?a=$(enc saves/psx/Discos/SLUS-99999)&n=disco.srm")"
  k ret; sleep 30; echo "sendkey esc 1000"; sleep 75; shot disco_voltou            # A abre direto; a volta fica no Disco
  # a volta: o disco vem do guardado em /tmp (sem ler os setores de novo) e a fileira ja abre no Disco, sem deslizar
  log "disco volta: $(baixar Registros/scrapcade.log | grep -o -E 'disco lembrado /dev/sr0|fileira direto no Disco' | tail -2 | tr '\n' ' ')"
  log "disco saves de volta: [$(curl -s -m 10 "$W/fs/lista?p=$(enc saves/psx/Discos/SLUS-99999)" | grep -o -E '(disco|drive[0-9])\.srm' | sort -u | tr '\n' ' ' | sed 's/ $//')]"
  baixar Registros/retroarch.log > teste/disco-retroarch.log   # o registro do jogo do disco (para ler quando algo falhar)
  log "disco leitor: $(grep -o 'psx pcsx_rearmed cdrom://drive[0-9]\.cue' teste/disco-retroarch.log | head -1)"
  log "disco srm: $(grep -o 'Discos/SLUS-99999/drive[0-9]\.srm' teste/disco-retroarch.log | head -1)"   # direto na pasta do jogo
  log "disco estado: $(grep -o 'Discos/SLUS-99999/[^"]*drive[0-9]\.state' teste/disco-retroarch.log | head -1)"   # o de cada disco
  # o codigo do SYSTEM.CNF lido pelo nucleo: na QEMU fica vazio (o PCSX nao le setores pelo leitor dela: "cdrom read
  # failed"); quem confere e o leitor de verdade
  log "disco cue: $(grep -o 'SLUS_\{0,1\}999\.\{0,1\}99' teste/disco-retroarch.log | head -1)"
  log "disco saves: $(curl -s -m 10 "$W/fs/lista?p=$(enc saves/psx/Discos)" | grep -o 'SLUS-99999' | head -1)"
  k right; sleep 2; k ret; sleep 3; k q; sleep 3; shot disco_lista                  # Todos; LB: a lista do disco
  echo "eject -f ide1-cd0"; sleep 8; shot disco_saiu_lista                          # o carrossel volta para Todos
  k esc; sleep 3; shot disco_saiu                                                   # fileira sem o Disco
  opt 22; k right; sleep 2; fecha                                                   # Tela inicial em "Todos os jogos"
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 10; shot disco_carrossel  # o carrossel vai para a lista do disco
  opt 22; k left; sleep 2; fecha
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-filme.iso"; sleep 8
  log "disco filme: $(baixar Registros/scrapcade.log | grep -o 'aviso DVD de filme no leitor.*' | tail -1)"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-psx-nome.iso"; sleep 10; shot disco_nome   # "disco 1 no leitor" embaixo do nome
  log "disco nome: $(baixar Registros/scrapcade.log | grep 'scrapcade: disco ' | tail -1 | sed 's/.*scrapcade: disco //')"
  log "disco numero: $(baixar Registros/scrapcade.log | grep -o 'aviso Disco 1 de Final Fantasy VII no leitor' | tail -1)"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-saturn.iso"; sleep 10                    # Saturn: o A abre o Beetle Saturn
  k ret; sleep 30; echo "sendkey esc 1000"; sleep 75
  baixar Registros/retroarch.log > teste/disco-saturn-retroarch.log
  log "disco saturn leitor: $(grep -o 'saturn mednafen_saturn cdrom://drive[0-9]\.cue' teste/disco-saturn-retroarch.log | head -1)"
  # o Beetle Saturn escreve "Game ID is:" depois de abrir o disco e "Failed to open CD" quando nao abre. Na QEMU e
  # sempre o segundo: o indice do disco que o RetroArch monta pelo leitor dela vem vazio, para todo nucleo pelo
  # cdrom://. O jogo rodando, so no leitor de verdade
  log "disco saturn: $(grep -o -E 'Game ID is:.*|Failed to open CD.*' teste/disco-saturn-retroarch.log | head -1)"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-ps2.iso"; sleep 10                       # PS2: o aviso, com ou sem BIOS
  AV=$(baixar Registros/scrapcade.log | grep -o 'aviso Disco de PlayStation 2.*' | tail -1); log "disco ps2 aviso: $AV"
  if [ -n "${BIOS_DO_USUARIO:-}" ]; then
    # o LRPS2 le o leitor como .iso (o tos-jogar liga /tmp/tos-disco.iso ao /dev/srN) e precisa da BIOS de PS2, que vai
    # da pasta do usuario para a do LRPS2 na imagem de teste
    BI=""; pasta bios pcsx2; pasta bios/pcsx2 bios
    for f in "$BIOS_DO_USUARIO"/pcsx2/bios/*.bin; do
      [ -f "$f" ] && BI="$BI $(up "$f" "fs/enviar?a=$(enc bios/pcsx2/bios)&n=$(enc "$(basename "$f")")")"; done
    log "disco bios do usuario:$BI"
    case "$AV" in *"no leitor"*)
      k ret; sleep 60; echo "sendkey esc 1000"; sleep 75
      baixar Registros/retroarch.log > teste/disco-ps2-retroarch.log
      log "disco ps2: $(grep -o -E '\(SYSTEM\.CNF\) Detected PS2 Disc = .*|CDVDiso Error.*|isoFile: .*|Falha ao carregar.*' teste/disco-ps2-retroarch.log | head -1)" ;;
    esac
  else
    log "disco ps2: pulado (sem BIOS_DO_USUARIO)"
  fi
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 8
  echo system_reset; sleep 30; senha; sleep 60; k ret; sleep 15; shot disco_ao_ligar   # liga com o disco: perfis, depois o Disco
  echo quit
) | timeout 1250 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080 > teste/q-disco.log 2>&1
