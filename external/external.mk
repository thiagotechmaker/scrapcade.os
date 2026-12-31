# ScrapCade: no ARM de 64 bits, cada núcleo com recompilador confere, ao fim da compilação, que ele entrou (desenho:
# "a construção confere um por um"). Sem o recompilador o núcleo compila e funciona, só que lento no Raspberry Pi, e
# ninguém notaria. Uso, num gancho POST_BUILD do pacote:
#   $(call TOS_CONFERE_RECOMPILADOR,<núcleo>,<padrão do find -path de um objeto do recompilador>)
define TOS_CONFERE_RECOMPILADOR
	$(Q)if [ -n "$$(find $(@D) -path '$(2)' -print -quit)" ]; then \
		echo "$(1): recompilador para ARM de 64 bits conferido"; \
	else \
		echo "$(1): sem o recompilador para ARM de 64 bits"; exit 1; \
	fi
endef

include $(sort $(wildcard $(BR2_EXTERNAL_TOS_PATH)/package/*/*.mk))

# ScrapCade OS: logo da tela de boot do kernel (no lugar do pinguim), centralizada por fbcon=logo-pos:center
define TOS_LINUX_LOGO
	cp $(BR2_EXTERNAL_TOS_PATH)/board/common/logo_scrapcade_clut224.ppm \
		$(LINUX_DIR)/drivers/video/logo/logo_linux_clut224.ppm
endef
LINUX_PRE_BUILD_HOOKS += TOS_LINUX_LOGO

# ScrapCade: a construção para se uma opção pedida não está na configuração final do núcleo (desenho, decisão 3)
define TOS_CONFERIR_NUCLEO
	python3 $(BR2_EXTERNAL_TOS_PATH)/board/common/conferir-nucleo.py --fonte $(LINUX_DIR) \
		--final $(LINUX_DIR)/.config $(if $(BR2_i386),--arch i686) $(if $(BR2_aarch64),--arch arm64) \
		$(call qstrip,$(BR2_LINUX_KERNEL_CUSTOM_CONFIG_FILE)) $(call qstrip,$(BR2_LINUX_KERNEL_CONFIG_FRAGMENT_FILES))
endef
LINUX_POST_CONFIGURE_HOOKS += TOS_CONFERIR_NUCLEO

# ScrapCade: o núcleo compilado como scrapcade@scrapcade, e não com o nome de quem compilou e do PC dele. O nome
# aparece no /proc/version e na primeira linha das mensagens do núcleo (dmesg).
LINUX_MAKE_ENV += KBUILD_BUILD_USER=scrapcade KBUILD_BUILD_HOST=scrapcade

# ScrapCade: a marca do núcleo (o UTS_VERSION, o que o uname -v mostra) numa linha em lib/modules/<versão>/tos-nucleo.
# Quem lê: o confere_par do initrd (board/common/initramfs/atualizacao.sh) e o S02nucleo, que só aceitam o par núcleo
# e sistema com a mesma marca, e o tests/conferir-imagem.py, que a compara com o texto da versão no bzImage.
define TOS_MARCA_NUCLEO
	sed -n 's/.*UTS_VERSION "\(.*\)"$$/\1/p' $(LINUX_DIR)/include/generated/utsversion.h \
		> $(TARGET_DIR)/lib/modules/$(LINUX_VERSION_PROBED)/tos-nucleo
	test -s $(TARGET_DIR)/lib/modules/$(LINUX_VERSION_PROBED)/tos-nucleo
endef
LINUX_POST_INSTALL_TARGET_HOOKS += TOS_MARCA_NUCLEO

# ScrapCade: as sobreposições que o config.txt do Raspberry usa (o vídeo vc4-kms-v3d do Pi 4 e do Pi 5, e o mapa
# delas), em images/overlays/. O Buildroot só compila as descrições de placa da receita; o dtbs do núcleo do Raspberry
# compila também as sobreposições (arch/arm64/boot/dts/overlays).
ifeq ($(BR2_aarch64),y)
TOS_SOBREPOSICOES = overlay_map.dtb vc4-kms-v3d-pi4.dtbo vc4-kms-v3d-pi5.dtbo
define TOS_LINUX_SOBREPOSICOES
	$(LINUX_MAKE_ENV) $(BR2_MAKE) $(LINUX_MAKE_FLAGS) -C $(LINUX_DIR) dtbs
	$(foreach f,$(TOS_SOBREPOSICOES),\
		$(INSTALL) -D -m 0644 $(LINUX_DIR)/arch/arm64/boot/dts/overlays/$(f) $(BINARIES_DIR)/overlays/$(f)$(sep))
endef
LINUX_POST_INSTALL_IMAGES_HOOKS += TOS_LINUX_SOBREPOSICOES
endif

# ScrapCade: firmwares de PC que o linux-firmware publicou depois da versão do Buildroot (20251011), avulsos de uma
# etiqueta do repositório oficial, pelo espelho do GitLab (o git.kernel.org recusa download automático). O sha256 de
# cada um fica em board/common/patches/linux-firmware/linux-firmware.hash, e o trecho do WHENCE deles, com as
# licenças, em board/common/firmware-<etiqueta>.whence. O gancho põe os arquivos na árvore e o trecho no WHENCE; daí
# o escolher-firmware.py (post-build) os trata como os outros. O WHENCE da etiqueta não é baixado: o check-hash
# compara pelo nome, e o linux-firmware.hash do Buildroot já tem um WHENCE, o da 20251011.
TOS_FIRMWARE_ETIQUETA = 20261124
TOS_FIRMWARE_AVULSO = \
	intel/iwlwifi/iwlwifi-sc-a0-gf-a0-100.ucode \
	intel/iwlwifi/iwlwifi-sc-a0-wh-b0-101.ucode \
	i915/xe3lpd_3002_dmc.bin \
	rtl_bt/rtl8761cu_config.bin \
	rtl_bt/rtl8761cu_fw.bin
LINUX_FIRMWARE_EXTRA_DOWNLOADS += \
	$(addprefix https://gitlab.com/kernel-firmware/linux-firmware/-/raw/$(TOS_FIRMWARE_ETIQUETA)/,$(TOS_FIRMWARE_AVULSO))
define TOS_JUNTAR_FIRMWARE
	for f in $(TOS_FIRMWARE_AVULSO); do \
		if grep -qxF "File: $$f" $(@D)/WHENCE; then \
			echo "linux-firmware $(LINUX_FIRMWARE_VERSION) já tem $$f: tire de TOS_FIRMWARE_AVULSO"; exit 1; \
		fi; \
		$(INSTALL) -D -m 0644 $(LINUX_FIRMWARE_DL_DIR)/$${f##*/} $(@D)/$$f || exit 1; \
	done
	cat $(BR2_EXTERNAL_TOS_PATH)/board/common/firmware-$(TOS_FIRMWARE_ETIQUETA).whence >> $(@D)/WHENCE
endef
LINUX_FIRMWARE_POST_EXTRACT_HOOKS += TOS_JUNTAR_FIRMWARE

# ScrapCade: Vulkan da AMD (RADV) e da NVIDIA (NVK) no Mesa de 64 bits (desenho, decisão 5), sem mexer no Buildroot
ifeq ($(BR2_x86_64)$(BR2_PACKAGE_MESA3D_VULKAN_DRIVER),yy)
TOS_MESA3D_CRATES = paste@1.0.14 syn@2.0.87 quote@1.0.35 proc-macro2@1.0.86 unicode-ident@1.0.12 rustc-hash@2.1.1
MESA3D_VULKAN_DRIVERS-y += amd nouveau
# com o Rusticl ligado, o mesa3d.mk já põe estas duas (repetir quebra o arquivo de compilação cruzada do meson)
ifneq ($(BR2_PACKAGE_MESA3D_RUSTICL),y)
MESA3D_CONF_OPTS += -Drust_std=2021
MESA3D_MESON_EXTRA_BINARIES += rust=['$(HOST_DIR)/bin/rustc','--target=$(RUSTC_TARGET_NAME)'] rust_ld='$(TARGET_CROSS)gcc'
endif
MESA3D_EXTRA_DOWNLOADS += $(foreach c,$(TOS_MESA3D_CRATES),\
	https://static.crates.io/crates/$(word 1,$(subst @, ,$(c)))/$(subst @,-,$(c)).crate)
$(MESA3D_TARGET_CONFIGURE): | host-rustc host-rust-bindgen host-cbindgen
# o meson do Mesa roda sem baixar nada: as bibliotecas vão para o cache dele, com o nome que o .wrap espera
define TOS_MESA3D_CRATES_NO_CACHE
	mkdir -p $(@D)/subprojects/packagecache
	$(foreach c,$(TOS_MESA3D_CRATES),cp $(MESA3D_DL_DIR)/$(subst @,-,$(c)).crate \
		$(@D)/subprojects/packagecache/$(subst @,-,$(c)).tar.gz$(sep))
endef
MESA3D_POST_PATCH_HOOKS += TOS_MESA3D_CRATES_NO_CACHE
endif
