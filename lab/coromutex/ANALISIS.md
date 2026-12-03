# Análisis de la tarea `coromutex` (rama `lab-coremutex`)

## 1. Qué pide la tarea

Implementar, sobre el framework **Coroed** (corutinas *stackful* en un pool fijo de
hilos de SO), un **mutex serial lock-free combining** para corutinas:

- `lock` de un mutex libre **sin cambio de contexto**.
- `lock` de un mutex ocupado debe **aparcar solo la corutina**, sin bloquear el hilo de SO
  y sin espera activa (`spin`).
- Exclusión mutua real entre corutinas, incluso en hilos distintos.
- Sin `pthread_mutex`, spinlocks ni bloqueos dentro del algoritmo del mutex: usar
  atómicos y estructuras intrusivas.
- **Combining / symmetric transfer**: al liberar, entregar el control *directamente* a la
  siguiente corutina en espera, sin volver al planificador entre cada sección crítica,
  manteniendo la ejecución en el mismo hilo (localidad de caché).
- Correctitud: sin *lost wakeups*, sin reprogramar dos veces la misma corutina, sin
  inanición bajo contención prolongada, compatibilidad con el planificador expulsivo.
- Eficiencia: cero asignaciones dinámicas en `lock`/`unlock`, mínimos atómicos,
  `memory_order` lo más débil posible.
- Tests de exclusión, wakeups, transferencia, y **benchmark** comparando un mutex simple
  contra el clusterizador (throughput, atómicos por sección, cambios de contexto, latencia).

Fuente: `lab/coromutex/README.md` (traído desde `upstream/main`). Framework analizado:
`vityaman-edu/coroed` (clone local en `/tmp/opencode/coroed`).

## 2. Lo que realmente hay en el framework (hallazgos concretos)

| Hecho del código | Consecuencia para la tarea |
|---|---|
| `struct task` es **opaco** en `api/task.h`; solo se publica `task_t { struct task* }`. Está definido en `sched/schedy.c` con `thread`, `worker`, `state`, `lock`. | La API pública **no permite** obtener el `uthread*` ni hacer un switch directo entre dos corutinas. La transferencia simétrica exige tocar el interior del planificador o añadir una API interna. |
| `uthread_switch(prev, next)` existe en `sched/uthread.h` y cambia contextos guardando solo registros callee-saved (x64, `switch.S`). | El *mecanismo* de transferencia directa es viable, pero usar el `uthread` de otra tarea sin pasar por `sched_switch_to` desincroniza `worker->running_task`, `task->worker` y `task->state`. |
| `sched_release()` no implementa el estado bloqueado: tiene `assert(false && "Not implemented")` para cualquier estado que no sea `RUNNING`/`FINISHED`. | Para aparcar una corutina hay que **añadir un estado `BLOCKED`** y su camino de reactivación en el planificador. |
| `event_wait()` es un bucle `while (!fired) task_yield(caller)`; el propio comentario advierte que es bloqueante y puede deadlock con FIFO. | No sirve de modelo: la tarea prohíbe explícitamente la espera activa. Hay que park/unpark real. |
| `sched_acquire_next()` usa un spinlock global (`tasks_lock`) y `spinlock_try_lock` por tarea, con round-robin sobre 512 slots fijos. | El algoritmo interno del mutex puede ser lock-free, pero su interacción con el planificador (encolar/desencolar) pasa por secciones con spinlock. Hay que aislarlo bien o diseñar una cola atómica propia y un enganche mínimo al scheduler. |
| No hay preempción en la versión inspeccionada (sin señales/timers en `schedy.c`), aunque el enunciado habla de "planificación expulsiva de Coroed". | **Punto a validar**: puede que el curso use otra versión/rama del framework. Cambia cómo se decide el fin del clúster y si hace falta enmascarar señales durante el handoff. |
| `LOG_INFO` usa un spinlock global. | No puede usarse dentro de la ruta crítica del mutex; instrumentar con contadores atómicos propios. |
| Cada corutina tiene su propia pila (`mmap`, ~1 MB). | El nodo de la cola intrusiva puede vivir como **variable local en la pila de la corutina**: cero `malloc` y cero gestión de vida. Es la decisión de diseño clave. |

## 3. Valoración de dificultad: **ALTA (7–8 / 10)**

No es un ejercicio de "escribir un mutex". Es un proyecto de sistemas concurrente de
nivel avanzado: la parte difícil no es la exclusión mutua, sino **integrar la
transferencia directa y el aparcamiento con un planificador que no expone esas
operaciones**.

