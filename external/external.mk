include $(sort $(wildcard $(BR2_EXTERNAL_TOS_PATH)/package/*/*.mk))

# ScrapCade OS: logo da tela de boot do kernel (no lugar do pinguim), centralizada por fbcon=logo-pos:center
define TOS_LINUX_LOGO
	cp $(BR2_EXTERNAL_TOS_PATH)/board/x86_64/logo_scrapcade_clut224.ppm \
		$(LINUX_DIR)/drivers/video/logo/logo_linux_clut224.ppm
endef
LINUX_PRE_BUILD_HOOKS += TOS_LINUX_LOGO

# ScrapCade: a construção para se uma opção pedida não está na configuração final do núcleo (desenho, decisão 3)
define TOS_CONFERIR_NUCLEO
	python3 $(BR2_EXTERNAL_TOS_PATH)/board/x86_64/conferir-nucleo.py --fonte $(LINUX_DIR) \
		--final $(LINUX_DIR)/.config $(if $(BR2_i386),--arch i686) \
		$(call qstrip,$(BR2_LINUX_KERNEL_CUSTOM_CONFIG_FILE)) $(call qstrip,$(BR2_LINUX_KERNEL_CONFIG_FRAGMENT_FILES))
endef
LINUX_POST_CONFIGURE_HOOKS += TOS_CONFERIR_NUCLEO

# ScrapCade: firmwares de PC que o linux-firmware publicou depois da versão do Buildroot (20251011), avulsos de uma
# etiqueta do repositório oficial, pelo espelho do GitLab (o git.kernel.org recusa download automático). O sha256 de
# cada um fica em board/x86_64/patches/linux-firmware/linux-firmware.hash, e o trecho do WHENCE deles, com as
# licenças, em board/x86_64/firmware-<etiqueta>.whence. O gancho põe os arquivos na árvore e o trecho no WHENCE; daí
# o escolher-firmware.py (post-build) os trata como os outros. O WHENCE da etiqueta não é baixado: o check-hash
# compara pelo nome, e o linux-firmware.hash do Buildroot já tem um WHENCE, o da 20251011.
TOS_FIRMWARE_ETIQUETA = 20261124
TOS_FIRMWARE_AVULSO = \
	intel/iwlwifi/iwlwifi-sc-a0-gf-a0-100.ucode \
	intel/iwlwifi/iwlwifi-sc-a0-wh-b0-101.ucode \
	i915/xe3lpd_3002_dmc.bin \
	rtl_bt/rtl8761cu_config.bin \
	rtl_bt/rtl8761cu_fw.bin
LINUX_FIRMWARE_EXTRA_DOWNLOADS += \
	$(addprefix https://gitlab.com/kernel-firmware/linux-firmware/-/raw/$(TOS_FIRMWARE_ETIQUETA)/,$(TOS_FIRMWARE_AVULSO))
define TOS_JUNTAR_FIRMWARE
	for f in $(TOS_FIRMWARE_AVULSO); do \
		if grep -qxF "File: $$f" $(@D)/WHENCE; then \
			echo "linux-firmware $(LINUX_FIRMWARE_VERSION) já tem $$f: tire de TOS_FIRMWARE_AVULSO"; exit 1; \
		fi; \
		$(INSTALL) -D -m 0644 $(LINUX_FIRMWARE_DL_DIR)/$${f##*/} $(@D)/$$f || exit 1; \
	done
	cat $(BR2_EXTERNAL_TOS_PATH)/board/x86_64/firmware-$(TOS_FIRMWARE_ETIQUETA).whence >> $(@D)/WHENCE
endef
LINUX_FIRMWARE_POST_EXTRACT_HOOKS += TOS_JUNTAR_FIRMWARE
