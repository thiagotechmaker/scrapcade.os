################################################################################
#
# tos-video (diz se o vídeo 3D sai da placa ou do processador, pelo Vulkan e pelo OpenGL)
#
################################################################################

TOS_VIDEO_VERSION = $(shell cat $(BR2_EXTERNAL_TOS_PATH)/../VERSION)
TOS_VIDEO_SITE = $(BR2_EXTERNAL_TOS_PATH)/package/tos-video/src
TOS_VIDEO_SITE_METHOD = local
TOS_VIDEO_LICENSE = GPL-3.0-or-later
TOS_VIDEO_DEPENDENCIES = libegl libgles vulkan-headers

define TOS_VIDEO_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -std=gnu99 -Wall -o $(@D)/tos-video $(@D)/tos-video.c \
		$(TARGET_LDFLAGS) -lEGL -lGLESv2 -ldl
endef

define TOS_VIDEO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/tos-video $(TARGET_DIR)/usr/bin/tos-video
endef

$(eval $(generic-package))
