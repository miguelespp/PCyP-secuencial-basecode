/*
 * JUEGO DE LA VIDA DE CONWAY - VERSION SECUENCIAL OPTIMIZADA PARA HPC
 * ====================================================================
 * Universidad - Proyecto de Computación de Alto Rendimiento
 * Autor: Sistema de desarrollo
 * Fecha: Febrero 2026
 * 
 * DESCRIPCION:
 * Implementación base secuencial del autómata celular de Conway
 * diseñada para ser paralelizada posteriormente con MPI.
 * 
 * CARACTERISTICAS:
 * - Asignación dinámica de memoria para grillas grandes
 * - Sistema de doble buffer para evitar condiciones de carrera
 * - Medición precisa de tiempo (microsegundos)
 * - Exportación CSV para análisis posterior
 * - Código modular preparado para paralelización
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

// ============================================================================
// DEFINICIONES Y ESTRUCTURAS
// ============================================================================

typedef struct {
    int rows;           // Filas de la grilla
    int cols;           // Columnas de la grilla
    int **current;      // Buffer actual
    int **next;         // Buffer siguiente (doble buffer)
    size_t memory_used; // Memoria utilizada en bytes
} Grid;

typedef struct {
    double total_time;      // Tiempo total en segundos
    long iterations;        // Número de iteraciones ejecutadas
    size_t memory_mb;       // Memoria utilizada en MB
} PerformanceMetrics;

// ============================================================================
// PROTOTIPOS DE FUNCIONES
// ============================================================================

Grid* create_grid(int rows, int cols);
void free_grid(Grid *grid);
void initialize_grid_random(Grid *grid, double density);
void initialize_grid_pattern(Grid *grid, const char *pattern);
int count_neighbors(Grid *grid, int row, int col);
void update_cell(Grid *grid, int row, int col);
void evolve_generation(Grid *grid);
void swap_buffers(Grid *grid);
void print_grid(Grid *grid);
void export_to_csv(Grid *grid, const char *filename);
PerformanceMetrics run_simulation(Grid *grid, int generations);
void print_metrics(PerformanceMetrics metrics);

// ============================================================================
// GESTION DE MEMORIA - CREACION Y LIBERACION DE GRILLA
// ============================================================================

/*
 * CUELLO DE BOTELLA POTENCIAL #1: Alocación de Memoria
 * ------------------------------------------------------
 * La alocación dinámica puede ser lenta para grillas muy grandes.
 * malloc() puede causar page faults si el sistema necesita asignar
 * páginas físicas de memoria. Para grillas de 5000x5000, estamos
 * hablando de ~200MB solo para las dos grillas.
 * 
 * POSIBLES MEJORAS:
 * - Usar alocación contigua (un solo malloc) en lugar de matriz de punteros
 * - Considerar huge pages para reducir TLB misses
 * - Pre-tocar la memoria (touch) para forzar alocación física anticipada
 */
Grid* create_grid(int rows, int cols) {
    Grid *grid = (Grid*)malloc(sizeof(Grid));
    if (!grid) {
        fprintf(stderr, "Error: No se pudo alocar memoria para la estructura Grid\n");
        exit(1);
    }
    
    grid->rows = rows;
    grid->cols = cols;
    
    // Alocar matriz de punteros para buffer actual
    grid->current = (int**)malloc(rows * sizeof(int*));
    if (!grid->current) {
        fprintf(stderr, "Error: No se pudo alocar memoria para current\n");
        free(grid);
        exit(1);
    }
    
    // Alocar cada fila del buffer actual
    for (int i = 0; i < rows; i++) {
        grid->current[i] = (int*)calloc(cols, sizeof(int));
        if (!grid->current[i]) {
            fprintf(stderr, "Error: No se pudo alocar memoria para fila %d\n", i);
            for (int j = 0; j < i; j++) free(grid->current[j]);
            free(grid->current);
            free(grid);
            exit(1);
        }
    }
    
    // Alocar matriz de punteros para buffer siguiente
    grid->next = (int**)malloc(rows * sizeof(int*));
    if (!grid->next) {
        fprintf(stderr, "Error: No se pudo alocar memoria para next\n");
        for (int i = 0; i < rows; i++) free(grid->current[i]);
        free(grid->current);
        free(grid);
        exit(1);
    }
    
    // Alocar cada fila del buffer siguiente
    for (int i = 0; i < rows; i++) {
        grid->next[i] = (int*)calloc(cols, sizeof(int));
        if (!grid->next[i]) {
            fprintf(stderr, "Error: No se pudo alocar memoria para next fila %d\n", i);
            for (int j = 0; j < i; j++) free(grid->next[j]);
            free(grid->next);
            for (int j = 0; j < rows; j++) free(grid->current[j]);
            free(grid->current);
            free(grid);
            exit(1);
        }
    }
    
    // Calcular memoria utilizada
    grid->memory_used = sizeof(Grid) + 
                        2 * rows * sizeof(int*) + 
                        2 * rows * cols * sizeof(int);
    
    return grid;
}

