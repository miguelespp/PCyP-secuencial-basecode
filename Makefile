# Makefile para el Juego de la Vida de Conway - Versión Optimizada HPC
# ======================================================================

# Compilador
CC = gcc

# Banderas de optimización para HPC
# -O3: Máximo nivel de optimización
# -march=native: Optimiza para la arquitectura del CPU actual (AVX, SSE, etc.)
# -mtune=native: Ajusta el código para el procesador específico
# -ffast-math: Optimizaciones matemáticas agresivas (cuidado con precisión)
# -funroll-loops: Desenrolla loops para reducir overhead
# -flto: Link-Time Optimization (optimización en tiempo de enlace)
CFLAGS_RELEASE = -O3 -march=native -mtune=native -Wall -Wextra
CFLAGS_AGGRESSIVE = -O3 -march=native -mtune=native -ffast-math -funroll-loops -flto -Wall -Wextra

# Banderas para debugging y profiling
CFLAGS_DEBUG = -g -O0 -Wall -Wextra -DDEBUG
CFLAGS_PROFILE = -O2 -march=native -pg -g -Wall -Wextra

# Librerías necesarias
LDFLAGS = -lm -lrt

# Archivos
TARGET = conway_life
SOURCE = conway_life.c

# ======================================================================
# REGLAS DE COMPILACION
# ======================================================================

# Regla por defecto: compilación optimizada estándar
all: release

# Compilación optimizada (recomendada para producción)
release:
	@echo "Compilando versión RELEASE con optimización -O3..."
	$(CC) $(CFLAGS_RELEASE) $(SOURCE) -o $(TARGET) $(LDFLAGS)
	@echo "Compilación exitosa: ./$(TARGET)"
	@echo ""

# Compilación con optimizaciones agresivas
aggressive:
	@echo "Compilando versión AGGRESSIVE con optimizaciones máximas..."
	$(CC) $(CFLAGS_AGGRESSIVE) $(SOURCE) -o $(TARGET)_aggressive $(LDFLAGS)
	@echo "Compilación exitosa: ./$(TARGET)_aggressive"
	@echo ""

# Compilación para debugging
debug:
	@echo "Compilando versión DEBUG con símbolos de depuración..."
	$(CC) $(CFLAGS_DEBUG) $(SOURCE) -o $(TARGET)_debug $(LDFLAGS)
	@echo "Compilación exitosa: ./$(TARGET)_debug"
	@echo "Usar con gdb: gdb ./$(TARGET)_debug"
	@echo ""

# Compilación para profiling con gprof
profile:
	@echo "Compilando versión PROFILE para análisis de rendimiento..."
	$(CC) $(CFLAGS_PROFILE) $(SOURCE) -o $(TARGET)_profile $(LDFLAGS)
	@echo "Compilación exitosa: ./$(TARGET)_profile"
	@echo "Después de ejecutar, usar: gprof ./$(TARGET)_profile gmon.out > analysis.txt"
	@echo ""

# ======================================================================
# REGLAS DE EJECUCION - CASOS DE PRUEBA
# ======================================================================

# Prueba pequeña (con visualización)
test-small:
	@echo "Ejecutando prueba pequeña (20x20, 50 generaciones, con visualización)..."
	./$(TARGET) 20 20 50 0 1 0.3 random

# Prueba mediana (sin visualización)
test-medium:
	@echo "Ejecutando prueba mediana (500x500, 100 generaciones)..."
	./$(TARGET) 500 500 100 0 0 0.3 random

# Prueba grande (benchmark)
test-large:
	@echo "Ejecutando prueba grande (2000x2000, 100 generaciones)..."
	./$(TARGET) 2000 2000 100 0 0 0.3 random

# Prueba muy grande (stress test)
test-xlarge:
	@echo "Ejecutando prueba muy grande (5000x5000, 100 generaciones)..."
	./$(TARGET) 5000 5000 100 0 0 0.3 random

# Prueba con exportación CSV
test-export:
	@echo "Ejecutando prueba con exportación CSV (1000x1000)..."
	./$(TARGET) 1000 1000 50 1 0 0.3 random

# Prueba con patrón Glider
test-glider:
	@echo "Ejecutando prueba con patrón Glider (50x50, 100 gen)..."
	./$(TARGET) 50 50 100 0 1 0.3 glider

# ======================================================================
# ANALISIS DE RENDIMIENTO
# ======================================================================

# Análisis con perf (estadísticas de CPU)
perf-stat:
	@echo "Ejecutando análisis con perf stat (1000x1000)..."
	perf stat -d ./$(TARGET) 1000 1000 100 0 0 0.3 random

# Análisis detallado de cache con perf
perf-cache:
	@echo "Ejecutando análisis de cache con perf..."
	perf stat -e cache-references,cache-misses,L1-dcache-loads,L1-dcache-load-misses \
		./$(TARGET) 1000 1000 100 0 0 0.3 random

# Análisis de cache con cachegrind (Valgrind)
cachegrind:
	@echo "Compilando versión para cachegrind..."
	$(CC) -O2 -g $(SOURCE) -o $(TARGET)_cachegrind $(LDFLAGS)
	@echo "Ejecutando cachegrind (puede tardar varios minutos)..."
	valgrind --tool=cachegrind --cachegrind-out-file=cachegrind.out \
		./$(TARGET)_cachegrind 500 500 10 0 0 0.3 random
	@echo "Análisis completado. Ver resultados con: cg_annotate cachegrind.out"

