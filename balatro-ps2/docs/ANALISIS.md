# Análisis del proyecto (Etapa 1)

**Qué es:** Balatro-DS-Port: juego completo en **Lua 5.1 para MicroLua DS 4.7.2** (µLibrary), ~7.900 líneas en
`src/*.lua` + `index.lua`, 524 sprites PNG (RGBA), un soundbank Maxmod (5 capas de música en 8 bits), tests con
mock de la API (`tests/`). Guarda partidas con `io.open` + tabla serializada (`save.dat`).

**API de plataforma que usa (todo lo demás es Lua puro):**
`screen.blit/print/drawFillRect/drawRect/drawLine/setAlpha/drawTextBox`, `Image.load/destroy/setTint/scale/mirrorV`,
`Color.new/new256`, `Controls.read` + `Keys.*`, `Stylus` (solo lectura), `Sound.loadBank/loadSFX/startSFX/setSFXVolume/setSFXPitch/...`,
`Timer`, `System.CurrentVramFree/CurrentPalFree`, `startDrawing/stopDrawing/render`, `io.open`, `os.time`. Dos pantallas de 256x192.

**Decisión:** no reescribir 7.900 líneas a C (meses de trabajo y sin forma de probarlas acá). Se embebe **Lua 5.1.5** (la
misma versión de la DS, números idénticos) y se implementa esa API en C sobre gsKit. Así se conservan **todas** las
funciones del juego (comodines, tarot, planetas, sobres, vouchers, jefes, desbloqueables, guardado), porque son el código original.

**Reutilizado sin cambios:** todo `src/` e `index.lua`. **Reescrito:** la capa de plataforma (`ps2/`, `lua/ps2_prelude.lua`).
**Adaptado:** música (Maxmod -> mezclador por software, 5 capas sincronizadas), fuente (6x11 generada), 2 pantallas -> 1 imagen.

| Etapa | Estado |
|---|---|
| 1 Análisis | hecha |
| 2 Entorno de compilación | escrito (Makefile, Docker, Actions); sin probar acá |
| 3 Estructura ELF | escrita (`main_ps2.c`); sin compilar |
| 4 Gráficos/controles | capa probada en PC; gsKit/libpad sin probar en consola |
| 5-6 Mecánicas y sistemas | = juego original, verificado en PC |
| 7 Optimización | presupuesto en `docs/MEMORIA.md` |
| 8-9 Prueba y versión final OPL | pendiente de compilar/probar en hardware |
