################################################################################
#
# libretro-picodrive
#
################################################################################

LIBRETRO_PICODRIVE_VERSION = 1890c2932234c9d30f4cd3851d02228baae8f09e
LIBRETRO_PICODRIVE_SITE = https://github.com/libretro/picodrive.git
LIBRETRO_PICODRIVE_SITE_METHOD = git
LIBRETRO_PICODRIVE_GIT_SUBMODULES = YES
LIBRETRO_PICODRIVE_LICENSE = MAME (nao comercial)

define LIBRETRO_PICODRIVE_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS) -Wno-error=incompatible-pointer-types" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) -f Makefile.libretro platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)" $(LIBRETRO_PICODRIVE_ARM)
endef

define LIBRETRO_PICODRIVE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/picodrive_libretro.so $(TARGET_DIR)/usr/lib/libretro/picodrive_libretro.so
endef

# ScrapCade: no ARM de 64 bits, a compilação para se o núcleo sair sem o recompilador (TOS_CONFERE_RECOMPILADOR,
# no external.mk)
ifeq ($(BR2_aarch64),y)
# o PicoDrive já liga o recompilador do SH2 (o do 32X) sozinho pelo compilador; o ARCH deixa isso escrito
LIBRETRO_PICODRIVE_ARM = ARCH=aarch64
define LIBRETRO_PICODRIVE_CONFERE_RECOMPILADOR
	$(call TOS_CONFERE_RECOMPILADOR,picodrive,*/cpu/sh2/compiler.o)
endef
LIBRETRO_PICODRIVE_POST_BUILD_HOOKS += LIBRETRO_PICODRIVE_CONFERE_RECOMPILADOR
endif

$(eval $(generic-package))
