# Punto 4 — Integración: UART -> cola -> tarea LED (y notas de C a repasar)

> Proyecto: ESP32-S3-DevKitC (WS2812 en GPIO 48), ESP-IDF + FreeRTOS.
> Estado: funciona. Se envía `r,g,b` por UART, la tarea receptora lo parsea y la tarea main aplica el color al LED.

## 1. Flujo que se construyó

```
stdin (UART/VFS) -> inputTask  --(xQueueSend, copia 30 bytes)-->  ledTask (recibe) -> actualiza LedBoard
                                                                                        ^
main loop -------------------------------------------------------------------------------+ lee LedBoard y hace led_strip_refresh
```

- `setup_uart()`: `uart_driver_install` + `uart_vfs_dev_use_driver` (stdio por USB-serial).
- `setup_queue()`: `queue = xQueueCreate(8, sizeof(message));` (8 items, cada uno de 30 bytes).
- `inputTask`: lee con `fgets`, limpia `\r\n`, envía el buffer a la cola.
- `ledTask`: bloquea en `xQueueReceive(..., portMAX_DELAY)`, parsea `"r,g,b"` y actualiza el color.
- `main` loop: aplica `color_led` al LED con `led_strip_*` y espera con `vTaskDelay`.

## 2. Lo importante que salió mal y por qué

### 2.1 Handle de cola pasado mal (crash: Interrupt wdt timeout / spinlock)
- Se pasó `&queue` pero en la tarea se casteó como si fuera el handle: `QueueHandle_t q = (QueueHandle_t)pvParameters;`.
- `&queue` es `QueueHandle_t*` (puntero al handle). Usarlo como handle = puntero basura dentro de FreeRTOS.
- Formas correctas (consistentes):
  - pasar el handle: `xTaskCreate(..., (void *)queue, ...)` y recibir `(QueueHandle_t)pvParameters`;
  - o pasar dirección: `xTaskCreate(..., &queue, ...)` y recibir `*(QueueHandle_t *)pvParameters`.

### 2.2 Compartir el LED: copia vs referencia (síntoma: siempre `0 0 0`)
- `cfg.color_led = color_led;` y luego `LedBoard local = ((...)->color_led);` copiaban el struct **por valor** (3 structs distintos). La tarea modificaba su copia; `main` leía el original.
- Solución: compartir la **dirección** (`LedBoard *`), pasar `&color_led` y operar sobre el puntero. Funciona porque `color_led` vive en `app_main` (que no retorna) — su memoria sigue válida.

### 2.3 Parseo roto
- Se escribía siempre en `rgb[0]` dentro del `while (strtok)` en vez de `rgb[splited_index]` (y faltaba límite `< 3`). Con `"20,0,0"` el último valor pisaba y quedaba `{0,0,0}`.
- Se casteaba el puntero `char*` a número: `(uint8_t)splited` (dirección) en vez de convertir el texto: `atoi(splited)`.
- Faltaba `<stdlib.h>` para `atoi`; `strtok` es de `<string.h>` (no `strings.h`).

### 2.4 Doble lectura por fin de línea
- `fgets` conserva `\n`. El monitor puede enviar CRLF -> dos lecturas (una con texto, otra vacía).
- Solución: `message[strcspn(message, "\r\n")] = '\0';` y descartar `message[0] == '\0'`.

### 2.5 Stack insuficiente
- 2048 bytes justo para tareas con `ESP_LOGI`: una tarea funcionó y otra hizo overflow. Margen seguro: 3072–4096 para tareas con logging. Diagnóstico: `uxTaskGetStackHighWaterMark()`.

## 3. Notas para repasar (conceptos de C)

### A. Paso por valor vs "por referencia"
- C **siempre** pasa argumentos por valor (se copia el valor).
- "Por referencia" en C = pasar un **puntero** (la dirección). Copias la dirección, pero ambas apuntan al mismo dato.
- Structs se copian completas al asignar/pasar por valor. Para compartir un struct entre tareas: pasar `&miStruct` y usar `MiStruct *`.
- Ejemplo visto: `LedBoard` copiado (mal para compartir) vs `LedBoard *` (bien).

### B. Punteros básicos
- `&x` = dirección de `x`.
- `*p` = desreferenciar (acceder al valor apuntado).
- `p->campo` equivale a `(*p).campo`.
- `void *` es genérico pero **no se puede desreferenciar**; hay que castearlo al tipo real.
- `QueueHandle_t` ya es un tipo handle (opaco/puntero); `QueueHandle_t *` es puntero al handle.

### C. Parámetros a tareas (xTaskCreate)
- Firma: `void task(void *pvParameters)`. Se pasa el dato como 4.º arg (puntero `void *`).
- Dentro: castear al tipo real. Si pasaste `&cfg` (tipo `cfg_t*`), recuperar con `(cfg_t *)pvParameters`.
- La memoria apuntada debe seguir viva (global/`static`/heap). No pasar dirección de variable local que ya salió de scope.

### D. Casteos (casting)
- Cast = convertir/interpretar un tipo como otro: `(tipo)valor`.
- Correcto aquí: `(QueueHandle_t)pvParameters` (recuperar un puntero pasado como void*), `(uint8_t)atoi(splited)` (ajustar resultado numérico).
- Incorrecto (bug real): `(uint8_t)splited` donde `splited` es `char*` -> castea la **dirección**, no el número del texto. Para texto->número usar `atoi`/`strtol`.
- Castear punteros mal = comportamiento indefinido/crash (como el handle de cola).

### E. Parseo de strings
- `strtok(str, ",")` parte un string *in-place* usando delimitadores (modifica el buffer). Siguientes tokens: `strtok(NULL, ",")`.
- Convertir texto a entero: `atoi("20")` -> 20; `strtol` es más robusto (detecta errores).
- `strcspn(str, "\r\n")` devuelve la posición del primer `\r` o `\n` (útil para recortar fin de línea).
- Siempre validar índice/límites al llenar arreglos (`rgb[splited_index]` con `splited_index < 3`).

### F. Strings en C (recordatorio)
- `char msg[30]` = 30 bytes totales: hasta 29 chars + `'\0'`.
- `'\0'` = terminador nulo (fin de string), no es `'\n'` ni `'0'`.
- String vacío: `msg[0] == '\0'`.
- `fgets` lee como máx `n-1` y agrega `\0`; conserva el `\n`.

## 4. Pendientes / mejoras (siguientes pasos)
- Quitar la redefinición duplicada de `pvParameterTaskTwo` en `testTwoTask.c` (dejarla solo en el header).
- Corregir includes: `<stdlib.h>` para `atoi`, `<string.h>` para `strtok/strcspn`.
- Usar `message` (no `&message`) en `%s`.
- Mover la lógica del LED a la tarea consumidora (un solo dueño) y que main no pinte el LED; main/otra tarea solo produce comandos.
- Definir bien el struct `LedBoard` dentro del proyecto (`include/`/`src/`) y completar config del led_strip (modelo GRB).
- Agregar manejo de errores (retorno de `led_strip_new_rmt_device`, cola NULL, etc.).