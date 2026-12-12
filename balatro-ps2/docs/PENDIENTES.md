# Pendientes y riesgos

1. **Compilar y probar en consola** (lo primero): nombres exactos de ps2sdk (`ps2_all_drivers.h`, `init_*_driver`, libs del Makefile), orden `queue_exec/sync_flip`, `gsKit_vram_clear`.
2. Medir fps reales; si Lua con dobles por software va lento, evaluar `LUA_NUMBER float` (cambia precisión de puntajes enormes).
3. Audio por `audsrv` (mono 22,05 kHz): sin probar. Calidad = la de la DS (11,7 kHz).
4. Pantalla táctil: no soportada. Idea: stick derecho como puntero.
5. Rediseño real a una sola pantalla (HUD arriba, mano abajo a 640x448): hoy se apilan las 2 pantallas escaladas 7/6.
6. Guardado en memory card con carpeta propia ya previsto (`mc0:/BALATRO/` en modo ISO); falta probar escritura.
7. El host de pruebas usa Lua 5.4 (solo hay `.so`): puede mostrar números como "12.0"; en la consola va Lua 5.1.5 como la DS.
8. La ISO final solo existe después de compilar el ELF (`make iso` / Actions).
