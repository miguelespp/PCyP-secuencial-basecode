# Juego de la Vida de Conway - Implementación Secuencial para HPC

Implementación optimizada del autómata celular de Conway en C, diseñada como base para paralelización con MPI en proyectos universitarios de Computación de Alto Rendimiento.

## 📋 Características

- ✅ **Asignación dinámica de memoria** - Soporta grillas grandes (5000x5000+) sin desbordar el stack
- ✅ **Doble buffer** - Sistema eficiente de buffers para evitar condiciones de carrera
- ✅ **Medición precisa de tiempo** - Usando `clock_gettime()` con precisión de nanosegundos
- ✅ **Exportación CSV** - Para análisis posterior con Python/MATLAB
- ✅ **Código modular** - Preparado para paralelización con MPI
- ✅ **Optimización agresiva** - Compilación con `-O3 -march=native`
- ✅ **Documentación de cuellos de botella** - Comentarios detallados para análisis de rendimiento

## 🚀 Inicio Rápido

### Compilación

```bash
# Compilación optimizada estándar (recomendada)
make

# O compilar manualmente:
gcc -O3 -march=native -mtune=native -Wall conway_life.c -o conway_life -lm -lrt
```

### Ejecución Básica

```bash
# Visualización simple (grilla pequeña)
./conway_life 20 20 50 0 1 0.3 random

# Benchmark mediano
./conway_life 1000 1000 100 0 0 0.3 random

# Benchmark grande (stress test)
./conway_life 5000 5000 100 0 0 0.3 random

# Con exportación a CSV
./conway_life 2000 2000 100 1 0 0.3 random
```

## 📖 Uso Detallado

### Sintaxis

```bash
./conway_life [filas] [columnas] [generaciones] [export_csv] [show_grid] [density] [pattern]
```

### Parámetros

| Parámetro | Tipo | Descripción | Ejemplo |
|-----------|------|-------------|---------|
| `filas` | int | Número de filas de la grilla | `2000` |
| `columnas` | int | Número de columnas de la grilla | `2000` |
| `generaciones` | int | Número de iteraciones a ejecutar | `100` |
| `export_csv` | 0/1 | Exportar resultado a CSV (1=sí, 0=no) | `1` |
| `show_grid` | 0/1 | Mostrar grilla en consola (solo pequeñas) | `0` |
| `density` | float | Densidad inicial de celdas vivas (0.0-1.0) | `0.3` |
| `pattern` | string | Patrón inicial: `random`, `glider`, `blinker`, `toad` | `random` |

### Ejemplos de Uso

**Prueba de visualización (grilla pequeña):**
```bash
./conway_life 30 30 100 0 1 0.4 random
```

**Benchmark de rendimiento:**
```bash
./conway_life 2000 2000 100 0 0 0.3 random
```

**Exportar para análisis:**
```bash
./conway_life 1000 1000 200 1 0 0.25 random
# Genera: output_1000x1000_gen200.csv
```

**Probar con patrón conocido:**
```bash
./conway_life 50 50 200 0 1 0.3 glider
```

## 🛠️ Targets del Makefile

### Compilación

```bash
make              # Compilación optimizada estándar
make release      # Compilación con -O3 -march=native
make aggressive   # Optimizaciones máximas + LTO
make debug        # Con símbolos de depuración
make profile      # Para profiling con gprof
```

### Pruebas

```bash
make test-small   # 20x20, con visualización
make test-medium  # 500x500
make test-large   # 2000x2000
make test-xlarge  # 5000x5000 (stress test)
make test-export  # Con exportación CSV
make test-glider  # Patrón Glider animado
```

### Análisis de Rendimiento

```bash
make benchmark       # Suite completa de benchmarks
make perf-stat       # Estadísticas de CPU
make perf-cache      # Análisis de cache misses
make cachegrind      # Análisis detallado con Valgrind
make memcheck        # Detección de memory leaks
make gprof-analysis  # Profiling detallado
```

### Utilidades

```bash
make clean    # Limpiar archivos compilados
make sysinfo  # Información del sistema
make help     # Mostrar ayuda completa
```

## 🔬 Análisis de Rendimiento

### 1. Medición Básica (Incluida en el Programa)

El programa ya incluye medición de tiempo y métricas:

```bash
./conway_life 2000 2000 100 0 0 0.3 random
```

**Output:**
```
========================================
  METRICAS DE RENDIMIENTO
========================================
Iteraciones:           100
Tiempo total:          12.458923 segundos
Tiempo por iteración:  0.124589 segundos
Memoria utilizada:     61 MB
========================================
```

### 2. Análisis con `perf` (Estadísticas de CPU)

```bash
make perf-stat
# O manualmente:
perf stat -d ./conway_life 1000 1000 100 0 0 0.3 random
```

**Métricas importantes:**
- `instructions`: Número de instrucciones ejecutadas
- `cycles`: Ciclos de CPU consumidos
- `IPC`: Instrucciones por ciclo (ideal: >1.5)
- `cache-references` y `cache-misses`: Eficiencia de cache

### 3. Análisis de Cache Misses

```bash
make perf-cache
# O manualmente:
perf stat -e cache-references,cache-misses,L1-dcache-loads,L1-dcache-load-misses \
    ./conway_life 1000 1000 100 0 0 0.3 random
```

**Interpretar resultados:**
- `L1-dcache-load-misses`: Misses en L1 (crítico)
- `cache-miss-rate < 5%`: Bueno
- `cache-miss-rate > 10%`: Problemas de localidad espacial

### 4. Análisis Detallado con Cachegrind

```bash
make cachegrind
# Luego visualizar:
cg_annotate cachegrind.out
```

### 5. Profiling con `gprof`

