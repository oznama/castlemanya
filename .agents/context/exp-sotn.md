# Sistema de experiencia en Castlevania: Symphony of the Night

En **Castlevania: Symphony of the Night**, la experiencia que recibes al derrotar a un enemigo **no es un valor fijo, sino que escala dinámicamente según la diferencia de nivel entre Alucard y el monstruo**.

## Cómo se calcula la experiencia ganada

Cada enemigo tiene asignado un **Nivel** y una **Experiencia Base** en su ficha del bestiario. Al derrotarlo, se aplica una de estas tres reglas:

* **Mismo nivel (`Alucard = Enemigo`).** Recibes exactamente el 100 % de los puntos de experiencia base indicados en el bestiario.
* **Enemigo de mayor nivel (`Alucard < Enemigo`).** La experiencia base se multiplica por **1.25 por cada nivel de diferencia** ($\text{EXP Base} \times 1.25^{\text{Diferencia}}$). Este bono tiene un tope máximo de **5 niveles de diferencia**, lo que equivale aproximadamente al triple de la experiencia base ($\times 3.05$).
* **Enemigo de menor nivel (`Alucard > Enemigo`).** La experiencia base se reduce multiplicándola por **0.66** (una penalización de aproximadamente un tercio) **por cada nivel de diferencia** ($\text{EXP Base} \times 0.66^{\text{Diferencia}}$), sin límite de niveles.

## Consecuencias prácticas en el juego

* **Experiencia mínima garantizada.** Si el nivel de Alucard supera por mucho al del enemigo, la penalización reduce la ganancia hasta un mínimo fijo de **1 punto de experiencia** por muerte.
* **Límite de farmeo.** A partir de aproximadamente el **nivel 70**, casi todos los enemigos del castillo quedan muy por debajo del nivel de Alucard y otorgan únicamente **1 EXP**.
* **Familiares.** Los familiares activos en pantalla también reciben experiencia al derrotar enemigos, pero utilizan su propia fórmula de escalado independiente a la de Alucard.
