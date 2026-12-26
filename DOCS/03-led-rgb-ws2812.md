# Punto 3 — LED RGB (WS2812) con `led_strip` (RMT)

> Proyecto: ESP32-S3 (ESP-IDF + PlatformIO).
> Hardware usado: **ESP32-S3-DevKitC-1** (devkit). LED RGB direccionable WS2812 onboard en **GPIO 48** (confirmado en la práctica: funcionó en GPIO 48).
> Nota: `platformio.ini` actualmente declara `board = lilygo-t-display-s3`, pero el hardware real usado fue un DevKitC-1. Conviene que la `board` coincida con el hardware real.

## 1. Tipo de LED

- **WS2812 / NeoPixel**: LED RGB *direccionable* con **1 pin de datos**. Cada bit se codifica por el ancho de pulso (~800 kHz, tiempos sub-microsegundo) y se envían 24 bits por LED (orden típico GRB).
- No es un RGB de 3 pines (ese se maneja por PWM/LEDC). No se controla con `gpio_set_level`/`digitalWrite` normal.

## 2. Por qué se usa RMT

El protocolo WS2812 exige tiempos precisos. Bit-banging por CPU es frágil (interrupciones) y consume CPU.

El periférico **RMT (Remote Control Transceiver)** del ESP32-S3 genera secuencias de pulsos con tiempos exactos en hardware: la CPU prepara la secuencia y el periférico la transmite. Esto es "descargar trabajo al periférico".

## 3. Componente `led_strip` (ESP-IDF)

Componente oficial: `espressif/led_strip` (registro de componentes ESP-IDF). Abstrae RMT/SPI y el formato de color.

### 3.1 Dependencia (IDF Component Manager)

Archivo `src/idf_component.yml` (manifest del componente *main*):
```yml
dependencies:
  espressif/led_strip: "^3.1.1"
```
- `idf_component.yml` (como `package.json`) declara dependencias; `dependencies.lock` fija versiones (como `package-lock.json`); `managed_components/` contiene lo descargado (como `node_modules/`).
- La descarga/resolución la hace el IDF Component Manager durante el build (`pio run`), aunque se lance desde PlatformIO.
- `pio pkg search` busca en el registro de PlatformIO (otro catálogo). Los componentes ESP-IDF se buscan en https://components.espressif.com/.

### 3.2 CMake

En `src/CMakeLists.txt` hay que declarar lo que el componente *main* usa directamente:
```cmake
idf_component_register(
  SRCS ${app_sources}
  REQUIRES espressif__led_strip   # nombre CMake: '/' -> '__'
  )
```
- `idf_component.yml` = "descárgalo"; `REQUIRES` en CMake = "compílalo/enlázalo conmigo porque lo uso".
- Solo se declaran dependencias directas; las transitivas las declara cada componente.
- Si además usas UART/FreeRTOS/VFS directamente, lo robusto es declararlos también (p. ej. `freertos esp_driver_uart vfs ...`) según lo requiera el build.

### 3.3 API (v3.1.1) y configuración

Structs relevantes (`led_strip_types.h` / `led_strip_rmt.h`):
- `led_strip_config_t`: `strip_gpio_num`, `max_leds`, `led_model`, `color_component_format`, `timings` (solo para `LED_MODEL_CUSTOM`), `flags`.
- `led_strip_rmt_config_t`: `clk_src`, `resolution_hz`, `mem_block_symbols`, `flags.with_dma`.

Ejemplo de configuración (referencia v3):
```c
led_strip_config_t strip_config = {
    .strip_gpio_num = 48,
    .max_leds = 1,
    .led_model = LED_MODEL_WS2812,
    .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB, // WS2812 típico = GRB
    .flags.invert_out = false,
};
led_strip_rmt_config_t rmt_config = {
    .clk_src = RMT_CLK_SRC_DEFAULT,
    .resolution_hz = 10 * 1000 * 1000, // 10 MHz
    .mem_block_symbols = 0,
    .flags.with_dma = false,
};
led_strip_new_rmt_device(&strip_config, &rmt_config, &led);
```

Notas:
- Si `color_component_format` se deja en cero, el orden/bytes pueden no ser el esperado (p. ej. colores rotados). Para WS2812 usar `LED_STRIP_COLOR_COMPONENT_FMT_GRB`.
- `led_strip_new_rmt_device` devuelve `esp_err_t`: conviene revisar con `ESP_ERROR_CHECK`.
- Uso: `led_strip_set_pixel(handle, index, r, g, b)` (carga en buffer) -> `led_strip_refresh(handle)` (transmite por RMT). `led_strip_clear(handle)` apaga.

## 4. Integración con el diseño de colas (punto 2)

Regla: **un solo dueño del LED** (la tarea consumidora). La tarea recibe `cmd_t` por cola y aplica el cambio; productores (UART/web) solo envían comandos.

```
UART/teclado --(cmd_t)--> cola --> worker_task --(RMT/led_strip)--> LED GPIO48
(web, punto 6) ---------------/
```

## 5. Gotchas encontrados

- **GPIO según placa**: en ESP32-S3-DevKitC-1 el WS2812 onboard está en GPIO48. En LilyGO T-Display-S3 no hay WS2812 onboard y GPIO48/GPIO38 son del LCD (D7/backlight) — no usarlos como LED.
- **IntelliSense desactualizado** tras agregar dependencia: el include no se resolvía hasta recargar ventana. Solución: `pio run` y luego `Ctrl+Shift+P` -> `PlatformIO: Rebuild IntelliSense Index` (evita recargar toda la ventana).
- **Versionado del manifest**: `espressif/led_strip: ""` (vacío) no resolvió; se corrigió a una versión válida (`"^3.1.1"` / `"*"`).
- **CMake glob**: `GLOB_RECURSE src/*.*` recoge también `idf_component.yml` como fuente (ruido); preferible filtrar extensiones de código.
- **REQUIRES incompleto**: declarar solo `led_strip` omite dependencias directas propias (`freertos`, `esp_driver_uart`, `vfs`) usadas por `main.c`.

## 6. Estado de referencia (funcionó)

- Pin: GPIO 48.
- Dependencia: `espressif/led_strip ^3.1.1` resuelta (existe `managed_components/espressif__led_strip` y `dependencies.lock`).
- Prueba: bucle en `app_main` alternando rojo/verde/azul/apagado con `vTaskDelay` (bloqueo, no busy-wait). La integración completa con cola/tarea consumidora queda como siguiente paso (puntos 2/4).