void free_grid(Grid *grid) {
    if (!grid) return;
    
    if (grid->current) {
        for (int i = 0; i < grid->rows; i++) {
            if (grid->current[i]) free(grid->current[i]);
        }
        free(grid->current);
    }
    
    if (grid->next) {
        for (int i = 0; i < grid->rows; i++) {
            if (grid->next[i]) free(grid->next[i]);
        }
        free(grid->next);
    }
    
    free(grid);
}

// ============================================================================
// INICIALIZACION DE GRILLA
// ============================================================================

/*
 * Inicializa la grilla con valores aleatorios
 * density: probabilidad de que una celda esté viva (0.0 - 1.0)
 */
void initialize_grid_random(Grid *grid, double density) {
    srand(time(NULL));
    for (int i = 0; i < grid->rows; i++) {
        for (int j = 0; j < grid->cols; j++) {
            double r = (double)rand() / RAND_MAX;
            grid->current[i][j] = (r < density) ? 1 : 0;
        }
    }
}

/*
 * Inicializa la grilla con patrones conocidos
 * Útil para testing y demostración
 */
void initialize_grid_pattern(Grid *grid, const char *pattern) {
    // Limpiar grilla
    for (int i = 0; i < grid->rows; i++) {
        for (int j = 0; j < grid->cols; j++) {
            grid->current[i][j] = 0;
        }
    }
    
    int center_row = grid->rows / 2;
    int center_col = grid->cols / 2;
    
    if (strcmp(pattern, "glider") == 0) {
        // Patrón Glider (se mueve diagonalmente)
        grid->current[center_row][center_col + 1] = 1;
        grid->current[center_row + 1][center_col + 2] = 1;
        grid->current[center_row + 2][center_col] = 1;
        grid->current[center_row + 2][center_col + 1] = 1;
        grid->current[center_row + 2][center_col + 2] = 1;
    } else if (strcmp(pattern, "blinker") == 0) {
        // Patrón Blinker (oscilador periodo 2)
        grid->current[center_row][center_col - 1] = 1;
        grid->current[center_row][center_col] = 1;
        grid->current[center_row][center_col + 1] = 1;
    } else if (strcmp(pattern, "toad") == 0) {
        // Patrón Toad (oscilador periodo 2)
        grid->current[center_row][center_col] = 1;
        grid->current[center_row][center_col + 1] = 1;
        grid->current[center_row][center_col + 2] = 1;
        grid->current[center_row + 1][center_col - 1] = 1;
        grid->current[center_row + 1][center_col] = 1;
        grid->current[center_row + 1][center_col + 1] = 1;
    } else {
        // Por defecto: patrón aleatorio
        initialize_grid_random(grid, 0.3);
    }
}

// ============================================================================
// LOGICA DEL JUEGO DE LA VIDA - NUCLEO COMPUTACIONAL
// ============================================================================

/*
 * CUELLO DE BOTELLA POTENCIAL #2: Cache Misses
 * ----------------------------------------------
 * Esta función accede a 8 celdas vecinas de forma no contigua en memoria.
 * Para grillas grandes, esto causa muchos cache misses, especialmente
 * al acceder a filas diferentes (strided access pattern).
 * 
 * PATRON DE ACCESO:
 * - Accesos verticales (±1 fila) pueden causar cache misses si las filas
 *   no caben en L1/L2 cache
 * - Para una fila de 5000 ints (20KB), varias filas no caben en L1 (32-64KB)
 * 
 * POSIBLES MEJORAS:
 * - Procesamiento por bloques (tiling/blocking) para mejorar localidad espacial
 * - Reorganizar el loop para mejor prefetching
 */
