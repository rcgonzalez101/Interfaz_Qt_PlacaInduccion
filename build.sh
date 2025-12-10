#!/bin/bash

# Script de compilación para Interfaz Qt Placa Inducción
# Uso: ./build.sh [clean|verbose]

set -e  # Salir si hay error

PROJECT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
BUILD_DIR="$PROJECT_DIR/build"
BIN_DIR="$PROJECT_DIR/bin"

# Colores para output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${GREEN}=== Compilando Interfaz Qt Placa Inducción ===${NC}"

# Limpiar si se solicita
if [ "$1" == "clean" ]; then
    echo -e "${YELLOW}Limpiando build anterior...${NC}"
    rm -rf "$BUILD_DIR"
    rm -rf "$BIN_DIR"
fi

# Crear directorios
mkdir -p "$BUILD_DIR"
mkdir -p "$BIN_DIR"

# Entrar al directorio de build
cd "$BUILD_DIR"

# Configurar CMake
CMAKE_FLAGS=""
if [ "$1" == "verbose" ] || [ "$2" == "verbose" ]; then
    echo -e "${YELLOW}Modo VERBOSE activado${NC}"
    CMAKE_FLAGS="-DVERBOSE=ON"
fi

echo -e "${GREEN}Configurando proyecto con CMake...${NC}"
cmake $CMAKE_FLAGS -G "Unix Makefiles" ..

# Compilar
echo -e "${GREEN}Compilando...${NC}"
make -j$(nproc)

# Verificar si la compilación fue exitosa
if [ $? -eq 0 ]; then
    echo -e "${GREEN}✓ Compilación exitosa${NC}"
    echo -e "${GREEN}Ejecutable generado en: ${BIN_DIR}/InterfazQt_PlacaInduccion${NC}"
    echo ""
    echo -e "Para ejecutar:"
    echo -e "  ${YELLOW}./bin/InterfazQt_PlacaInduccion${NC}"
else
    echo -e "${RED}✗ Error en la compilación${NC}"
    exit 1
fi
