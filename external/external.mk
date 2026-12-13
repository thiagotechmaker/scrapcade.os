include $(sort $(wildcard $(BR2_EXTERNAL_TOS_PATH)/package/*/*.mk))

# ScrapCade OS: logo da tela de boot do kernel (no lugar do pinguim), centralizada por fbcon=logo-pos:center
define TOS_LINUX_LOGO
	cp $(BR2_EXTERNAL_TOS_PATH)/board/x86_64/logo_scrapcade_clut224.ppm \
		$(LINUX_DIR)/drivers/video/logo/logo_linux_clut224.ppm
endef
LINUX_PRE_BUILD_HOOKS += TOS_LINUX_LOGO
