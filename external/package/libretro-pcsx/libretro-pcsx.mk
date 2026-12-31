################################################################################
#
# libretro-pcsx
#
################################################################################

LIBRETRO_PCSX_VERSION = 7b0e8f8fadfbce3d170d195b9d9eecaabfa08c8e
LIBRETRO_PCSX_SITE = $(call github,libretro,pcsx_rearmed,$(LIBRETRO_PCSX_VERSION))
LIBRETRO_PCSX_LICENSE = GPL-2.0
LIBRETRO_PCSX_DEPENDENCIES =

# leitor de CD fisico ligado: nesse commit ele chama dir_list_new e compat_strcasestr, duas funcoes do
# libretro-common que o Makefile nao compilava (com o "-z now" do sistema o nucleo inteiro nao abria);
# o patch 0001 acrescenta as duas

define LIBRETRO_PCSX_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		$(MAKE) -C $(@D)/. -f Makefile.libretro platform=unix HAVE_PHYSICAL_CDROM=1 \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)" $(LIBRETRO_PCSX_ARM)
endef

define LIBRETRO_PCSX_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $(@D)/./pcsx_rearmed_libretro.so $(TARGET_DIR)/usr/lib/libretro/pcsx_rearmed_libretro.so
endef

# ScrapCade: no ARM de 64 bits, a compilação para se o núcleo sair sem o recompilador (TOS_CONFERE_RECOMPILADOR,
# no external.mk)
ifeq ($(BR2_aarch64),y)
# o PCSX já liga o recompilador (ari64) sozinho pelo compilador; as duas opções deixam isso escrito
LIBRETRO_PCSX_ARM = ARCH=aarch64 DYNAREC=ari64
define LIBRETRO_PCSX_CONFERE_RECOMPILADOR
	$(call TOS_CONFERE_RECOMPILADOR,pcsx,*/libpcsxcore/new_dynarec/linkage_arm64.o)
endef
LIBRETRO_PCSX_POST_BUILD_HOOKS += LIBRETRO_PCSX_CONFERE_RECOMPILADOR
endif

$(eval $(generic-package))
