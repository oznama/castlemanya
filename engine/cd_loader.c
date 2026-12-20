#include <stdint.h>
#include <string.h>

#include <psxcd.h>
#include <psxgpu.h>

#include "cd_loader.h"

#define CD_SECTOR_SIZE 2048
#define CD_BUFFER_SIZE 163840
#define CD_MAX_FILE_SIZE (CD_BUFFER_SIZE - (CD_SECTOR_SIZE - 1))

/* Buffer estático compartido para evitar malloc durante la lectura desde CD. */
static uint32_t cd_raw_buffer[CD_BUFFER_SIZE / sizeof(uint32_t)];
static uint8_t cd_initialized;

int cd_ensure_init(void)
{
	if (!cd_initialized)
	{
		if (!CdInit())
			return 0;
		cd_initialized = 1;
	}
	return 1;
}

static int cd_read_file_to_buffer(const char *path, int *out_file_size)
{
	CdlFILE file;
	int sector_count;
	int read_result;

	if (!cd_ensure_init())
		return -2;

	if (!CdSearchFile(&file, path))
		return -3;

	if (file.size <= 0 || file.size > CD_MAX_FILE_SIZE)
		return -4;

	sector_count = (file.size + CD_SECTOR_SIZE - 1) / CD_SECTOR_SIZE;
	if (!CdControl(CdlSetloc, &file.pos, 0))
		return -5;

	if (!CdRead(sector_count, cd_raw_buffer, CdlModeSpeed))
		return -6;

	read_result = CdReadSync(0, 0);
	if (read_result < 0)
		return -7;

	if (out_file_size)
		*out_file_size = file.size;

	return 0;
}

static int cd_load_image_internal(
	const char *path,
	CD_TEXTURE *texture,
	int override_clut,
	uint16_t clut_x,
	uint16_t clut_y)
{
	TIM_IMAGE tim;
	RECT clut_rect;
	int read_status;

	if (!texture)
		return -1;

	read_status = cd_read_file_to_buffer(path, 0);
	if (read_status != 0)
		return read_status;

	/* GetTimInfo devuelve 0 cuando el TIM se interpreta correctamente. */
	if (GetTimInfo(cd_raw_buffer, &tim) != 0)
		return -8;

	LoadImage(tim.prect, tim.paddr);
	DrawSync(0);

	if (tim.mode & 0x8)
	{
		clut_rect = *tim.crect;
		if (override_clut)
		{
			clut_rect.x = clut_x;
			clut_rect.y = clut_y;
		}

		LoadImage(&clut_rect, tim.caddr);
		DrawSync(0);
	}

	texture->mode = tim.mode;
	texture->image_x = tim.prect->x;
	texture->image_y = tim.prect->y;
	texture->image_width =
		(uint16_t)(tim.prect->w * cd_texture_pixels_per_vram_word(texture));
	texture->image_height = tim.prect->h;
	texture->clut_x = (tim.mode & 0x8) ? tim.crect->x : 0;
	texture->clut_y = (tim.mode & 0x8) ? tim.crect->y : 0;

	return 0;
}

int cd_load_image(const char *path, CD_TEXTURE *texture)
{
	return cd_load_image_internal(path, texture, 0, 0, 0);
}

int cd_load_image_with_clut(
	const char *path,
	CD_TEXTURE *texture,
	uint16_t clut_x,
	uint16_t clut_y)
{
	int result = cd_load_image_internal(path, texture, 1, clut_x, clut_y);

	if (result == 0 && (texture->mode & 0x8))
	{
		texture->clut_x = clut_x;
		texture->clut_y = clut_y;
	}

	return result;
}

uint8_t cd_texture_pixels_per_vram_word(const CD_TEXTURE *texture)
{
	if (!texture)
		return 0;

	switch (texture->mode & 3)
	{
	case 0:
		return 4;
	case 1:
		return 2;
	case 2:
		return 1;
	default:
		return 0;
	}
}

int cd_texture_advance_x(CD_TEXTURE *texture, uint32_t pixels)
{
	uint8_t pixels_per_word = cd_texture_pixels_per_vram_word(texture);

	if (!pixels_per_word || pixels % pixels_per_word != 0)
		return -1;

	texture->image_x = (uint16_t)(texture->image_x + pixels / pixels_per_word);
	return 0;
}

char* cd_read_txt(const char* path)
{
	int file_size = 0;
	int read_status;
	char *text_buffer;

	read_status = cd_read_file_to_buffer(path, &file_size);
	if (read_status != 0)
		return 0;

	text_buffer = (char *)cd_raw_buffer;
	text_buffer[file_size] = '\0';

	return text_buffer;
}

int cd_read_binary(const char *path, void *buffer, uint32_t capacity, uint32_t *out_size)
{
	int file_size = 0;
	int read_status;

	if (!buffer)
		return -1;

	read_status = cd_read_file_to_buffer(path, &file_size);
	if (read_status != 0)
		return read_status;

	if ((uint32_t)file_size > capacity)
		return -4;

	memcpy(buffer, cd_raw_buffer, (size_t)file_size);

	if (out_size)
		*out_size = (uint32_t)file_size;

	return 0;
}