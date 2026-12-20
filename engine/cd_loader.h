#pragma once

#include <psxgpu.h>

typedef struct {
    uint32_t mode;
    uint16_t image_x;
    uint16_t image_y;
    uint16_t image_width;
    uint16_t image_height;
    uint16_t clut_x;
    uint16_t clut_y;
} CD_TEXTURE;

int cd_load_image(const char *path, CD_TEXTURE *texture);
int cd_load_image_with_clut(const char *path, CD_TEXTURE *texture,
                            uint16_t clut_x, uint16_t clut_y);
uint8_t cd_texture_pixels_per_vram_word(const CD_TEXTURE *texture);
int cd_texture_advance_x(CD_TEXTURE *texture, uint32_t pixels);
char* cd_read_txt(const char* path);

/* Garantiza que el controlador de CD se haya inicializado (CdInit) una sola vez.
 * Devuelve 1 si el controlador esta listo, 0 si fallo la inicializacion. */
int cd_ensure_init(void);

/* Lee un archivo binario del CD y lo copia en el buffer del llamador.
 * capacity es el tamano maximo de buffer; out_size recibe el tamano real del archivo.
 * No expone el buffer compartido interno ni usa cd_read_txt().
 * Devuelve 0 en exito o un codigo de error negativo (<0). */
int cd_read_binary(const char *path, void *buffer, uint32_t capacity, uint32_t *out_size);