# Interfaz Qt - Placa de Inducción 3 Fogones

Interfaz gráfica Qt para simular una placa de inducción con 3 fogones independientes.

## Características

### Por cada fogón (3 fogones):
- **Botones de control**: `+`, `-`, `P`
- **Display de 7 segmentos**: Muestra valores 0-9, E, P, L
- **Indicador de potencia**: Círculo rojo/gris (activo/inactivo)
- **Sensor de olla**: Checkbox con enclavamiento (simula presencia de olla)

### Panel de control:
- **Temporizador**: 2 displays de 7 segmentos (decenas y unidades)
- **LEDs de timer**: 3 LEDs rojos (uno por fogón)
- **Botones de control**: ON, TEMP (⏱), BLOQ (🔒)

## Comunicación

La interfaz se comunica con una FSM (Finite State Machine) externa mediante colas de mensajes POSIX:
- `/queue_interface_to_fsm`: Envío de eventos de botones y sensores
- `/queue_fsm_to_interface`: Recepción de comandos de display y LEDs

### Protocolo de mensajes

**ButtonMessage** (Interfaz → FSM):
- 15 tipos de botones (9 de fogones + 3 de control + 3 sensores de olla)
- Estado: 0 (liberado) o 1 (presionado)
- Timestamp en milisegundos

**DisplayMessage** (FSM → Interfaz):
- `display_id`: 
  - 1-3: Displays de fogones
  - 10-11: Timer (decenas, unidades)
  - 20-22: Indicadores de potencia
  - 30-32: LEDs de timer
- `segments`: Patrón de 7 segmentos o estado on/off

## Compilación

### Requisitos
- CMake >= 3.21
- Qt6 (Core, Gui, Widgets)
- Compilador C++20
- Sistema POSIX (Linux)

### Compilar

```bash
mkdir -p build
cd build
cmake ..
make
```

Para compilación con mensajes de depuración:

```bash
cmake -DVERBOSE=ON ..
make
```

### Ejecutar

```bash
./bin/InterfazQt_PlacaInduccion
```

## Estructura del proyecto

```
.
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp              # Punto de entrada
│   ├── mainwindow.h          # Definición de la ventana principal
│   ├── mainwindow.cpp        # Implementación de la interfaz
│   ├── messages.h            # Definición de protocolos de mensajes
│   ├── messages.cpp          # Serialización de mensajes
│   ├── posix_mqueue.h        # Wrapper de colas POSIX
│   └── posix_mqueue.cpp      # Implementación de colas
└── bin/                      # Ejecutables compilados
```

## Arquitectura

### Clases principales

- **MainWindow**: Ventana principal que gestiona toda la interfaz
- **LEDIndicator**: Widget reutilizable para LEDs pequeños (25-40px)
- **PowerIndicator**: Widget para indicadores circulares grandes (80px)

### Timers

- `sample_timer` (50ms): Muestreo de estado de botones
- `display_timer` (100ms): Procesamiento de mensajes desde FSM
- `pot_sensor_timer` (200ms): Envío periódico de estado de sensores de olla

## Notas de diseño

1. **Reutilización de código**: Basado en el proyecto `Interfaz_Qt_BombaTemp`, reutilizando:
   - Sistema de comunicación POSIX completo
   - Clase LEDIndicator (mejorada con tamaño configurable)
   - Estructura general de MainWindow

2. **Sensores de olla**: Implementados con `QCheckBox` con enclavamiento. El estado se envía periódicamente a la FSM.

3. **Displays de 7 segmentos**: Soportan patrones personalizados para 0-9, E, P, L mediante la tabla de segmentos.

4. **Escalabilidad**: Arquitectura preparada para añadir más fogones o elementos modificando únicamente constantes.

## Desarrollo futuro

- [ ] Crear FSM simulador adaptado a la placa de inducción
- [ ] Implementar animaciones de transición
- [ ] Añadir iconos personalizados para botones TEMP y BLOQ
- [ ] Soporte para modos de cocción predefinidos
- [ ] Histórico de eventos y logs

## Licencia

(Pendiente de definir)