int count_neighbors(Grid *grid, int row, int col) {
    int count = 0;
    int rows = grid->rows;
    int cols = grid->cols;
    
    // Recorrer los 8 vecinos (arriba, abajo, izq, der, y diagonales)
    // Usar aritmética modular para condiciones de frontera toroidales
    for (int i = -1; i <= 1; i++) {
        for (int j = -1; j <= 1; j++) {
            if (i == 0 && j == 0) continue; // Saltar la celda central
            
            // Frontera toroidal (wrap-around)
            int neighbor_row = (row + i + rows) % rows;
            int neighbor_col = (col + j + cols) % cols;
            
            count += grid->current[neighbor_row][neighbor_col];
        }
    }
    
    return count;
}

/*
 * FUNCION MODULAR: Actualiza una celda individual
 * ------------------------------------------------
 * Esta función está separada para facilitar la paralelización con MPI.
 * En la versión MPI, cada proceso llamará a esta función solo para
 * su subgrilla asignada.
 * 
 * REGLAS DE CONWAY:
 * 1. Celda viva con 2-3 vecinos vivos -> sobrevive
 * 2. Celda muerta con exactamente 3 vecinos vivos -> nace
 * 3. Cualquier otro caso -> muere o permanece muerta
 */
void update_cell(Grid *grid, int row, int col) {
    int neighbors = count_neighbors(grid, row, col);
    int current_state = grid->current[row][col];
    
    if (current_state == 1) {
        // Celda viva
        grid->next[row][col] = (neighbors == 2 || neighbors == 3) ? 1 : 0;
    } else {
        // Celda muerta
        grid->next[row][col] = (neighbors == 3) ? 1 : 0;
    }
}

/*
 * CUELLO DE BOTELLA POTENCIAL #3: Patrón de Acceso a Memoria
 * -----------------------------------------------------------
 * Este doble loop recorre toda la grilla en orden row-major.
 * Para grillas grandes (5000x5000 = 25M celdas), cada iteración:
 * - Lee 9 celdas (1 central + 8 vecinos) del buffer current
 * - Escribe 1 celda en el buffer next
 * 
 * PROBLEMA: False sharing potencial en versión paralela
 * Cuando se paralelice con MPI, si dos procesos trabajan en filas
 * adyacentes, pueden compartir líneas de cache causando invalidaciones.
 * 
 * CARACTERISTICAS DE RENDIMIENTO:
 * - Para 5000x5000: 25M llamadas a count_neighbors
 * - Cada count_neighbors: 8 lecturas no contiguas
 * - Total: ~200M accesos a memoria por generación
 * - Con 100 generaciones: ~20B accesos a memoria
 */
void evolve_generation(Grid *grid) {
    // Recorrer todas las celdas y calcular el siguiente estado
    for (int i = 0; i < grid->rows; i++) {
        for (int j = 0; j < grid->cols; j++) {
            update_cell(grid, i, j);
        }
    }
    
    // Intercambiar buffers para la siguiente iteración
    swap_buffers(grid);
}

/*
 * Intercambia los punteros de los buffers
 * Operación O(1) muy eficiente - evita copiar toda la grilla
 */
void swap_buffers(Grid *grid) {
    int **temp = grid->current;
    grid->current = grid->next;
    grid->next = temp;
}

// ============================================================================
// VISUALIZACION Y EXPORTACION
// ============================================================================

/*
 * Imprime la grilla en consola (solo para grillas pequeñas)
 */
void print_grid(Grid *grid) {
    printf("\n");
    for (int i = 0; i < grid->rows; i++) {
        for (int j = 0; j < grid->cols; j++) {
            printf("%c ", grid->current[i][j] ? '#' : '.');
        }
        printf("\n");
    }
    printf("\n");
}

/*
 * CUELLO DE BOTELLA POTENCIAL #4: I/O de Archivos
 * ------------------------------------------------
 * Para grillas grandes (5000x5000), escribir a CSV puede ser lento:
 * - 25M celdas = ~50MB de datos textuales
 * - I/O síncrono puede bloquear por segundos
 * 
 * NOTA: En análisis de rendimiento, excluir el tiempo de I/O
 * del tiempo de cómputo principal.
 */
void export_to_csv(Grid *grid, const char *filename) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        fprintf(stderr, "Error: No se pudo abrir archivo %s para escritura\n", filename);
        return;
    }
    
    // Escribir cabecera (opcional, comentar si no se necesita)
    // fprintf(file, "row,col,value\n");
    
    // Escribir datos en formato CSV
    for (int i = 0; i < grid->rows; i++) {
        for (int j = 0; j < grid->cols; j++) {
            fprintf(file, "%d", grid->current[i][j]);
            if (j < grid->cols - 1) fprintf(file, ",");
        }
        fprintf(file, "\n");
    }
    
    fclose(file);
    printf("Grilla exportada a: %s\n", filename);
}