# Detección de memory leaks
memcheck:
	@echo "Ejecutando Valgrind memcheck..."
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
		./$(TARGET) 100 100 10 0 0 0.3 random

# Profiling con gprof
gprof-analysis: profile
	@echo "Ejecutando programa con profiling..."
	./$(TARGET)_profile 1000 1000 100 0 0 0.3 random
	@echo "Generando reporte de profiling..."
	gprof ./$(TARGET)_profile gmon.out > gprof_analysis.txt
	@echo "Reporte generado en: gprof_analysis.txt"

# ======================================================================
# UTILIDADES
# ======================================================================

# Limpiar archivos compilados
clean:
	@echo "Limpiando archivos compilados..."
	rm -f $(TARGET) $(TARGET)_aggressive $(TARGET)_debug $(TARGET)_profile $(TARGET)_cachegrind
	rm -f *.o *.out *.csv gmon.out cachegrind.out* gprof_analysis.txt
	@echo "Limpieza completada."

# Mostrar información del sistema
sysinfo:
	@echo "========================================"
	@echo "  INFORMACION DEL SISTEMA"
	@echo "========================================"
	@echo "CPU:"
	@lscpu | grep "Model name"
	@lscpu | grep "CPU(s):"
	@lscpu | grep "Thread(s) per core"
	@lscpu | grep "Core(s) per socket"
	@lscpu | grep "L1d cache"
	@lscpu | grep "L1i cache"
	@lscpu | grep "L2 cache"
	@lscpu | grep "L3 cache"
	@echo ""
	@echo "Memoria:"
	@free -h | grep "Mem:"
	@echo ""
	@echo "Compilador:"
	@$(CC) --version | head -n 1
	@echo "========================================"

# Benchmarks completos
benchmark: release
	@echo "========================================"
	@echo "  SUITE DE BENCHMARKS"
	@echo "========================================"
	@echo ""
	@echo "[1/5] Benchmark: 500x500, 100 generaciones"
	@./$(TARGET) 500 500 100 0 0 0.3 random | grep "Tiempo total"
	@echo ""
	@echo "[2/5] Benchmark: 1000x1000, 100 generaciones"
	@./$(TARGET) 1000 1000 100 0 0 0.3 random | grep "Tiempo total"
	@echo ""
	@echo "[3/5] Benchmark: 2000x2000, 100 generaciones"
	@./$(TARGET) 2000 2000 100 0 0 0.3 random | grep "Tiempo total"
	@echo ""
	@echo "[4/5] Benchmark: 3000x3000, 100 generaciones"
	@./$(TARGET) 3000 3000 100 0 0 0.3 random | grep "Tiempo total"
	@echo ""
	@echo "[5/5] Benchmark: 5000x5000, 50 generaciones"
	@./$(TARGET) 5000 5000 50 0 0 0.3 random | grep "Tiempo total"
	@echo ""
	@echo "Benchmarks completados."

# Ayuda
help:
	@echo "========================================"
	@echo "  JUEGO DE LA VIDA - MAKEFILE"
	@echo "========================================"
	@echo ""
	@echo "COMPILACION:"
	@echo "  make              - Compilación optimizada (por defecto)"
	@echo "  make release      - Compilación con -O3 -march=native"
	@echo "  make aggressive   - Compilación con optimizaciones máximas"
	@echo "  make debug        - Compilación con símbolos de debug"
	@echo "  make profile      - Compilación para profiling"
	@echo ""
	@echo "PRUEBAS:"
	@echo "  make test-small   - Prueba 20x20 con visualización"
	@echo "  make test-medium  - Prueba 500x500"
	@echo "  make test-large   - Prueba 2000x2000"
	@echo "  make test-xlarge  - Prueba 5000x5000 (stress test)"
	@echo "  make test-export  - Prueba con exportación CSV"
	@echo "  make test-glider  - Prueba con patrón Glider"
	@echo ""
	@echo "ANALISIS DE RENDIMIENTO:"
	@echo "  make perf-stat    - Estadísticas de CPU con perf"
	@echo "  make perf-cache   - Análisis de cache con perf"
	@echo "  make cachegrind   - Análisis detallado de cache"
	@echo "  make memcheck     - Detección de memory leaks"
	@echo "  make gprof-analysis - Profiling con gprof"
	@echo "  make benchmark    - Suite completa de benchmarks"
	@echo ""
	@echo "UTILIDADES:"
	@echo "  make clean        - Limpiar archivos compilados"
	@echo "  make sysinfo      - Información del sistema"
	@echo "  make help         - Mostrar esta ayuda"
	@echo ""
	@echo "USO MANUAL:"
	@echo "  ./conway_life [filas] [cols] [gen] [csv] [show] [density] [pattern]"
	@echo ""
	@echo "EJEMPLOS:"
	@echo "  ./conway_life 100 100 50 0 1 0.3 random"
	@echo "  ./conway_life 2000 2000 100 1 0 0.25 random"
	@echo "  ./conway_life 50 50 100 0 1 0.3 glider"
	@echo "========================================"

.PHONY: all release aggressive debug profile test-small test-medium test-large \
        test-xlarge test-export test-glider perf-stat perf-cache cachegrind \
        memcheck gprof-analysis clean sysinfo benchmark help
