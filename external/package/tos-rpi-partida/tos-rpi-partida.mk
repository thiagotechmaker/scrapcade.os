################################################################################
#
# tos-rpi-partida (os arquivos de partida do Raspberry Pi 4, do firmware oficial)
#
################################################################################

# So os tres arquivos de que o cartao precisa, no lugar do pacote inteiro do firmware (190 MB)
TOS_RPI_PARTIDA_VERSION = 12de368723b8825d0b06e2227ada0fa5680b55b0
TOS_RPI_PARTIDA_SITE = https://raw.githubusercontent.com/raspberrypi/firmware/$(TOS_RPI_PARTIDA_VERSION)/boot
TOS_RPI_PARTIDA_SOURCE = start4.elf
TOS_RPI_PARTIDA_EXTRA_DOWNLOADS = fixup4.dat LICENCE.broadcom
TOS_RPI_PARTIDA_LICENSE = BSD-3-Clause
TOS_RPI_PARTIDA_LICENSE_FILES = LICENCE.broadcom
TOS_RPI_PARTIDA_ARQUIVOS = start4.elf fixup4.dat LICENCE.broadcom
TOS_RPI_PARTIDA_INSTALL_TARGET = NO
TOS_RPI_PARTIDA_INSTALL_IMAGES = YES

# os arquivos nao vem num pacote: so a copia para a pasta de compilacao
define TOS_RPI_PARTIDA_EXTRACT_CMDS
	cp $(addprefix $(TOS_RPI_PARTIDA_DL_DIR)/,$(TOS_RPI_PARTIDA_ARQUIVOS)) $(@D)/
endef

define TOS_RPI_PARTIDA_INSTALL_IMAGES_CMDS
	$(INSTALL) -d -m 0755 $(BINARIES_DIR)/rpi-partida
	$(INSTALL) -m 0644 $(addprefix $(@D)/,$(TOS_RPI_PARTIDA_ARQUIVOS)) $(BINARIES_DIR)/rpi-partida/
endef

$(eval $(generic-package))
