#include <sys/types.h>
#include <assert.h>

#include "graphic.h"

#define OT_LEN			256
#define PACKET_LEN		32768

typedef struct {
	DISPENV	disp;
	DRAWENV	draw;
	u_long 	ot[OT_LEN];
	char 	p[PACKET_LEN];
} DB;

DB db[2];
uint8_t db_active;
char *db_nextpri;

void valida_sprite_size(uint32_t w, uint32_t h, uint8_t u, uint8_t v);

void graphic_init() {

	ResetGraph( 0 );
	FntLoad(960, 0);

	SetDefDispEnv( &db[0].disp, 0, 0, SCREEN_XRES, SCREEN_YRES );
	SetDefDrawEnv( &db[0].draw, SCREEN_XRES, 0, SCREEN_XRES, SCREEN_YRES );

	// db[0].disp.isinter = 1; // Esto veo que lo aplica el imbecil, pero no le veo cambio

	setRGB0( &db[0].draw, 0, 0, 0 );
	db[0].draw.isbg = 1;
	db[0].draw.dtd = 1;

	SetDefDispEnv( &db[1].disp, SCREEN_XRES, 0, SCREEN_XRES, SCREEN_YRES );
	SetDefDrawEnv( &db[1].draw, 0, 0, SCREEN_XRES, SCREEN_YRES );
	setRGB0( &db[1].draw, 0, 0, 0 );
	db[1].draw.isbg = 1;
	db[1].draw.dtd = 1;

	PutDrawEnv( &db[0].draw );

	ClearOTagR( db[0].ot, OT_LEN );
	ClearOTagR( db[1].ot, OT_LEN );

	db_active = 0;
	db_nextpri = db[0].p;

}

void graphic_display(void)
{
    uint8_t submitted = db_active;
    uint8_t next = submitted ^ 1u;

    DrawSync(0);
    VSync(0);

    /* El entorno de dibujo y el de pantalla deben apuntar
       a la misma mitad de VRAM. */
    PutDrawEnv(&db[submitted].draw);
    PutDispEnv(&db[next].disp);
    SetDispMask(1);

    DrawOTag(db[submitted].ot + (OT_LEN - 1));

    db_active = next;
    db_nextpri = db[db_active].p;
    ClearOTagR(db[db_active].ot, OT_LEN);
}

static void *new_primitive(int z, size_t size) {
	DB *buffer = &(db[db_active]);
	char *primitive = db_nextpri;
	addPrim(&(buffer->ot[z]), primitive);
	db_nextpri += size;
	assert(db_nextpri <= &(buffer->p[PACKET_LEN]));
	return (void *) primitive;
}

void render_rect(int x, int y, int w, int h, int r, int g, int b) {
    render_rect_z(x, y, w, h, r, g, b, 1);
}

void render_rect_z(int x, int y, int w, int h, int r, int g, int b, uint32_t z){
    TILE *tile = (TILE *)new_primitive(z, sizeof(TILE));
    setTile(tile);
    setXY0(tile, x, y);
    setWH(tile, w, h);
    setRGB0(tile, r, g, b);
}

void render_rect_additive_z(int x, int y, int w, int h, int r, int g, int b, uint32_t z)
{
    TILE *tile = (TILE *)new_primitive(z, sizeof(TILE));
    setTile(tile);
    setSemiTrans(tile, 1);
    setXY0(tile, x, y);
    setWH(tile, w, h);
    setRGB0(tile, r, g, b);

    DR_TPAGE *tpage = (DR_TPAGE *)new_primitive(z, sizeof(DR_TPAGE));
    setDrawTPage(tpage, 0, 1, getTPage(0, 0, 0, 0));
}

void graphic_fade_overlay(uint8_t level)
{
    if (level == 0)
        return;

    if (level >= GRAPHIC_FADE_BLACK)
    {
        TILE *tile = (TILE *)new_primitive(0, sizeof(TILE));
        setTile(tile);
        setXY0(tile, 0, 0);
        setWH(tile, SCREEN_XRES, SCREEN_YRES);
        setRGB0(tile, 0, 0, 0);
        return;
    }

    /* Cada capa semitransparente negra reduce a la mitad la luz restante. */
    for (uint8_t layer = 0; layer < level; layer++)
    {
        TILE *tile = (TILE *)new_primitive(0, sizeof(TILE));
        setTile(tile);
        setSemiTrans(tile, 1);
        setXY0(tile, 0, 0);
        setWH(tile, SCREEN_XRES, SCREEN_YRES);
        setRGB0(tile, 0, 0, 0);
    }

    /* Selecciona el modo de mezcla promedio para las capas semitransparentes. */
    DR_TPAGE *tpage = (DR_TPAGE *)new_primitive(0, sizeof(DR_TPAGE));
    setDrawTPage(tpage, 0, 0, getTPage(0, 0, 0, 0));
}