// ============================================================================
// MEDICION DE RENDIMIENTO
// ============================================================================

/*
 * Ejecuta la simulación y mide el rendimiento
 * Usa clock_gettime con CLOCK_MONOTONIC para medición precisa
 * 
 * CLOCK_MONOTONIC: Tiempo monotónico que no se ve afectado por ajustes
 * del reloj del sistema (NTP, cambios manuales, etc.)
 * Precisión: nanosegundos (1e-9 segundos)
 */
PerformanceMetrics run_simulation(Grid *grid, int generations) {
    struct timespec start, end;
    PerformanceMetrics metrics;
    
    // Iniciar temporizador
    clock_gettime(CLOCK_MONOTONIC, &start);
    
    // Ejecutar generaciones
    for (int gen = 0; gen < generations; gen++) {
        evolve_generation(grid);
        
        // Imprimir progreso cada 10% (solo para grillas pequeñas)
        if (grid->rows <= 100 && (gen + 1) % (generations / 10) == 0) {
            printf("Progreso: %d/%d generaciones completadas\n", gen + 1, generations);
        }
    }
    
    // Detener temporizador
    clock_gettime(CLOCK_MONOTONIC, &end);
    
    // Calcular tiempo transcurrido en segundos
    double elapsed = (end.tv_sec - start.tv_sec) + 
                     (end.tv_nsec - start.tv_nsec) / 1e9;
    
    // Llenar métricas
    metrics.total_time = elapsed;
    metrics.iterations = generations;
    metrics.memory_mb = grid->memory_used / (1024 * 1024);
    
    return metrics;
}

void print_metrics(PerformanceMetrics metrics) {
    printf("\n");
    printf("========================================\n");
    printf("  METRICAS DE RENDIMIENTO\n");
    printf("========================================\n");
    printf("Iteraciones:           %ld\n", metrics.iterations);
    printf("Tiempo total:          %.6f segundos\n", metrics.total_time);
    printf("Tiempo por iteración:  %.6f segundos\n", 
           metrics.total_time / metrics.iterations);
    printf("Memoria utilizada:     %zu MB\n", metrics.memory_mb);
    printf("========================================\n");
}

// ============================================================================
// FUNCION PRINCIPAL
// ============================================================================

