# Leverless Arcade Controller — ESP32-S3

[Português](README.md) · [English](README.en.md) · **Español**

Este es un resumen corto en español (latinoamericano). La documentación completa está en portugués de Brasil; issues y pull requests en español son bienvenidos.

> **Estado (diciembre de 2026): sin pruebas en hardware.**
> El firmware compila y su lógica tiene pruebas en la PC (con sanitizers y cobertura en el CI), pero **nadie armó la placa todavía**. XInput, Switch, teclado, OLED, Wi-Fi, la grabación desde el navegador y la latencia no se probaron en hardware real, y el case no se imprimió. Ver la [matriz de compatibilidad](docs/compatibilidade.md) (en portugués).
>
> La documentación describe el firmware de `main` (2.1.0 más cambios todavía no publicados). El grabador web puede servir aún una versión anterior (protocolo 3); con ella, el configurador abre solo en lectura (estado y prueba de botones) y pide actualizar.

**[Sitio del proyecto](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/)** · **[Modelo 3D](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · **[Grabar el firmware desde el navegador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** · **[Configurar (WebHID)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)**

## Qué es

Un control abierto para juegos de pelea basado en una placa de desarrollo **ESP32-S3**, que tiene USB nativo. Firmware, PCB y case impreso en 3D se generan por código. Dos versiones con la misma placa y el mismo firmware:

| | Leverless (por defecto) | Arcade stick |
|---|---|---|
| Direcciones | 4 botones | Palanca Sanwa JLF-TP-8YT |
| Botones de acción | 8, layout Hitbox | 8 de 30 mm, layout Vewlix |
| Case | `gerar_case.py` | `gerar_case.py --alavanca` |

## Funciones principales

- **Modos USB** (mantener un botón al conectar, convención del GP2040-CE): HID/DirectInput (`B3`, por defecto), XInput (`B2`), Nintendo Switch (`B1`, como un HORIPAD) y teclado (`R2`). Modos para minis retro (Astro City Mini, NEOGEO Mini y otros) desde el configurador. Polling de 1000 Hz.
- **SOCD:** Neutro (por defecto), Arriba prioritario, Último gana, Primero gana y Bypass. Cada torneo permite modos distintos: ver la [tabla por evento](docs/torneio.md).
- **4 perfiles** con nombre, SOCD, modo de direcciones, remapeo 1:1, modo de 4 direcciones y juego objetivo, con un validador de reglas de torneo que solo avisa.
- **Bloqueo de torneo** por atajo o por un interruptor físico opcional.
- **Configuración** por cable (WebHID, Chrome/Edge, en portugués o inglés), por la página Wi-Fi del propio control (sin app) o por el menú del OLED opcional. El firmware nunca se actualiza por Wi-Fi.
- **Sin turbo ni macros**, a propósito.
- Overlay de entradas para OBS y una página de entrenamiento de ejecución, en el navegador.

## Armar, grabar, configurar

1. **Piezas:** [docs/bom.md](docs/bom.md). Una placa YD-ESP32-S3 (8 MB de flash o más) sobre una placa de expansión con borneras: sin soldar.
2. **Case:** `cd case && ../.venv-cad/bin/python gerar_case.py` (CadQuery). Imprimir primero la pieza de prueba `teste_encaixe`.
3. **Cableado:** un cable por botón a su bornera, tierra en 2–3 ramas. Mapa de pines: [docs/pinout.md](docs/pinout.md).
4. **Grabar:** abrir el [grabador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/) en Chrome o Edge, conectar el puerto `UART`/`COM` de la placa y hacer clic en *Conectar*. Después, pasar el cable al puerto `USB`.
5. **Manual de uso** (en portugués): [docs/uso.md](docs/uso.md).

## Limitaciones

- Nada fue probado en hardware.
- **PS4/PS5** no son compatibles directamente (sin chip de autenticación licenciado, a propósito). Se puede usar un convertidor externo; no se probó ninguno.
- **Vender unidades armadas** requiere la certificación de radio del producto (Anatel en Brasil, FCC, CE), aunque el módulo esté certificado. No es asesoría legal.

## Licencia

Código bajo **MIT**, hardware y case bajo **CERN-OHL-P-2.0**, documentación e imágenes bajo **CC BY 4.0**. El firmware compilado incluye Arduino-ESP32 (LGPL-2.1-or-later) y ESP-IDF (Apache-2.0): ver [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Detalles en el [README](README.md#licença) y en [REUSE.toml](REUSE.toml).
