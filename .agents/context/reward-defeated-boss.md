# Efecto Visual y Sonoro de Drop de Jefe en *Castlevania: Symphony of the Night*

Cuando derrotas a un jefe (o aparece una reliquia/recompensa principal de sala de jefe) en *Castlevania: Symphony of the Night*, el ítem no cae con gravedad como un drop común, sino que ejecuta una **secuencia audiovisual compuesta por un haz de luz vertical, partículas brillantes, un destello de aparición y un efecto de sonido celestial**.

---

## 1. Descenso y Haz de Luz (Pilar Celestial)

* **Columna de luz translúcida:** Desde la parte superior de la pantalla desciende un rayo o pilar vertical de luz blanca/celeste con mezcla aditiva (*additive blending*, modo semi-transparente `1` en el GPU de PS1) que ilumina el punto exacto donde aparecerá el ítem.
* **Núcleo luminoso (Orbe):** En el centro del haz baja una esfera brillante o destello concentrado que transporta el objeto hasta quedar flotando a una altura fija sobre el suelo.
* **Anillos de expansión / Ondas:** Al detenerse el descenso, se expanden ondas circulares o destellos en cruz desde el centro del ítem para marcar que ya es interactuable.

## 2. Efectos Continuos sobre el Ítem (Estado *Idle*)

Mientras el ítem permanece en el aire esperando a ser recogido, mantiene varios elementos activos en pantalla:

* **Aura o halo pulsante:** Un brillo circular suave detrás del sprite del ítem que oscila en escala y opacidad (controlado mediante el color de los vértices en polígonos `POLY_FT4` o `POLY_G4`).
* **Partículas ascendentes (Chispas):** Pequeños puntos o estrellas de luz (*sparkles*) que nacen alrededor del objeto, flotan lentamente hacia arriba con un ligero vaivén horizontal y se desvanecen.
* **Flotación (*Levitation*):** El sprite del ítem realiza un movimiento sinusoidal vertical suave (`sin(timer)`) en lugar de caer con gravedad y rebotar como los drops de enemigos normales.

## 3. Efecto al Recogerlo

* **Estallido radial:** Al hacer contacto con Alucard, el halo y el pilar se disipan con un destello rápido y un anillo de luz que se expande y desaparece, acompañado del sonido característico de obtención.

---

## 4. Efecto de Sonido (SPU de PS1)

El audio acompaña la secuencia visual en tres momentos clave utilizando síntesis FM/ADPCM en el chip **SPU** de la PlayStation:

1. **Aparición y Descenso (Zumbido / Destello Celestial):** Se dispara un sonido brillante con reverberación (*reverb*) activada en el canal SPU (`SPU_REV_ON`), compuesto por un acorde agudo o barrido ascendente de tono (*pitch sweep*) y decaimiento largo (*release* alto en la envolvente ADSR) que simula el eco de una sala amplia.
2. **Bucle Ambiental (Opcional / Sutil):** Mientras la reliquia o esfera flota, se mantiene un ligero brillo cristalino periódico sincronizado con el pulso del halo.
3. **Al Recogerlo (Campanilla / Fanfarria corta):** Al tocar el ítem se reproduce el sonido clásico de campana cristalina (dos notas rápidas en quinta o cuarta justa con modulación de tono aguda y *release* prolongado) o la fanfarria breve si se trata de una reliquia nueva.

---

## 5. Código de Ejemplo en C (PSn00bSDK)

El siguiente ejemplo muestra cómo renderizar el **pilar de luz aditivo** (`POLY_G4` sin textura, difuminado hacia negro), el **halo pulsante**, las **partículas ascendentes** y disparar el **efecto de sonido con reverberación** en la SPU de PS1:

