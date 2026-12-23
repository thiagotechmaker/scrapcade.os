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
