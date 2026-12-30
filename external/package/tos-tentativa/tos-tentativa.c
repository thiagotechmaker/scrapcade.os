/*
 * tos-tentativa: reinicia o Raspberry Pi na tentativa unica de uma versao nova ("0 tryboot"), quando a atualizacao
 * deixou a marca /run-tos-tentativa. O firmware do Pi liga entao uma vez pelo tryboot.txt; na partida seguinte, volta
 * ao config.txt. Roda no fim do desligamento (inittab), depois do umount -a -r: por isso a marca fica na raiz, e nao
 * no /tmp. Sem a marca, sai sem fazer nada.
 *   TOS_RAIZ: raiz falsa para o teste (tests/teste-cartao.sh)
 *   TOS_TENTATIVA_ENSAIO=1: imprime a chamada em vez de reiniciar
 */
#define _GNU_SOURCE
#include <linux/reboot.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void)
{
	const char *raiz = getenv("TOS_RAIZ");
	const char *ensaio = getenv("TOS_TENTATIVA_ENSAIO");
	char marca[4096];

	snprintf(marca, sizeof marca, "%s/run-tos-tentativa", raiz ? raiz : "");
	if (access(marca, F_OK) != 0)
		return 0;
	sync();
	if (ensaio && strcmp(ensaio, "1") == 0) {
		puts("reboot RESTART2 0 tryboot");
		return 0;
	}
	syscall(SYS_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2, LINUX_REBOOT_CMD_RESTART2, "0 tryboot");
	perror("tos-tentativa");
	return 1;
}