```c
#include <stdint.h>
#include <psxgpu.h>
#include <psxspu.h>
#include <inline_c.h>

#define MAX_SPARKLES 12
#define SPU_VOICE_DROP 0

typedef struct {
    int x, y;       // Posición en punto fijo (16.16)
    int vy;         // Velocidad vertical
    int life;       // Vida restante en frames
    int max_life;
} Sparkle;

typedef struct {
    int x, y;           // Posición central del ítem (pantalla)
    int target_y;       // Altura final donde queda flotando
    int timer;          // Contador de frames
    int state;          // 0 = descendiendo, 1 = flotando (idle), 2 = recogido
    Sparkle sparkles[MAX_SPARKLES];
} BossDropEffect;

// Tabla rápida de seno (0..63 -> -128..127) para evitar floats en PS1
static const int8_t sin_lut[64] = {
    0, 12, 25, 37, 49, 60, 71, 81, 90, 99, 106, 113, 118, 122, 125, 127,
    127, 127, 125, 122, 118, 113, 106, 99, 90, 81, 71, 60, 49, 37, 25, 12,
    0, -12, -25, -37, -49, -60, -71, -81, -90, -99, -106, -113, -118, -122, -125, -127,
    -127, -127, -125, -122, -118, -113, -106, -99, -90, -81, -71, -60, -49, -37, -25, -12
};

// Dispara el sonido celestial de aparición en la SPU
void play_boss_drop_sfx(uint32_t spu_sample_addr) {
    // Configurar voz SPU con tono agudo y envolvente de decaimiento largo
    SpuSetVoiceVolume(SPU_VOICE_DROP, 0x3800, 0x3800);
    SpuSetVoicePitch(SPU_VOICE_DROP, 0x1800); // Tono brillante (1.5x de 44100 Hz)
    SpuSetVoiceStartAddr(SPU_VOICE_DROP, spu_sample_addr);
    
    // Envolvente ADSR: Ataque suave, Sostenido máximo, Release largo para eco
    SpuSetVoiceADSRAttr(
        SPU_VOICE_DROP,
        0x08,           // Attack Rate
        0x04,           // Decay Rate
        0x0F,           // Sustain Level
        0x02,           // Release Rate (largo)
        SPU_VOICE_LINEARIncN,
        SPU_VOICE_EXPDec
    );

    // Activar reverberación en esta voz (efecto catedral de SotN)
    SpuSetReverbVoice(SPU_ON, 1 << SPU_VOICE_DROP);
    SpuSetKey(SPU_ON, 1 << SPU_VOICE_DROP);
}

// Inicializa el efecto en la posición donde murió el jefe
void init_boss_drop(BossDropEffect *fx, int x, int ground_y, uint32_t spu_addr) {
    fx->x = x;
    fx->y = 0;                  // Comienza desde arriba de la pantalla
    fx->target_y = ground_y - 24;
    fx->timer = 0;
    fx->state = 0;

    for (int i = 0; i < MAX_SPARKLES; i++) {
        fx->sparkles[i].life = 0;
    }

    play_boss_drop_sfx(spu_addr);
}

// Actualiza la lógica del descenso, flotación y partículas
void update_boss_drop(BossDropEffect *fx) {
    fx->timer++;

    // Estado 0: Descenso vertical hacia target_y
    if (fx->state == 0) {
        fx->y += 4;
        if (fx->y >= fx->target_y) {
            fx->y = fx->target_y;
            fx->state = 1;
        }
    }

    // Generar nuevas chispas ascendentes alrededor del ítem
    if ((fx->timer % 4) == 0) {
        for (int i = 0; i < MAX_SPARKLES; i++) {
            if (fx->sparkles[i].life <= 0) {
                int offset_x = ((fx->timer * 17 + i * 31) % 25) - 12;
                fx->sparkles[i].x = (fx->x + offset_x) << 16;
                fx->sparkles[i].y = (fx->y + 8) << 16;
                fx->sparkles[i].vy = -0x0000C000; // -0.75 px/frame hacia arriba
                fx->sparkles[i].max_life = 36;
                fx->sparkles[i].life = 36;
                break;
            }
        }
    }

    // Actualizar partículas activas
    for (int i = 0; i < MAX_SPARKLES; i++) {
        if (fx->sparkles[i].life > 0) {
            fx->sparkles[i].y += fx->sparkles[i].vy;
            // Ligero vaivén horizontal sinusoidal
            int wave = sin_lut[(fx->timer + i * 8) & 63] >> 5;
            fx->sparkles[i].x += (wave << 14);
            fx->sparkles[i].life--;
        }
    }
}

// Dibuja el haz de luz, halo y partículas usando mezcla aditiva (Back + Fore)
void draw_boss_drop(BossDropEffect *fx, uint32_t *ot, uint8_t **pribuff) {
    // 1. Configurar TPage en modo semi-transparencia 1 (Aditivo: Back + Fore)
    DR_TPAGE *tpage = (DR_TPAGE *)(*pribuff);
    setDrawTPage(tpage, 0, 1, getTPage(0, 1, 0, 0));
    addPrim(ot, tpage);
    *pribuff += sizeof(DR_TPAGE);

    // 2. Pilar vertical de luz (POLY_G4 con degradado hacia negro en los bordes)
    // En modo aditivo, RGB(0,0,0) es 100% transparente
    int beam_half_w = 18 + (sin_lut[fx->timer & 63] >> 5); // Pulso suave de ancho
    int intensity = (fx->state == 0) ? 140 : (90 + (sin_lut[(fx->timer * 2) & 63] >> 2));

    POLY_G4 *beam = (POLY_G4 *)(*pribuff);
    setPolyG4(beam);
    setSemiTrans(beam, 1);

    // Vértices: bordes izquierdo/derecho en negro (0,0,0), centro iluminado
    setXY4(beam,
        fx->x - beam_half_w, 0,
        fx->x,               0,
        fx->x - beam_half_w, fx->y + 12,
        fx->x,               fx->y + 12
    );
    setRGB0(beam, 0, 0, 0);
    setRGB1(beam, intensity >> 1, intensity, intensity); // Tono celeste/blanco
    setRGB2(beam, 0, 0, 0);
    setRGB3(beam, intensity >> 1, intensity, intensity);
    addPrim(ot, beam);
    *pribuff += sizeof(POLY_G4);

    // Mitad derecha del pilar de luz
    POLY_G4 *beam_r = (POLY_G4 *)(*pribuff);
    setPolyG4(beam_r);
    setSemiTrans(beam_r, 1);
    setXY4(beam_r,
        fx->x,               0,
        fx->x + beam_half_w, 0,
        fx->x,               fx->y + 12,
        fx->x + beam_half_w, fx->y + 12
    );
    setRGB0(beam_r, intensity >> 1, intensity, intensity);
    setRGB1(beam_r, 0, 0, 0);
    setRGB2(beam_r, intensity >> 1, intensity, intensity);
    setRGB3(beam_r, 0, 0, 0);
    addPrim(ot, beam_r);
    *pribuff += sizeof(POLY_G4);

    // 3. Partículas ascendentes (Chispas brillantes)
    for (int i = 0; i < MAX_SPARKLES; i++) {
        if (fx->sparkles[i].life > 0) {
            int sx = fx->sparkles[i].x >> 16;
            int sy = fx->sparkles[i].y >> 16;
            uint8_t alpha = (fx->sparkles[i].life * 220) / fx->sparkles[i].max_life;

            TILE *spark = (TILE *)(*pribuff);
            setTile(spark);
            setSemiTrans(spark, 1);
            setXY0(spark, sx, sy);
            setWH(spark, 2, 2);
            setRGB0(spark, alpha, alpha, 255); // Destello blanco-azulado
            addPrim(ot, spark);
            *pribuff += sizeof(TILE);
        }
    }

    // 4. Calcular desplazamiento vertical del sprite del ítem (flotación sinusoidal)
    int bob_offset = (fx->state == 1) ? (sin_lut[(fx->timer * 2) & 63] >> 5) : 0;
    int item_draw_y = fx->y + bob_offset;

    // Aquí dibujarías el SPRT o POLY_FT4 del ítem en (fx->x, item_draw_y)
    (void)item_draw_y;
}
```

### Notas de Implementación
