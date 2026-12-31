################################################################################
#
# libretro-melonds
#
################################################################################

LIBRETRO_MELONDS_VERSION = 66b5d2634cd0a79030562811e6e05f5532f800ba
LIBRETRO_MELONDS_SITE = $(call github,libretro,melonDS,$(LIBRETRO_MELONDS_VERSION))
LIBRETRO_MELONDS_LICENSE = GPL-3.0
LIBRETRO_MELONDS_DEPENDENCIES = mesa3d

# -z noexecstack: um arquivo em assembly sem a nota GNU-stack deixava a pilha executavel, e o glibc 2.41
# recusa abrir o nucleo ("cannot enable executable stack"): o Nintendo DS nao abria na v0.22
define LIBRETRO_MELONDS_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS) -Wl,-z,noexecstack" $(MAKE) -C $(@D) platform=unix CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)" $(LIBRETRO_MELONDS_ARM)
endef

define LIBRETRO_MELONDS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/melonds_libretro.so $(TARGET_DIR)/usr/lib/libretro/melonds_libretro.so
endef

# ScrapCade: no ARM de 64 bits, a compilação para se o núcleo sair sem o recompilador (TOS_CONFERE_RECOMPILADOR,
# no external.mk)
ifeq ($(BR2_aarch64),y)
# o Makefile tiraria a arquitetura do uname -m da máquina que compila (x86_64: o JIT e o OpenGL de PC). Com
# ARCH=arm64 vão o JIT de ARM de 64 bits e o desenho pelo processador: o renderizador OpenGL do melonDS é só de
# OpenGL de PC, que o RetroArch do ARM recusa
LIBRETRO_MELONDS_ARM = ARCH=arm64
define LIBRETRO_MELONDS_CONFERE_RECOMPILADOR
	$(call TOS_CONFERE_RECOMPILADOR,melonds,*/src/ARMJIT_A64/ARMJIT_Compiler.o)
endef
LIBRETRO_MELONDS_POST_BUILD_HOOKS += LIBRETRO_MELONDS_CONFERE_RECOMPILADOR
endif

$(eval $(generic-package))
