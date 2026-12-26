# Punto 2 — Colas (Queues) en FreeRTOS

> Proyecto: ESP32-S3 (ESP-IDF + PlatformIO), devkit con LED RGB en GPIO 38.
> Prerrequisito: punto 1 (tareas/estados/bloqueo). UART0 ya configurado con VFS en `src/main.c` (`uart_driver_install` + `uart_vfs_dev_use_driver`) para que `stdio` use el USB-serial.

## 1. Concepto

Una **cola** de FreeRTOS es un buffer **FIFO** seguro entre tareas (y/o ISR) para pasar datos.

Por qué importa:
- Las tareas corren concurrentemente; compartir variables "a pelo" es propenso a errores.
- Desacopla: el **productor** (ej. lee UART) envía un mensaje; el **consumidor** (ej. controla LED) lo procesa. El productor no necesita saber cómo actúa el consumidor.

Mecanismo clave: la cola usa el mismo bloqueo del punto 1, pero por **evento** (llegada de dato) en vez de por tiempo.

## 2. API básica

`#include <freertos/queue.h>`

- **Crear**: `QueueHandle_t q = xQueueCreate(length, item_size);`
  - `length`: cantidad de elementos que caben.
  - `item_size`: tamaño de cada elemento en bytes (`sizeof(...)`). La cola **copia** los bytes al enviar.
- **Enviar (desde tarea)**: `xQueueSend(q, &item, ticks_to_wait);`
  - También `xQueueSendToBack` / `xQueueSendToFront`.
  - Si está llena, espera hasta `ticks_to_wait`; retorna `pdPASS` o `errQUEUE_FULL`.
- **Recibir (desde tarea)**: `xQueueReceive(q, &item, ticks_to_wait);`
  - Si está vacía, la tarea pasa a **Blocked** hasta que llegue algo o venza el timeout.
  - `portMAX_DELAY` = esperar indefinidamente (despierta solo por evento).
- **Desde ISR**: usar variantes `...FromISR` (reglas distintas, no bloquean).

## 3. Diseño de referencia (en papel) para este proyecto

### 3.1 Mensaje (lo que viaja por la cola)

```c
typedef enum {
    CMD_PING,
    CMD_LED_SET,   // r,g,b
    CMD_LED_OFF
} cmd_type_t;

typedef struct {
    cmd_type_t type;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} cmd_t;
```

- Struct pequeña y de tamaño fijo: la cola la copia completa.
- Para empezar se puede usar un `int`/byte; la struct escala al LED/web.

### 3.2 Handle compartido (una sola vez, antes de las tareas)

```c
static QueueHandle_t cmd_queue = NULL;

// en app_main, antes de xTaskCreate:
cmd_queue = xQueueCreate(8, sizeof(cmd_t)); // 8 slots
if (cmd_queue == NULL) { /* sin memoria: no crear tareas dependientes */ }
```

### 3.3 Productor (UART -> cola)

```c
void uart_task(void *pvParameters) {
    char line[64];
    cmd_t cmd;
    while (1) {
        // BLOQUEA esta tarea hasta que llegue una línea (las otras siguen)
        if (fgets(line, sizeof(line), stdin) != NULL) {
            cmd.type = CMD_PING; // (luego: parsear line -> cmd)
            if (xQueueSend(cmd_queue, &cmd, pdMS_TO_TICKS(100)) != pdPASS) {
                // cola llena: mensaje descartado (decisión de diseño)
            }
        }
    }
}
```

- `fgets` bloquea solo esta tarea; el chip sigue ejecutando otras.
- `xQueueSend` copia `cmd` a la cola.

### 3.4 Consumidor (cola -> acción)

```c
void worker_task(void *pvParameters) {
    cmd_t cmd;
    while (1) {
        // BLOQUEA hasta que llegue un comando (0 CPU en espera)
        if (xQueueReceive(cmd_queue, &cmd, portMAX_DELAY) == pdPASS) {
            switch (cmd.type) {
                case CMD_PING:    /* log */ break;
                case CMD_LED_SET: /* aplicar r,g,b (punto 3) */ break;
                case CMD_LED_OFF: /* apagar */ break;
            }
        }
    }
}
```

### 3.5 Esqueleto en `app_main`

```c
void app_main(void) {
    setup_drivers(); // UART0 + VFS ya existente
    cmd_queue = xQueueCreate(8, sizeof(cmd_t));
    configASSERT(cmd_queue != NULL);

    xTaskCreate(uart_task,   "uart",   4096, NULL, 2, NULL);
    xTaskCreate(worker_task, "worker", 2048, NULL, 1, NULL);
}
```

Notas de diseño:
- Un solo consumidor del recurso (LED) = sin carreras; varios productores (UART, web) son seguros porque la cola serializa.
- Stack mayor para la tarea UART (stdio/parsing usa más pila).

## 4. Matices importantes (Q&A)

**¿Qué pasa si la cola es de largo 1 y llegan 3 envíos seguidos?**
- El 1.º entra.
- El 2.º ve la cola llena: `xQueueSend` espera hasta `ticks_to_wait` (ej. 100 ms). Si el consumidor libera espacio dentro de ese tiempo, entra; si no, retorna `errQUEUE_FULL` y (en este diseño) se descarta.
- Con `portMAX_DELAY` al enviar, el productor esperaría indefinidamente (no se pierde, pero el productor puede quedar bloqueado).
- No es automático "los alcanza a procesar": depende de `ticks_to_wait` + velocidad del consumidor + la política ante fallo (esperar / descartar / sobrescribir). Es una decisión de diseño.

**¿Por qué bloquear con `portMAX_DELAY` en vez de polling cada 10 ms?**
- Polling despierta, revisa y duerme periódicamente: gasta CPU/energía aunque no haya datos y añade latencia (hasta ~10 ms).
- Bloqueo en cola: 0 CPU en espera y despertar inmediato cuando llega el dato (por evento, no por muestreo). Más eficiente y más reactivo.

## 5. Contexto para el punto 3

- Hardware objetivo actual: devkit ESP32-S3 con **LED RGB en GPIO 38**.
- Siguiente paso: controlar ese LED con un driver (RMT/led_strip) desde la tarea consumidora, recibiendo comandos por la cola.
