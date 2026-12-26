# Punto 1 — Fundamentos: arranque, FreeRTOS y tareas

> Proyecto: ESP32-S3 (ESP-IDF + PlatformIO), placa `lilygo-t-display-s3` / devkit.
> Referencia de código: `src/main.c`, `src/tasks/testOneTask.c`, `src/tasks/testTwoTask.c`.

## 1. Flujo de arranque (de reset a `app_main`)

1. **Reset / power-on** -> arranca el ROM bootloader del chip.
2. Carga el **bootloader** de 2ª etapa desde flash.
3. El bootloader carga la aplicación y salta a ella.
4. El runtime de ESP-IDF inicializa hardware básico, heap, interrupciones y arranca **FreeRTOS**.
5. ESP-IDF crea una tarea inicial ("main task") y desde ahí llama a `app_main()` (`src/main.c`).

Puntos clave:
- Cuando `app_main` se ejecuta, **ya estás sobre FreeRTOS** (puedes crear tareas, colas, semáforos, etc.).
- `app_main` no necesita un `while(1)` infinito; puede configurar, crear tareas y retornar. Las tareas creadas siguen vivas.

## 2. FreeRTOS en ESP32-S3

- Es el **kernel/RTOS** (scheduler de tiempo real), no un SO tipo Linux.
- En ESP32-S3 (dual core) ESP-IDF usa una variante **SMP** de FreeRTOS (puede repartir tareas entre núcleos).

## 3. Qué es una tarea

Ejemplo real (`src/main.c`):

```c
xTaskCreate(
    testOneTask,   // función (entry point de la tarea)
    "taskOne",     // nombre (debug)
    2048,          // stack
    NULL,          // parámetro (pvParameters)
    1,             // prioridad
    NULL);         // handle (TaskHandle_t*)
```

Firma de la tarea (`src/tasks/testOneTask.c`):

```c
void testOneTask(void *pvParameters) {
    while (1) {
        ESP_LOGI(TAG, "running taskOne"); // trabajo
        vTaskDelay(pdMS_TO_TICKS(2500));   // cede CPU
    }
}
```

### Parámetros de `xTaskCreate`
- **Función**: `void fn(void *pvParameters)`.
- **Nombre**: útil para depuración/logs.
- **Stack**: memoria reservada para la tarea (contexto de CPU en cambios de contexto + variables locales + frames de llamadas). En **ESP-IDF** el tamaño se expresa en **bytes** (en FreeRTOS "vainilla" suele ser en *words*). `2048` = 2048 bytes. Si falta -> *stack overflow*.
- **`pvParameters`**: puntero a datos de configuración/estado que recibe la tarea (`NULL` si no se usa).
- **Prioridad**: número más alto = más prioridad. Rango `0` a `configMAX_PRIORITIES - 1` (definido en sdkconfig; en ESP-IDF suele ser 25 por defecto). `0` = prioridad de la tarea *idle*.
- **Handle** (`TaskHandle_t*`): identificador para controlarla luego (suspender, borrar, notificar, cambiar prioridad). `NULL` si no se necesita.

### Notas
- El `while(1)` es normal: una tarea suele vivir por siempre.
- No hacer *busy-wait* (bucles vacíos); consume CPU y puede disparar el task watchdog. Preferir bloqueos (`vTaskDelay`, esperar una cola/semaforo/evento).
- La tarea **idle** la crea el scheduler automáticamente (una por núcleo). Corre cuando ninguna otra está lista y hace housekeeping (p. ej. liberar memoria de tareas borradas).

## 4. Estados de una tarea y `vTaskDelay`

Estados (simplificado):
- **Running**: ejecutando en una CPU ahora.
- **Ready**: lista para ejecutar, pero la CPU está ocupada por otra de igual/mayor prioridad.
- **Blocked**: esperando algo (tiempo, cola, semáforo, evento). **No consume CPU**.
- (También existe *Suspended*, entre otros).

### Recorrido con las dos tareas del proyecto

Ambas con prioridad `1`, ambas hacen `vTaskDelay(pdMS_TO_TICKS(2500))`:

1. Scheduler arranca; `taskOne` y `taskTwo` están **Ready**.
2. `taskOne` pasa a **Running**, imprime el log.
3. `taskOne` llama `vTaskDelay(pdMS_TO_TICKS(2500))`: pasa a **Blocked** hasta que venzan 2500 ticks (tick = interrupción periódica; `pdMS_TO_TICKS` convierte ms a ticks) y cede la CPU.
4. `taskTwo` (Ready) pasa a **Running**, imprime y se bloquea por su `vTaskDelay`.
5. Sin tareas Ready de prio 1, corre la **idle** (prio 0).
6. Al vencer el tiempo, las tareas pasan de **Blocked** -> **Ready** y el scheduler las ejecuta; el ciclo se repite.

```
taskOne:  [Run][Blocked...............][Run][Blocked...............]
taskTwo:       [Run][Blocked...............][Run][Blocked..........]
idle:              [Run...............]     [Run...............]
                   ^ vTaskDelay cede CPU
```

### Puente hacia colas
- `vTaskDelay` bloquea por **tiempo**.
- `xQueueReceive(..., portMAX_DELAY)` bloquea por **evento** (llegada de un dato) con el mismo mecanismo: 0 CPU hasta que llegue el mensaje. Esta es la base del punto 2.
