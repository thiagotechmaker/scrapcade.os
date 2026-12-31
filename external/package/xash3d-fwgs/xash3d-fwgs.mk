################################################################################
#
# xash3d-fwgs
#
################################################################################

XASH3D_FWGS_VERSION = 707596f4905689ec224e993fcaa4d4ad66aa67d6
XASH3D_FWGS_SITE = https://github.com/FWGS/xash3d-fwgs.git
XASH3D_FWGS_SITE_METHOD = git
XASH3D_FWGS_GIT_SUBMODULES = YES
XASH3D_FWGS_LICENSE = GPL-3.0+
XASH3D_FWGS_LICENSE_FILES = COPYING
XASH3D_FWGS_DEPENDENCIES = sdl2 freetype
XASH3D_FWGS_CONF_OPTS = -T release --enable-packaging --disable-werror $(if $(BR2_x86_64),--64bits)

# ScrapCade: no ARM, também o renderizador de OpenGL ES do próprio Xash3D (o vídeo do Raspberry Pi é de OpenGL ES);
# o tos-jogar escolhe ele (-ref gles3compat) quando o sistema liga de um cartão de ARM. O --64bits fica só no PC:
# o waf do Xash3D e o do hlsdk-portable só forçam 32 bits no x86_64.
ifeq ($(BR2_aarch64),y)
XASH3D_FWGS_CONF_OPTS += --enable-gles3compat
endif

$(eval $(waf-package))
