################################################################################
#
# libretro-mupen64plus
#
################################################################################

LIBRETRO_MUPEN64PLUS_VERSION = 15bada85906593376e8fd697f1b0b3af3a20f512
LIBRETRO_MUPEN64PLUS_SITE = $(call github,libretro,mupen64plus-libretro-nx,$(LIBRETRO_MUPEN64PLUS_VERSION))
LIBRETRO_MUPEN64PLUS_LICENSE = GPL-2.0
LIBRETRO_MUPEN64PLUS_DEPENDENCIES = mesa3d host-nasm zlib libpng

define LIBRETRO_MUPEN64PLUS_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/. -f Makefile platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)" $(if $(BR2_i386),ARCH=i686) $(LIBRETRO_MUPEN64PLUS_ARM)
endef

define LIBRETRO_MUPEN64PLUS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/./mupen64plus_next_libretro.so $(TARGET_DIR)/usr/lib/libretro/mupen64plus_next_libretro.so
endef

# ScrapCade: no ARM de 64 bits, a compilação para se o núcleo sair sem o recompilador (TOS_CONFERE_RECOMPILADOR,
# no external.mk)
ifeq ($(BR2_aarch64),y)
# o Makefile tiraria a arquitetura do uname -m da máquina que compila (x86_64, com o recompilador de PC): vão
# escritos o recompilador de ARM de 64 bits e o OpenGL ES 3 (o RetroArch do ARM é só de OpenGL ES)
LIBRETRO_MUPEN64PLUS_ARM = ARCH=aarch64 WITH_DYNAREC=aarch64 FORCE_GLES3=1
define LIBRETRO_MUPEN64PLUS_CONFERE_RECOMPILADOR
	$(call TOS_CONFERE_RECOMPILADOR,mupen64plus,*/new_dynarec/arm64/linkage_arm64.o)
endef
LIBRETRO_MUPEN64PLUS_POST_BUILD_HOOKS += LIBRETRO_MUPEN64PLUS_CONFERE_RECOMPILADOR
endif

$(eval $(generic-package))