int main(int argc, char *argv[]) {
    // Parámetros por defecto
    int rows = 100;
    int cols = 100;
    int generations = 100;
    int export_csv = 0;
    int show_grid = 0;
    double density = 0.3;
    char pattern[50] = "random";
    
    // Procesamiento simple de argumentos de línea de comandos
    printf("\n");
    printf("╔════════════════════════════════════════════════════════╗\n");
    printf("║   JUEGO DE LA VIDA DE CONWAY - VERSION SECUENCIAL     ║\n");
    printf("║   Implementación Optimizada para HPC                  ║\n");
    printf("╚════════════════════════════════════════════════════════╝\n");
    printf("\n");
    
    // Parseo básico de argumentos
    if (argc > 1) rows = atoi(argv[1]);
    if (argc > 2) cols = atoi(argv[2]);
    if (argc > 3) generations = atoi(argv[3]);
    if (argc > 4) export_csv = atoi(argv[4]);
    if (argc > 5) show_grid = atoi(argv[5]);
    if (argc > 6) density = atof(argv[6]);
    if (argc > 7) strncpy(pattern, argv[7], sizeof(pattern) - 1);
    
    // Validación de parámetros
    if (rows <= 0 || cols <= 0 || generations <= 0) {
        fprintf(stderr, "Error: Parámetros inválidos\n");
        fprintf(stderr, "Uso: %s [filas] [columnas] [generaciones] [export_csv] [show_grid] [density] [pattern]\n", argv[0]);
        fprintf(stderr, "Ejemplo: %s 2000 2000 100 1 0 0.3 random\n", argv[0]);
        return 1;
    }
    
    printf("Configuración:\n");
    printf("  Dimensiones: %d x %d\n", rows, cols);
    printf("  Generaciones: %d\n", generations);
    printf("  Patrón inicial: %s\n", strcmp(pattern, "random") == 0 ? "aleatorio" : pattern);
    if (strcmp(pattern, "random") == 0) {
        printf("  Densidad: %.2f\n", density);
    }
    printf("\n");
    
    // Crear grilla
    printf("Inicializando grilla...\n");
    Grid *grid = create_grid(rows, cols);
    printf("Memoria alocada: %zu MB\n", grid->memory_used / (1024 * 1024));
    
    // Inicializar grilla
    if (strcmp(pattern, "random") == 0) {
        initialize_grid_random(grid, density);
    } else {
        initialize_grid_pattern(grid, pattern);
    }
    
    // Mostrar estado inicial si es una grilla pequeña
    if (show_grid && rows <= 50 && cols <= 50) {
        printf("\nEstado inicial:");
        print_grid(grid);
    }
    
    // Ejecutar simulación
    printf("\nEjecutando simulación...\n");
    PerformanceMetrics metrics = run_simulation(grid, generations);
    
    // Mostrar estado final si es una grilla pequeña
    if (show_grid && rows <= 50 && cols <= 50) {
        printf("\nEstado final:");
        print_grid(grid);
    }
    
    // Exportar a CSV si se solicita
    if (export_csv) {
        char filename[100];
        snprintf(filename, sizeof(filename), "output_%dx%d_gen%d.csv", 
                 rows, cols, generations);
        printf("\nExportando resultado...\n");
        export_to_csv(grid, filename);
    }
    
    // Imprimir métricas
    print_metrics(metrics);
    
    // Análisis de rendimiento
    printf("\n");
    printf("========================================\n");
    printf("  ANALISIS DE RENDIMIENTO\n");
    printf("========================================\n");
    long long total_cells = (long long)rows * cols;
    long long total_ops = total_cells * generations;
    double cells_per_sec = total_ops / metrics.total_time;
    double gflops = (total_ops * 9) / (metrics.total_time * 1e9); // ~9 ops por celda
    
    printf("Celdas totales:        %lld\n", total_cells);
    printf("Operaciones totales:   %lld\n", total_ops);
    printf("Celdas/segundo:        %.2f M\n", cells_per_sec / 1e6);
    printf("GFLOPS estimado:       %.4f\n", gflops);
    printf("========================================\n");
    
    // Recomendaciones
    printf("\n");
    printf("RECOMENDACIONES PARA ANALISIS:\n");
    printf("- Para perfilamiento usa: perf stat -d ./conway_life\n");
    printf("- Para cache analysis: valgrind --tool=cachegrind ./conway_life\n");
    printf("- Para memory leaks: valgrind --leak-check=full ./conway_life\n");
    printf("\n");
    
    // Liberar memoria
    free_grid(grid);
    
    return 0;
}

/*
 * ============================================================================
 * RESUMEN DE CUELLOS DE BOTELLA IDENTIFICADOS
 * ============================================================================
 * 
 * 1. ALOCACION DE MEMORIA (create_grid)
 *    - Múltiples llamadas a malloc/calloc
 *    - Page faults para grillas grandes
 *    - Fragmentación potencial
 * 
 * 2. CACHE MISSES (count_neighbors)
 *    - Accesos no contiguos a memoria
 *    - Patrón strided (saltos entre filas)
 *    - Para 5000x5000: filas de 20KB cada una
 *    - L1 cache típica: 32-64KB (solo 2-3 filas)
 * 
 * 3. PATRON DE ACCESO (evolve_generation)
 *    - 200M+ accesos a memoria por generación
 *    - Doble buffer consume 2x memoria
 *    - False sharing potencial en versión paralela
 * 
 * 4. I/O DE ARCHIVOS (export_to_csv)
 *    - Escritura síncrona bloqueante
 *    - Para 5000x5000: ~50MB de datos
 *    - No afecta tiempo de cómputo si se mide por separado
 * 
 * ============================================================================
 * ESTRATEGIAS DE PARALELIZACION CON MPI (FUTURO)
 * ============================================================================
 * 
 * 1. DESCOMPOSICION POR FILAS
 *    - Dividir grilla horizontalmente entre procesos
 *    - Cada proceso maneja un subconjunto de filas
 *    - Comunicación necesaria: filas fantasma (ghost rows)
 * 
 * 2. COMUNICACION
 *    - MPI_Sendrecv para intercambiar filas de frontera
 *    - Usar tipos de datos derivados (MPI_Type_vector)
 *    - Considerar comunicación no bloqueante (MPI_Isend/Irecv)
 * 
 * 3. BALANCEO DE CARGA
 *    - Distribución uniforme de filas
 *    - Proceso 0 puede manejar I/O y visualización
 * 
 * 4. REDUCCION
 *    - MPI_Reduce para estadísticas globales
 *    - Contar población total, detectar convergencia
 * 
 * ============================================================================
 */
