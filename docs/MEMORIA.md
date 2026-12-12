# Presupuesto de memoria

Medido en PC con el `BALATRO.PAK` real (`tools/pack_assets.py`) y `host/memprobe.lua` (Lua 5.4; en 5.1 es del mismo orden):

| Recurso | Tamaño |
|---|---|
| BALATRO.PAK completo | 2,6 MB (scripts 454 KB, música 1,28 MB, imágenes en paleta 864 KB) |
| Heap de Lua durante el juego | 1,0 - 1,4 MB (pico en 5 corridas aleatorias) |
| Imágenes vivas a la vez | pico 70 (tope del juego 40 + atlas/fuente/menús) |
| Copias de texturas en RAM (RGBA, potencia de 2) | 70 más grandes = 3,6 MB; **las 525 juntas = 5,3 MB** (techo teórico) |
| Código + Lua + pila + colas gsKit | ~2 MB (estimado, sin medir en consola) |

**RAM EE estimada: ~10 - 12 MB de 32 MB.** El PAK completo se carga en RAM una vez (sin accesos a disco durante el juego).

**VRAM (4 MB):** framebuffer 16 bits doble = 1,15 MB; quedan ~2,9 MB para texturas. Si se llena, `gfx_gskit.c` vacía la cola, limpia
VRAM y vuelve a subir las texturas que se usen (vienen de la RAM). Más lento si "revuelve", nunca corrupto.

**Optimizaciones hechas:** imágenes guardadas en paleta de 8 bits (-75 %), un solo archivo, sin E/S durante el juego,
mezclador de audio solo con enteros (la EE no tiene FPU de doble precisión), subida a VRAM bajo demanda, recorte en C
(no se usa scissor de la GS). **Sin medir en consola:** velocidad real de Lua 5.1 con dobles por software en la EE.
