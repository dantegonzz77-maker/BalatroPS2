# Balatro PS2 (port del port de Nintendo DS)

Corre el juego **real** del port de DS (Lua, sin tocar ni una línea) en una PlayStation 2, con una
capa de compatibilidad propia escrita en C: reemplaza lo que en la DS hacía MicroLua
(pantallas, imágenes, botones, sonido) usando gsKit, libpad y audsrv.

## Estado (sin maquillar)

| Parte | Estado |
|---|---|
| Juego (menús, manos, puntuación, tienda, jefes, guardado...) | Son los scripts originales de la DS. En PC corren completos a través de mi capa: menús, selección, jugar mano, animación de puntaje, 5 corridas de 4000 frames aleatorios sin errores |
| Capa C portable (`bind.c`, `pak.c`, `snd.c`, `runner.c`) + empaquetador + ISO | **Probado en PC** (renderer por software + Lua 5.4) |
| Renderer de PS2 (`gfx_gskit.c`), arranque (`main_ps2.c`), mando, audio, USB | **Escrito pero NO probado**: acá no hay toolchain de PS2 ni internet. Es lo primero que puede fallar |
| Compilar `BALATRO.ELF` y la ISO final | **No hecho acá**. Lo hace GitHub Actions o tu PC (abajo) |
| Pantalla táctil de la DS | No soportada (el juego se maneja con botones) |
| Rediseño a una sola pantalla | No: las 2 pantallas se apilan en la tele (ver `docs/PENDIENTES.md`) |

## Compilar sin PC (GitHub Actions)

1. Creá un repositorio **privado** en tu cuenta (los recursos del juego no se deben publicar).
2. Subí el contenido de este zip a la raíz del repo (incluida la carpeta `.github`).
3. Subí la carpeta del port de DS (la que tiene `index.lua`, `src/`, `sprites/`, `soundbanks/`) como **`ds_project/`**.
4. Pestaña **Actions** > **Build Balatro PS2** > **Run workflow**.
5. Al terminar, en la corrida bajá el artefacto **balatro-ps2**: trae `CD/SLUS_000.00.Balatro_PS2.iso` y `APPS/BALATRO/` (ELF + PAK).
6. Si falla, abrí el paso en rojo, copiá el error y pasámelo: lo más probable es un ajuste de nombres en ps2sdk.

## Compilar en tu PC

```
sh tools/build_all.sh /ruta/Balatro-DS-Port-main      # Linux/WSL/Mac con Docker
```
Hace: `BALATRO.PAK` -> Lua 5.1.5 -> `BALATRO.ELF` (imagen `ps2dev/ps2dev`) -> ISO.

## Instalar con OPL

**ISO (recomendado):** copiá `SLUS_000.00.Balatro_PS2.iso` a la carpeta `CD/` de tu USB/HDD de OPL. Los guardados van a la memory card 1 (`mc0:/BALATRO/`).

**ELF:** copiá la carpeta `APPS/BALATRO/` (con `BALATRO.ELF` y `BALATRO.PAK` juntos) a tu USB y abrila con uLaunchELF/OPL Apps. Guarda al lado del ELF.

## Controles

| DualShock 2 | Juego |
|---|---|
| D-pad / stick izquierdo | Flechas |
| X (cruz) | A (confirmar / jugar mano) |
| Círculo | B |
| Triángulo | X |
| Cuadrado | Y (descartar) |
| L1 / R1 | L / R |
| START / SELECT | START / SELECT |
| L2 + R2 | Cambia la disposición de pantallas (apiladas ajustadas / 1:1 / lado a lado) |

## Si algo falla

- **Pantalla negra / congelada:** en `ps2/gfx_gskit.c`, `be_frame_end()`, invertí el orden de `gsKit_queue_exec` y `gsKit_sync_flip` (hay un comentario).
- **No compila `ps2_all_drivers.h` / `-lps2_drivers`:** `make NO_PS2_DRIVERS=1` (sin USB ni audio) y avisame.
- **"BALATRO.PAK not found":** tiene que estar junto al ELF, en `mass:/BALATRO/` o `mc0:/BALATRO/`.
- **Sin música:** el audio usa audsrv; sin él el juego corre mudo.

## Estructura

- `ps2/` código C (portable + PS2) · `lua/ps2_prelude.lua` API de MicroLua en Lua
- `tools/` empaquetador, ISO, Lua · `host/` + `tests/` pruebas en PC · `docs/` análisis, memoria, pendientes
- Del proyecto original **no se copia nada**: se lee desde tu carpeta y queda dentro de `BALATRO.PAK`.
