# Efecto KO estilo The King of Fighters en C

Para replicar el clásico efecto de KO de **The King of Fighters** (donde el tercer rival sale disparado en cámara lenta, describe una parábola amplia y rebota en el suelo amortiguando el golpe hasta quedarse quieto), necesitas simular **cinemática 2D básica con gravedad, coeficiente de restitución (rebote) y fricción en el suelo**.

Como es muy común que este tipo de efectos se implementen en plataformas retro o sin unidad de punto flotante rápida (como PS1), se presenta la implementación en **punto fijo (`int32_t`)**, tal como lo hacían los motores arcade de SNK (Neo Geo) para evitar el uso de `float`.

## Lógica del movimiento

1. **Impulso inicial**: Al recibir el golpe final, se asigna una velocidad horizontal (`vx`) hacia atrás y una velocidad vertical (`vy`) negativa (hacia arriba).
2. **Gravedad**: En cada fotograma (*frame*), se suma una constante de gravedad a `vy`.
3. **Colisión y rebote**: Cuando la posición `y` alcanza o supera el nivel del suelo (`GROUND_Y`), se invierte el signo de `vy` y se reduce su magnitud (por ejemplo, al 50% o 60%).
4. **Fricción y parada**: En cada rebote también se reduce `vx`. Cuando el rebote vertical es menor a un umbral mínimo, se detiene el movimiento y el personaje queda tendido.

## Implementación en C (Punto Fijo)

```c
#include <stdint.h>
#include <stdbool.h>

/* Escala de punto fijo: 1 píxel = 256 unidades (shift de 8 bits) */
#define FP_SHIFT 8
#define TO_FP(x) ((x) << FP_SHIFT)
#define FROM_FP(x) ((x) >> FP_SHIFT)

/* Constantes físicas ajustables al estilo KOF */
#define GROUND_Y        TO_FP(200)   /* Altura del suelo en pantalla */
#define GRAVITY         95           /* Aceleración hacia abajo por frame */
#define BOUNCE_DAMPING  140          /* Factor de rebote (140 / 256 ≈ 55%) */
#define FRICTION_DAMP   170          /* Fricción horizontal al tocar suelo (170 / 256 ≈ 66%) */
#define MIN_BOUNCE_VY   TO_FP(2)     /* Velocidad mínima para considerar otro rebote */

typedef struct {
    int32_t x, y;       /* Posición en punto fijo */
    int32_t vx, vy;     /* Velocidad en punto fijo */
    uint8_t bounces;    /* Contador de rebotes (útil para cambiar sprites/polvo) */
    bool is_knocked_out;
    bool is_resting;
} FighterKO;

/* Llamar una vez cuando el 3er rival recibe el golpe final */
void trigger_kof_ko(FighterKO *f, int16_t start_x, int16_t start_y, int8_t direction) {
    f->x = TO_FP(start_x);
    f->y = TO_FP(start_y);
    
    /* Impulso inicial: sale volando hacia atrás y arriba */
    f->vx = TO_FP(5) * direction;  /* direction: 1 (derecha) o -1 (izquierda) */
    f->vy = TO_FP(-8);             /* Negativo = hacia arriba en pantalla */
    
    f->bounces = 0;
    f->is_knocked_out = true;
    f->is_resting = false;
}

/* Llamar en cada frame dentro de tu bucle principal */
void update_kof_ko(FighterKO *f) {
    if (!f->is_knocked_out || f->is_resting) {
        return;
    }

    /* 1. Aplicar gravedad */
    f->vy += GRAVITY;

    /* 2. Actualizar posición */
    f->x += f->vx;
    f->y += f->vy;

    /* 3. Detectar impacto contra el suelo */
    if (f->y >= GROUND_Y) {
        f->y = GROUND_Y; /* Evitar que atraviese el piso */

        /* Comprobar si aún tiene fuerza para rebotar */
        if (f->vy > MIN_BOUNCE_VY) {
            /* Invertir velocidad vertical y amortiguar (rebote) */
            f->vy = -((f->vy * BOUNCE_DAMPING) >> FP_SHIFT);
            
            /* Reducir velocidad horizontal por el roce con el suelo */
            f->vx = (f->vx * FRICTION_DAMP) >> FP_SHIFT;
            
            f->bounces++;
            
            /* Aquí puedes disparar efecto de polvo o sonido de impacto */
        } else {
            /* El rebote es muy débil: queda quieto en el suelo */
            f->vy = 0;
            f->vx = 0;
            f->is_resting = true;
        }
    }
}

/* Ejemplo de cómo obtener coordenadas reales para dibujar el sprite */
void render_example(const FighterKO *f) {
    int16_t draw_x = (int16_t)FROM_FP(f->x);
    int16_t draw_y = (int16_t)FROM_FP(f->y);
    /* draw_sprite(sprite_ko, draw_x, draw_y); */
}
```

## Detalles clave para el toque auténtico de KOF

* **Efecto cámara lenta (*Slow-Mo*)**: En KOF, cuando cae el tercer rival, el juego entra en cámara lenta durante los primeros instantes. Puedes lograr esto llamando a `update_kof_ko()` **cada 2 o 3 frames** durante el primer vuelo (`bounces == 0`), y luego llamarlo en cada frame normal una vez que toca el suelo por primera vez.
* **Cambio de sprites por fase**:
  * Mientras `vy < 0`: Sprite del personaje arqueado subiendo.
  * Mientras `vy > 0` y `bounces == 0`: Sprite cayendo de espaldas.
  * Cuando `bounces >= 1`: Sprite horizontal rebotando ligeramente en el piso.
  * Cuando `is_resting == true`: Sprite final tendido boca arriba o boca abajo.