| Subtarea | Dificultad | Detalle |
|---|---|---|
| 1. Entender y extender Coroed (`schedy.c`) | **Muy alta** | Añadir `BLOCKED`, `sched_park()`, `sched_handoff()`/API interna; mantener contabilidad de worker y locks sin romper round-robin. |
| 2. Nodo intrusivo en la pila del fiber | Media | Local variable en la corutina; sencillo una vez entendido el modelo stackful. |
| 3. Estado lock-free + cola tipo MCS/CLH adaptada | **Alta** | Publicación del nodo, `tail` atómico, estados `WAITING/HANDED_OFF/OWNED`, `memory_order`, ABA y doble wakeup. |
| 4. Combining + symmetric transfer | **Muy alta** | `uthread_switch` directo, actualizar `worker->running_task`, decidir cuándo termina el clúster (cola vacía / N transferencias / tiempo / señal de preempción) sin inanición. |
| 5. Propiedades de eficiencia | Media-alta | Cero allocation, mínimos atómicos, órdenes de memoria débiles correctos. |
| 6. Tests de correctitud | Media-alta | Contención alta, push y liberación simultáneas, wakeups perdidos, planificación expulsiva. Con corutinas stackful, TSAN no entiende los switches: medir con contadores lógicos. |
| 7. Benchmark e instrumentación | Media | 4 métricas × 3 dimensiones (workers, corutinas, duración de sección); comparar mutex simple vs cluster. |
| 8. Reporte y explicación de resultados | Media | Explicar cuándo el clustering ayuda y cuándo se vuelve ineficiente / injusto. |

**Estimación orientativa** (muy dependiente de experiencia previa con atómicos y C de
sistemas): un mutex *correcto* con park/unpark, sin cluster, ~15–25 h; la versión
completa con symmetric transfer, tests de estrés y benchmark, ~40–80 h. El riesgo está
concentrado en los puntos 1, 3 y 4: un bug de concurrencia ahí puede costar más tiempo
que todo el resto.

## 4. Esquema de implementación recomendado (por etapas)

1. **Etapa A — mutex correcto (sin cluster).** Fast path con CAS/exchange sobre el estado;
   si está ocupado, publicar nodo intrusivo en la cola atómica y aparcar vía nueva API
   `sched_park`; `unlock` desencola y reactiva al sucesor vía `sched_unpark`. Verificar
   exclusión mutua y ausencia de lost wakeups antes de seguir.
2. **Etapa B — combining.** En `unlock`, si hay sucesor, hacer
   `uthread_switch(self->thread, successor->thread)` y repetir formando un clúster.
   Añadir una función interna en `schedy.c` que haga el handoff y actualice el estado del
   worker/objetivo para que `sched_loop` siga siendo consistente. Definir la regla de fin
   de clúster (cola vacía, `MAX_CLUSTER`, tiempo límite o tick de preempción) para no
   inanicionar a quien está en la cola del planificador.
3. **Etapa C — medición y ajuste.** Contadores atómicos por métrica, barreras reliable
   (ej. `event`/join) para no medir el*teardown*, y matriz de benchmarks. Ajustar
   `MAX_CLUSTER` según resultados.

## 5. Trampas principales

- No exponer `struct task`: intentar acceder a sus campos con un cast desde código de
  usuario es frágil; mejor añadir una API explícita en `coroed/sched` y mantener el mutex
  en `coroed/core/mutex.c` con una interfaz pública limpia (`MUTEX_LOCK(m)` → macro con
  `__self`).
- Doble schedule: el mismo fiber puede ser despertado por el owner y por el planificador;
  el nodo necesita un estado atómico con transiciones explícitas y un único ganador.
- El lock de `task` se mantiene tomado mientras la tarea corre; si se hace handoff, ese
  lock no se libera hasta que la tarea original vuelva al planificador. Vigilar deadlocks
  con `sched_acquire_next`.
- No confundir "lock-free" con "wait-free para el que espera": el que encuentra el mutex
  ocupado **sí** espera, pero aparcado, no girando en un bucle.
- Confirmar la versión del framework con el enunciado original de Lipovsky antes de
  asumir preempción real.

## 6. Conclusión

**Es factible pero de dificultad alta.** La exclusión mutua y la cola atómica son un
proyecto de nivel intermedio; lo que eleva la dificultad es tener que *modificar el
planificador* para aparcar corutinas y transferirlas directamente, y después demostrar
con measurements que el clustering amortiza la sincronización en lugar de empeorarla.
Recomiendo abordarlo en las tres etapas anteriores y no intentar el symmetric transfer
hasta que la Etapa A pase todos los tests de correctitud.

> Nota: la carpeta se llama `coromutex` (según `upstream/main`), mientras que la rama
> creada se llama `lab-coremutex`, tal como se pidió.
