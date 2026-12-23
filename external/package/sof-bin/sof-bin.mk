################################################################################
#
# sof-bin: firmware e topologias do processador de som da Intel (SOF), para o som de reserva do S12som
#
################################################################################

SOF_BIN_VERSION = 2026.09.2
SOF_BIN_SITE = https://github.com/thesofproject/sof-bin/releases/download/v$(SOF_BIN_VERSION)
SOF_BIN_LICENSE = BSD-3-Clause
SOF_BIN_LICENSE_FILES = LICENCE.Intel LICENCE.NXP Notice.NXP

# como o install.sh do pacote: as pastas sof* (sof, sof-ipc4, sof-ipc4-lib, sof-tplg, sof-ipc4-tplg e o atalho
# sof-ace-tplg) em /lib/firmware/intel, sem as ferramentas de depuracao (tools)
define SOF_BIN_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/lib/firmware/intel
	cp -a $(@D)/sof* $(TARGET_DIR)/lib/firmware/intel/
	$(foreach f,$(SOF_BIN_LICENSE_FILES),
		$(INSTALL) -D -m 0644 $(@D)/$(f) $(TARGET_DIR)/usr/share/licenses/sof-bin/$(f)
	)
endef

$(eval $(generic-package))
