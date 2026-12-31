################################################################################
#
# libretro-gpsp
#
################################################################################

LIBRETRO_GPSP_VERSION = 5819380c2ffb0900219d700a382ee68c464ebb99
LIBRETRO_GPSP_SITE = $(call github,libretro,gpsp,$(LIBRETRO_GPSP_VERSION))
LIBRETRO_GPSP_LICENSE = GPL-2.0

define LIBRETRO_GPSP_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D) -f Makefile platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)" $(LIBRETRO_GPSP_ARM)
endef

define LIBRETRO_GPSP_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/gpsp_libretro.so $(TARGET_DIR)/usr/lib/libretro/gpsp_libretro.so
endef

# ScrapCade: no ARM de 64 bits, a compilação para se o núcleo sair sem o recompilador (TOS_CONFERE_RECOMPILADOR,
# no external.mk)
ifeq ($(BR2_aarch64),y)
# o Makefile do gpSP não lê o ARCH: tira a arquitetura do uname -a da máquina que compila (x86_64) e montaria o
# recompilador de PC. No ARM vão os valores do bloco arm64 do próprio Makefile.
LIBRETRO_GPSP_ARM = CPU_ARCH=arm64 HAVE_DYNAREC=1 MMAP_JIT_CACHE=1
define LIBRETRO_GPSP_CONFERE_RECOMPILADOR
	$(call TOS_CONFERE_RECOMPILADOR,gpsp,*/arm/arm64_stub.o)
endef
LIBRETRO_GPSP_POST_BUILD_HOOKS += LIBRETRO_GPSP_CONFERE_RECOMPILADOR
endif

$(eval $(generic-package))
