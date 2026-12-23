/* tos-video: diz se o video 3D sai da placa ou do processador, pelo Vulkan e pelo OpenGL. O tos-jogar escolhe o
 * desenho do PS3 por ele, e o S98diagnostico mostra a saida. Imprime sempre quatro linhas:
 *   vulkan=placa|processador|nenhum
 *   vulkan_nome=<o primeiro aparelho que nao e processador, senao o primeiro, senao vazio>
 *   opengl=placa|processador|nenhum
 *   opengl_nome=<GL_RENDERER, ou vazio>
 * O Vulkan vem do carregador aberto na hora (dlopen): a versao de 32 bits tem o carregador, mas nenhum driver. O
 * OpenGL vem do EGL sem tela (EGL_PLATFORM_SURFACELESS_MESA), com um contexto OpenGL ES.
 * Com -DTOS_VIDEO_TESTE ficam so as funcoes que decidem (tests/teste-tos-video.c). */
#include <ctype.h>
#include <string.h>

enum { TV_NENHUM, TV_PROCESSADOR, TV_PLACA };

#define TV_TIPO_PROCESSADOR 4   /* VK_PHYSICAL_DEVICE_TYPE_CPU: o lavapipe */

/* tipos: o VkPhysicalDeviceType de cada aparelho Vulkan. Placa quando algum nao e processador. */
int classifica_vulkan(int n, const int *tipos)
{
	int i;

	if (n <= 0 || !tipos)
		return TV_NENHUM;
	for (i = 0; i < n; i++)
		if (tipos[i] != TV_TIPO_PROCESSADOR)
			return TV_PLACA;
	return TV_PROCESSADOR;
}

/* o aparelho que da o nome: o primeiro que nao e processador, senao o primeiro; -1 quando nao ha nenhum */
int escolhe_aparelho(int n, const int *tipos)
{
	int i;

	if (n <= 0 || !tipos)
		return -1;
	for (i = 0; i < n; i++)
		if (tipos[i] != TV_TIPO_PROCESSADOR)
			return i;
	return 0;
}

/* palavra (em minusculas) aparece em s, sem olhar maiusculas e minusculas */
static int contem(const char *s, const char *palavra)
{
	size_t i;

	for (; *s; s++) {
		for (i = 0; palavra[i] && tolower((unsigned char)s[i]) == palavra[i]; i++)
			;
		if (!palavra[i])
			return 1;
	}
	return 0;
}

/* renderer: o GL_RENDERER. llvmpipe, softpipe e lavapipe desenham no processador; o Zink em cima do lavapipe se
 * apresenta como "zink ... (llvmpipe ...)", e o virgl de uma maquina virtual que desenha no processador da maquina
 * de fora, como "virgl (LLVMPIPE ...)", em maiusculas. */
int classifica_gl(const char *renderer)
{
	if (!renderer || !*renderer)
		return TV_NENHUM;
	if (contem(renderer, "llvmpipe") || contem(renderer, "softpipe") || contem(renderer, "lavapipe"))
		return TV_PROCESSADOR;
	return TV_PLACA;
}

#ifndef TOS_VIDEO_TESTE
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <vulkan/vulkan.h>

#define TV_MAX 16

static const char *const TV_NOME[] = { "nenhum", "processador", "placa" };

static void vulkan(void)
{
	static VkPhysicalDeviceProperties p[TV_MAX];
	VkPhysicalDevice aparelhos[TV_MAX];
	char nome[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE] = "";
	int tipos[TV_MAX] = { 0 }, n = 0, i;
	void *lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
	PFN_vkGetInstanceProcAddr proc = lib ? (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr") : NULL;
	PFN_vkCreateInstance criar = proc ? (PFN_vkCreateInstance)proc(NULL, "vkCreateInstance") : NULL;
	VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "tos-video",
	                          .apiVersion = VK_API_VERSION_1_0 };
	VkInstanceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app };
	VkInstance inst;

	if (criar && criar(&info, NULL, &inst) == VK_SUCCESS) {
		PFN_vkEnumeratePhysicalDevices listar =
			(PFN_vkEnumeratePhysicalDevices)proc(inst, "vkEnumeratePhysicalDevices");
		PFN_vkGetPhysicalDeviceProperties propriedades =
			(PFN_vkGetPhysicalDeviceProperties)proc(inst, "vkGetPhysicalDeviceProperties");
		PFN_vkDestroyInstance destruir = (PFN_vkDestroyInstance)proc(inst, "vkDestroyInstance");
		uint32_t qtd = TV_MAX;
		VkResult r = listar ? listar(inst, &qtd, aparelhos) : VK_ERROR_INITIALIZATION_FAILED;

		if ((r == VK_SUCCESS || r == VK_INCOMPLETE) && propriedades) {
			for (n = 0; n < (int)qtd; n++) {
				propriedades(aparelhos[n], &p[n]);
				tipos[n] = p[n].deviceType;
			}
			i = escolhe_aparelho(n, tipos);
			if (i >= 0)
				snprintf(nome, sizeof nome, "%s", p[i].deviceName);
		}
		if (destruir)
			destruir(inst, NULL);
	}
	printf("vulkan=%s\nvulkan_nome=%s\n", TV_NOME[classifica_vulkan(n, tipos)], nome);
}

static void opengl(void)
{
	static const EGLint atributos[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	char nome[256] = "";
	PFNEGLGETPLATFORMDISPLAYEXTPROC tela =
		(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	EGLDisplay d = tela ? tela(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL) : EGL_NO_DISPLAY;

	if (d != EGL_NO_DISPLAY && eglInitialize(d, NULL, NULL)) {
		EGLContext c = eglBindAPI(EGL_OPENGL_ES_API) ?
			eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, atributos) : EGL_NO_CONTEXT;

		if (c != EGL_NO_CONTEXT) {
			if (eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) {
				const GLubyte *r = glGetString(GL_RENDERER);

				if (r)
					snprintf(nome, sizeof nome, "%s", (const char *)r);
				eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			}
			eglDestroyContext(d, c);
		}
		eglTerminate(d);
	}
	printf("opengl=%s\nopengl_nome=%s\n", TV_NOME[classifica_gl(nome)], nome);
}

int main(void)
{
	alarm(10);   /* um driver travado nao segura o tos-jogar nem o diagnostico: em 10 s o processo e encerrado */
	vulkan();
	fflush(stdout);   /* as linhas do Vulkan ficam mesmo se o OpenGL travar */
	opengl();
	return 0;
}
#endif