uint8_t graphic_fade_in_level(uint16_t frame, uint16_t duration)
{
    if (duration == 0 || frame >= duration)
        return 0;

    return (uint8_t)(
        ((uint32_t)(duration - 1 - frame) * GRAPHIC_FADE_BLACK + duration - 1) /
        duration);
}

uint8_t graphic_fade_out_level(uint16_t frame, uint16_t duration)
{
    if (duration == 0)
        return GRAPHIC_FADE_BLACK;
    if (frame >= duration)
        return GRAPHIC_FADE_BLACK;

    return (uint8_t)(
        ((uint32_t)frame * GRAPHIC_FADE_BLACK + duration - 1) /
        duration);
}

void render_text(int x, int y, uint8_t z, const char *text) {
	DB *buffer = &(db[db_active]);
	db_nextpri = (char *) FntSort(&(buffer->ot[z]), db_nextpri, x, y, text);
	assert(db_nextpri <= &(buffer->p[PACKET_LEN]));
}

void render_text_wave(int x, int y, uint8_t z, const char *text, uint8_t phase) {
    static const int8_t wave[16] = {
         0,  1,  1,  2,  2,  1,  1,  0,
         0, -1, -1, -2, -2, -1, -1,  0
    };
    char glyph[2] = { '\0', '\0' };

    for (int i = 0; text[i] != '\0'; i++) {
        if (text[i] == ' ')
            continue;

        glyph[0] = text[i];
        render_text(x + i * 8, y + wave[(phase + i * 2) & 15], z, glyph);
    }
}

void render_sprt(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b) {
	render_sprt_z(tim, x, y, w, h, u, v, r, g, b, 0);
}

void render_sprt_z(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b, uint32_t z)
{
    // valida_sprite_size(w, h, u, v);

	SPRT *sprt = (SPRT *)new_primitive(z, sizeof(SPRT));
	setSprt(sprt);
	setXY0(sprt, x, y); // Coordenadas en pantalla
	setRGB0(sprt, r, g, b); // Colores RGB
	setUV0(sprt, u, v); // Posicion en el sprite
	setWH(sprt, w, h); // Ancho y alto tomado del sprite (porcion de la imagen)

	if ( tim.mode & 0x8 ) {
		setClut(sprt, tim.clut_x, tim.clut_y);
	}

	DR_TPAGE *tpri = (DR_TPAGE*)new_primitive(z, sizeof(DR_TPAGE));
	setDrawTPage(tpri, 0, 0, getTPage(tim.mode & 3, 0, tim.image_x, tim.image_y));
}

void render_poly_ft4(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h,
                     uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b,
                     uint8_t rotateu, uint8_t rotatev)
{
    render_poly_ft4_z(tim, x, y, w, h, u, v,
                      r, g, b, rotateu, rotatev, 0);
}

void render_poly_ft4_z(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h,
                       uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b,
                       uint8_t rotateu, uint8_t rotatev, uint32_t z)
{
    POLY_FT4 *quad = (POLY_FT4 *)new_primitive(z, sizeof(POLY_FT4));

    setPolyFT4(quad);
    setXYWH(quad, x, y, w, h);
    setRGB0(quad, r, g, b);

    if (tim.mode & 0x8)
        setClut(quad, tim.clut_x, tim.clut_y);

    quad->tpage = getTPage(tim.mode & 3, 0, tim.image_x, tim.image_y);

    uint16_t u_end = (uint16_t)((uint16_t)u + w - 1u);
    uint16_t v_end = (uint16_t)((uint16_t)v + h - 1u);

    setUV4(quad,
           rotateu ? (uint8_t)u_end : u, rotatev ? (uint8_t)v_end : v,
           rotateu ? u : (uint8_t)u_end, rotatev ? (uint8_t)v_end : v,
           rotateu ? (uint8_t)u_end : u, rotatev ? v : (uint8_t)v_end,
           rotateu ? u : (uint8_t)u_end, rotatev ? v : (uint8_t)v_end);
}

void valida_sprite_size(uint32_t w, uint32_t h, uint8_t u, uint8_t v) {
	const unsigned int max_size_allowed = 256;

	// Validaciones para garantizar que el sprite no sea mayor de 256x256
	assert(w > 0 && w <= max_size_allowed);
	assert(h > 0 && h <= max_size_allowed);
	assert(u + w <= max_size_allowed);
	assert(v + h <= max_size_allowed);
}