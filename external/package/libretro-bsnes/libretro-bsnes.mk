################################################################################
#
# libretro-bsnes
#
################################################################################

LIBRETRO_BSNES_VERSION = 63ee22f7af8f5d1ada295c2c98fd7bf261fa62a7
LIBRETRO_BSNES_SITE = $(call github,libretro,bsnes,$(LIBRETRO_BSNES_VERSION))
LIBRETRO_BSNES_LICENSE = GPL-3.0
LIBRETRO_BSNES_DEPENDENCIES = 

# ScrapCade: o bsnes/GNUmakefile soma -march=native quando local=true, que é o padrão (o target-libretro/GNUmakefile
# só põe local := false depois dessa decisão), e o compilador ARM recusa o "native". No ARM vai local=false.
ifeq ($(BR2_aarch64),y)
LIBRETRO_BSNES_LOCAL = local=false
endif

define LIBRETRO_BSNES_BUILD_CMDS
	$(TARGET_MAKE_ENV) CFLAGS="$(TARGET_CFLAGS)" CXXFLAGS="$(TARGET_CXXFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" $(MAKE) -C $(@D)/bsnes target=libretro binary=library platform=linux CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" compiler="$(TARGET_CXX)" $(LIBRETRO_BSNES_LOCAL)
endef

define LIBRETRO_BSNES_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0644 $$(find $(@D) -name bsnes_libretro.so | head -1) $(TARGET_DIR)/usr/lib/libretro/bsnes_libretro.so
endef

$(eval $(generic-package))
