/* Testes do tos-video: so as funcoes que classificam, sem EGL, Vulkan nem main (TOS_VIDEO_TESTE).
 * Roda pelo tests/teste-tos-video.sh. */
#ifndef TOS_VIDEO_TESTE   /* o tests/teste-tos-video.sh ja passa -DTOS_VIDEO_TESTE */
#define TOS_VIDEO_TESTE
#endif
#include "../external/package/tos-video/src/tos-video.c"
#include <stdio.h>

static int falhas;
#define ok(c) do { if (c) printf("ok: %s\n", #c); else { printf("FALHA: %s (linha %d)\n", #c, __LINE__); falhas++; } } while (0)

int main(void)
{
	/* tipos do Vulkan: 1 integrada, 2 dedicada, 4 processador (VK_PHYSICAL_DEVICE_TYPE_CPU, o lavapipe) */
	ok(classifica_vulkan(0, NULL) == TV_NENHUM);
	ok(classifica_vulkan(1, (int[]){4}) == TV_PROCESSADOR);      /* so o lavapipe */
	ok(classifica_vulkan(2, (int[]){1, 2}) == TV_PLACA);         /* integrada e dedicada */
	ok(classifica_vulkan(2, (int[]){4, 1}) == TV_PLACA);
	/* o nome que vai no vulkan_nome: o primeiro que nao e processador, senao o primeiro, senao nenhum */
	ok(escolhe_aparelho(0, NULL) == -1);
	ok(escolhe_aparelho(2, (int[]){4, 1}) == 1);
	ok(escolhe_aparelho(2, (int[]){2, 1}) == 0);
	ok(escolhe_aparelho(2, (int[]){4, 4}) == 0);
	ok(classifica_gl(NULL) == TV_NENHUM);
	ok(classifica_gl("") == TV_NENHUM);
	ok(classifica_gl("llvmpipe (LLVM 21.1.8, 256 bits)") == TV_PROCESSADOR);
	ok(classifica_gl("zink Vulkan 1.4(llvmpipe (LLVM 21.1.8, 256 bits))") == TV_PROCESSADOR);
	ok(classifica_gl("softpipe") == TV_PROCESSADOR);
	ok(classifica_gl("zink Vulkan 1.4(lavapipe)") == TV_PROCESSADOR);
	/* maquina virtual com 3D que desenha no processador da maquina de fora: o virgl escreve o nome em maiusculas */
	ok(classifica_gl("virgl (LLVMPIPE (LLVM 20.1.2, 256 bits))") == TV_PROCESSADOR);
	ok(classifica_gl("virgl (AMD Radeon Graphics)") == TV_PLACA);
	ok(classifica_gl("AMD Radeon Graphics (radeonsi, renoir, ACO, DRM 3.61)") == TV_PLACA);
	printf("teste-tos-video: %d falhas\n", falhas);
	return falhas != 0;
}
