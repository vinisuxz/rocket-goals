// Rocket Goals: tela de inicio (passo 1).
// Por enquanto a tela pulsa entre azul escuro e azul turbo. O texto e o menu entram nos proximos passos.
// Aperte Back para sair.

#include <stdbool.h>
#include <stdint.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"
#include "xsdk/texture.h"

enum {
	SPLASH_MS = 2000,
	BUFFERS = 2,
	SWAP_INTERVAL = 1,
	// The Guide's first opening held a frame up 2.7 s (xsdk:docs/HARDWARE.md, "The Guide, milestone 37").
	BEGIN_TIMEOUT_MS = 5000,
	FENCE_TIMEOUT_MS = 1000,
	MAX_WIDTH = 1280,
	PULSE_FRAMES = 120, // um ciclo inteiro do brilho (2 segundos a 60 FPS)
};

static void check_first_frame(uint32_t address, uint32_t width, uint32_t height, uint32_t expected);
static void log_checks(void);

// Cor de fundo da tela de inicio no quadro "frame": vai e volta entre azul escuro e azul turbo.
static uint32_t title_color(uint32_t frame)
{
	const uint32_t phase = frame % PULSE_FRAMES;
	const uint32_t half = PULSE_FRAMES / 2;
	const uint32_t t = phase < half ? phase : PULSE_FRAMES - phase; // 0 ate half e volta
	const uint32_t r = 0x10 + (0x30 - 0x10) * t / half;
	const uint32_t g = 0x20 + (0xA0 - 0x20) * t / half;
	const uint32_t b = 0x50 + (0xFF - 0x50) * t / half;
	return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void run(uint32_t width, uint32_t height)
{
	for (uint32_t frame = 0;; frame++) {
		INPUT_STATE input = { 0 };
		if (XamInputGetState(0, 0, &input) == ERROR_SUCCESS && input.gamepad.buttons & INPUT_GAMEPAD_BACK)
			return;
		uint32_t address;
		const NTSTATUS status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
		if (!NT_SUCCESS(status)) {
			xsdk_log_write("title: xsdk_present_begin failed: 0x%08X", (unsigned)status);
			return;
		}
		// Aqui entram o titulo e o menu nos proximos passos.
		// O resolve copia a eDRAM pra tela e limpa com a cor de fundo do proximo quadro.
		xsdk_gpu_resolve(address, width, height, title_color(frame + 1));
		// O quadro 0 copia o que a eDRAM tinha; o quadro 1 e o primeiro limpo.
		if (frame == 1)
			check_first_frame(address, width, height, title_color(frame));
		xsdk_present_end();
	}
}

int main(void)
{
	xsdk_log_write("rocket goals: aperte Back para sair");
	const NTSTATUS splash = xsdk_splash_show(SPLASH_MS);
	if (!NT_SUCCESS(splash))
		xsdk_log_write("title: xsdk_splash_show failed: 0x%08X", (unsigned)splash);
	NTSTATUS status = xsdk_gpu_open();
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("title: xsdk_gpu_open failed: 0x%08X", (unsigned)status);
		return 1;
	}
	uint32_t width = 0;
	uint32_t height = 0;
	status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
	if (!NT_SUCCESS(status)) {
		// The title's exit gives the GPU back.
		xsdk_log_write("title: xsdk_present_open failed: 0x%08X", (unsigned)status);
		return 1;
	}
	xsdk_log_write("title: the display is %ux%u", (unsigned)width, (unsigned)height);
	run(width, height);
	xsdk_present_close();
	status = xsdk_gpu_close();
	if (!NT_SUCCESS(status))
		xsdk_log_write("title: xsdk_gpu_close failed: 0x%08X", (unsigned)status);
	xsdk_log_write("title: done");
	log_checks();
	return 0;
}

// The checks: what the title can tell of itself from the log, as it can't see the screen.

static uint32_t passed_count;
static uint32_t failed_count;

static void check(const char *name, bool passed)
{
	xsdk_log_write("%s: %s", passed ? "PASS" : "FAIL", name);
	passed_count += passed;
	failed_count += !passed;
}

static void log_checks(void)
{
	xsdk_log_write("checks: %u passed, %u failed", (unsigned)passed_count, (unsigned)failed_count);
}

// Pixel (x, y) of a frame the GPU has resolved, as 0xAARRGGBB. The frame lies in memory as a tiled texture does, so a
// download untiles it, and holds each pixel's bytes B, G, R, then A (xsdk:docs/HARDWARE.md, "A title's buffer on
// screen").
static uint32_t frame_pixel(uint32_t address, uint32_t width, uint32_t height, uint32_t x, uint32_t y)
{
	XsdkTexture frame;
	if (width > MAX_WIDTH || !NT_SUCCESS(xsdk_texture_init(&frame, XSDK_FORMAT_A8R8G8B8, width, height, 1, true)))
		return 0;
	xsdk_texture_attach(&frame, xsdk_present_pixels(address));
	static uint32_t row[MAX_WIDTH];
	xsdk_texture_download_rows(&frame, 0, y, 1, row, sizeof row);
	return __builtin_bswap32(row[x]);
}

// Once the GPU has finished the frame, its middle holds the clear colour.
static void check_first_frame(uint32_t address, uint32_t width, uint32_t height, uint32_t expected)
{
	const NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
	if (!NT_SUCCESS(status))
		xsdk_log_write("title: xsdk_gpu_wait failed: 0x%08X", (unsigned)status);
	const uint32_t pixel = frame_pixel(address, width, height, width / 2, height / 2);
	if (pixel != expected)
		xsdk_log_write("title: the first frame's middle held %08X, not %08X", (unsigned)pixel, (unsigned)expected);
	check("title: the first resolved frame holds the clear colour", NT_SUCCESS(status) && pixel == expected);
}