```bash
make gprof-analysis
# Lee el archivo generado:
cat gprof_analysis.txt
```

**Funciones críticas a revisar:**
- `count_neighbors()` - Acceso a vecinos
- `evolve_generation()` - Loop principal
- `update_cell()` - Lógica del juego

### 6. Detección de Memory Leaks

```bash
make memcheck
# O manualmente:
valgrind --leak-check=full ./conway_life 100 100 10 0 0 0.3 random
```

## 📊 Cuellos de Botella Identificados

### 1. **Cache Misses en `count_neighbors()`**

**Problema:** Acceso a 8 vecinos no contiguos en memoria.

```c
// Para cada celda, se acceden 9 posiciones de memoria (8 vecinos + celda central)
// En grillas grandes, las filas no caben en L1 cache
```

**Impacto:**
- Grilla 5000x5000: cada fila = 20KB
- L1 cache típica: 32-64KB (solo 2-3 filas)
- Resultado: Muchos cache misses en accesos verticales

**Mejoras futuras:**
- Implementar blocking/tiling
- Optimizar orden de recorrido
- Usar prefetching explícito

### 2. **Patrón de Acceso a Memoria**

**Problema:** 
```
Grilla 5000x5000, 100 generaciones:
- 25M celdas × 100 generaciones = 2.5B actualizaciones
- Cada actualización: 9 lecturas + 1 escritura
- Total: ~25B accesos a memoria
```

**Impacto:** Ancho de banda de memoria se convierte en cuello de botella.

### 3. **Alocación de Memoria**

**Problema:** Múltiples `malloc()` para cada fila de la grilla.

**Mejora futura:** Alocación contigua en un solo bloque.

### 4. **Doble Buffer**

**Trade-off:** Consume 2× memoria pero elimina condiciones de carrera.
- Grilla 5000x5000: ~200MB total
- Necesario para corrección y paralelización futura

## 🔄 Preparación para Paralelización MPI

### Estrategia de Descomposición

**Descomposición por Filas (Row-based Decomposition):**

```
Proceso 0: filas 0-999     (+ fila fantasma 1000)
Proceso 1: filas 1000-1999 (+ filas fantasma 999, 2000)
Proceso 2: filas 2000-2999 (+ fila fantasma 1999)
```

### Comunicación Necesaria

**Intercambio de Filas Fantasma:**
```c
// Pseudocódigo para versión MPI
MPI_Sendrecv(
    my_last_row,  to_rank+1,    // Enviar última fila hacia abajo
    ghost_row_top, from_rank-1   // Recibir fila fantasma superior
);
```

### Funciones ya Modulares

El código está diseñado pensando en MPI:

1. ✅ `update_cell()` - Independiente, puede ejecutarse en subgrilla
2. ✅ `count_neighbors()` - Solo necesita vecinos inmediatos
3. ✅ `evolve_generation()` - Estructura clara para dividir trabajo

### Siguientes Pasos para MPI

1. Dividir grilla entre procesos
2. Implementar comunicación de filas fantasma
3. Sincronizar generaciones
4. Recolectar resultados en proceso root

## 📈 Resultados Esperados (Benchmarks de Referencia)

**Sistema de prueba:** Intel Core i7 (4 cores), 16GB RAM

| Grilla | Generaciones | Tiempo (seg) | Memoria (MB) | Celdas/seg |
|--------|--------------|--------------|--------------|------------|
| 500×500 | 100 | ~0.5 | 5 | 50M |
| 1000×1000 | 100 | ~2.0 | 19 | 50M |
| 2000×2000 | 100 | ~12.5 | 61 | 32M |
| 5000×5000 | 100 | ~120 | 381 | 21M |

**Observaciones:**
- Degradación de rendimiento con grillas grandes → cache misses
- Escalabilidad sub-lineal esperada
- Speedup esperado con MPI (4 procesos): 3.0-3.5×

## 🔧 Optimizaciones Aplicadas

### Banderas de Compilación

```bash
-O3              # Optimización agresiva
-march=native    # Instrucciones específicas del CPU (AVX, SSE)
-mtune=native    # Ajustes de scheduling para CPU actual
-funroll-loops   # Desenrollado de loops
-flto            # Link-Time Optimization
```

### Optimizaciones en el Código

1. **Doble buffer** - Evita copias completas de la grilla
2. **Frontera toroidal** - Aritmética modular simple
3. **`calloc` en lugar de `malloc`** - Inicialización directa a 0
4. **Swap de punteros** - O(1) en lugar de O(n²)

## 🐛 Debugging y Troubleshooting

### Compilar con símbolos de debug

```bash
make debug
gdb ./conway_life_debug
```

### Comandos útiles de GDB

```bash
(gdb) break evolve_generation
(gdb) run 100 100 10 0 0 0.3 random
(gdb) print grid->rows
(gdb) print grid->current[5][5]
```

### Verificar memory leaks

```bash
make memcheck
```

### Problemas comunes

**Segmentation fault:**
- Verificar dimensiones de grilla
- Revisar límites de arrays
- Ejecutar con Valgrind

**Rendimiento degradado:**
- Verificar optimizaciones: `gcc -Q --help=optimizers`
- Comprobar swap: `free -h`
- Revisar cache misses: `make perf-cache`

## 📚 Referencias

- [Conway's Game of Life - Wikipedia](https://en.wikipedia.org/wiki/Conway%27s_Game_of_Life)
- [Optimización de Loops en C](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)
- [Perf Tools Tutorial](https://perf.wiki.kernel.org/index.php/Tutorial)
- [MPI Tutorial](https://mpitutorial.com/)



---

**Autor:** cmep + ia  
**Fecha:** Febrero 2026  
**Lenguaje:** C (C99)  
**Plataforma:** Fedora Linux, GCC
