################################################################################
#
# tos-tentativa (reinicia o Raspberry Pi na tentativa única de uma versão nova)
#
################################################################################

TOS_TENTATIVA_VERSION = $(shell cat $(BR2_EXTERNAL_TOS_PATH)/../VERSION)
TOS_TENTATIVA_SITE = $(BR2_EXTERNAL_TOS_PATH)/package/tos-tentativa
TOS_TENTATIVA_SITE_METHOD = local
TOS_TENTATIVA_LICENSE = GPL-3.0-or-later

define TOS_TENTATIVA_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -Wall -o $(@D)/tos-tentativa $(@D)/tos-tentativa.c \
		$(TARGET_LDFLAGS)
endef

define TOS_TENTATIVA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/tos-tentativa $(TARGET_DIR)/usr/sbin/tos-tentativa
endef

$(eval $(generic-package))
