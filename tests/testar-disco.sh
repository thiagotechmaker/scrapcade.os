#!/bin/bash
# Bloco do leitor de CD e DVD (chamado pelo tests/testar.sh; so ele: PARTE=disco bash tests/testar.sh): o item Disco
# na fileira e no carrossel, os avisos e o nome pelo indice de codigos, com discos falsos (tests/disco-falso.py) no
# leitor emulado da QEMU. Usa as funcoes e variaveis do testar.sh (k, shot, senha, opt, fecha, log, up, enc, Q, EFI,
# I, RO, TOS).

# ---------------------------------------------------------------- CD e DVD: leitor emulado da QEMU
# A QEMU so entrega uma faixa de dados, em setores do PC: musica, PC Engine CD e PlayStation de verdade so no leitor
# real. Entre dois discos o leitor fica vazio uns segundos, como numa troca de verdade (a vigia ve o leitor vazio).
baixar() { curl -s -m 10 "$W/fs/baixar?p=$(enc "$1")"; }
python3 -I tests/disco-falso.py teste/disco-psx.iso psx SLUS-99999         # fora do indice: "Disco de PlayStation", sem capa
python3 -I tests/disco-falso.py teste/disco-psx-nome.iso psx SCUS-94163    # no indice: o nome (so no registro)
python3 -I tests/disco-falso.py teste/disco-filme.iso filme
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
  k ret; sleep 30; echo "sendkey esc 1000"; sleep 75; shot disco_voltou            # A abre direto; a volta fica no Disco
  baixar Registros/retroarch.log > teste/disco-retroarch.log   # o registro do jogo do disco (para ler quando algo falhar)
  log "disco leitor: $(grep -o 'psx pcsx_rearmed cdrom://drive[0-9]\.cue' teste/disco-retroarch.log | head -1)"
  log "disco srm: $(grep -o 'Discos/SLUS-99999/drive[0-9]\.srm' teste/disco-retroarch.log | head -1)"   # direto na pasta do jogo
  # o codigo do SYSTEM.CNF lido pelo nucleo: na QEMU fica vazio (ela entrega setores de CD de PC, Mode 1, e o PCSX le
  # como PlayStation, Mode 2: 8 bytes fora do lugar); quem confere e o leitor de verdade (Tarefa 9)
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
  echo "change ide1-cd0 $TOS/teste/disco-psx-nome.iso"; sleep 10
  log "disco nome: $(baixar Registros/scrapcade.log | grep 'scrapcade: disco ' | tail -1 | sed 's/.*scrapcade: disco //')"
  echo "eject -f ide1-cd0"; sleep 5
  echo "change ide1-cd0 $TOS/teste/disco-psx.iso"; sleep 8
  echo system_reset; sleep 30; senha; sleep 60; k ret; sleep 15; shot disco_ao_ligar   # liga com o disco: perfis, depois o Disco
  echo quit
) | timeout 900 $Q $EFI -drive file=$D,format=raw,if=virtio -nic user,model=e1000,hostfwd=tcp:127.0.0.1:18080-:8080 > teste/q-disco.log 2>&1
