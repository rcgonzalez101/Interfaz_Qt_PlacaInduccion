# Layout de la Interfaz - Placa de Inducción 3 Fogones

## Vista General

```
┌─────────────────────────────────────────────────────────────────────┐
│         Interfaz Placa de Inducción - 3 Fogones                    │
├─────────────────────────────────────────────────────────────────────┤
│                                                                     │
│  ┌──────────────┐     ┌──────────────┐     ┌──────────────┐      │
│  │  FOGÓN 1     │     │  FOGÓN 2     │     │  FOGÓN 3     │      │
│  │              │     │              │     │              │      │
│  │     ⭕       │     │     ⭕       │     │     ⭕       │      │
│  │   (círculo)  │     │   (círculo)  │     │   (círculo)  │      │
│  │   potencia   │     │   potencia   │     │   potencia   │      │
│  │              │     │              │     │              │      │
│  │  ┌────────┐  │     │  ┌────────┐  │     │  ┌────────┐  │      │
│  │  │   0    │  │     │  │   0    │  │     │  │   0    │  │      │
│  │  └────────┘  │     │  └────────┘  │     │  └────────┘  │      │
│  │   Display    │     │   Display    │     │   Display    │      │
│  │              │     │              │     │              │      │
│  │  [+] [-] [P] │     │  [+] [-] [P] │     │  [+] [-] [P] │      │
│  │              │     │              │     │              │      │
│  │  ☑ Olla      │     │  ☑ Olla      │     │  ☑ Olla      │      │
│  │    presente  │     │    presente  │     │    presente  │      │
│  └──────────────┘     └──────────────┘     └──────────────┘      │
│                                                                     │
├─────────────────────────────────────────────────────────────────────┤
│                     PANEL DE CONTROL                                │
│                                                                     │
│  ┌──────────────────────────────────────────────────────────────┐  │
│  │  Temporizador                                                 │  │
│  │                                                               │  │
│  │    ┌──────┐ ┌──────┐          F1: 🔴                        │  │
│  │    │  0   │ │  0   │          F2: 🔴                        │  │
│  │    └──────┘ └──────┘          F3: 🔴                        │  │
│  │    (decenas) (unidades)        LEDs Timer                    │  │
│  └──────────────────────────────────────────────────────────────┘  │
│                                                                     │
│              ┌─────┐    ┌─────┐    ┌─────┐                        │
│              │ ON  │    │ ⏱  │    │ 🔒  │                        │
│              │     │    │TEMP │    │BLOQ │                        │
│              └─────┘    └─────┘    └─────┘                        │
│                                                                     │
└─────────────────────────────────────────────────────────────────────┘
```

## Detalles de Componentes

### Sección de Fogones (3 fogones idénticos)

Cada fogón contiene:

1. **Indicador de Potencia** (⭕)
   - Círculo grande (80x80 px)
   - Rojo brillante: Suministrando potencia
   - Gris oscuro: Sin potencia
   - Controlado por mensajes `display_id` 20, 21, 22

2. **Display de 7 Segmentos**
   - 1 dígito QLCDNumber
   - Muestra: 0-9, E, P, L
   - Altura mínima: 60px
   - Controlado por mensajes `display_id` 1, 2, 3

3. **Botones de Control**
   - `[+]`: Incrementar potencia
   - `[-]`: Decrementar potencia
   - `[P]`: Función P (boost/program)
   - Tamaño: 50x40 px cada uno

4. **Sensor de Olla** (☑)
   - QCheckBox con enclavamiento
   - Simula sensor de presencia de olla
   - Estado enviado cada 200ms a la FSM
   - Valores: 1 (olla presente) / 0 (sin olla)

### Panel de Control

#### Temporizador
- **Displays**: 2 dígitos de 7 segmentos (decenas y unidades)
  - Altura mínima: 70px
  - Controlados por `display_id` 10 y 11

- **LEDs de Timer**: 3 LEDs rojos (25px)
  - F1, F2, F3: Uno por cada fogón
  - Indican qué fogón tiene temporizador activo
  - Controlados por `display_id` 30, 31, 32

#### Botones de Control Global
- **ON**: Encendido general de la placa
- **⏱ TEMP**: Acceso a configuración de temporizador
- **🔒 BLOQ**: Bloqueo de seguridad (child lock)
- Tamaño: 100x50 px cada uno

## IDs de Mensajes

### ButtonMessage (Interfaz → FSM)

**ButtonID enum:**
```
Fogón 1:
- BTN_FOGON1_PLUS  = 0
- BTN_FOGON1_MINUS = 1
- BTN_FOGON1_P     = 2

Fogón 2:
- BTN_FOGON2_PLUS  = 3
- BTN_FOGON2_MINUS = 4
- BTN_FOGON2_P     = 5

Fogón 3:
- BTN_FOGON3_PLUS  = 6
- BTN_FOGON3_MINUS = 7
- BTN_FOGON3_P     = 8

Control:
- BTN_ON   = 9
- BTN_TEMP = 10
- BTN_BLOQ = 11

Sensores de olla:
- BTN_SENSOR_POT1 = 12
- BTN_SENSOR_POT2 = 13
- BTN_SENSOR_POT3 = 14
```

### DisplayMessage (FSM → Interfaz)

**display_id:**
```
Displays de fogones:
- 1: Display fogón 1
- 2: Display fogón 2
- 3: Display fogón 3

Displays de timer:
- 10: Timer decenas
- 11: Timer unidades

Indicadores de potencia:
- 20: Indicador fogón 1
- 21: Indicador fogón 2
- 22: Indicador fogón 3

LEDs de timer:
- 30: LED fogón 1
- 31: LED fogón 2
- 32: LED fogón 3
```

## Timers de Actualización

- **sample_timer**: 50ms - Muestreo de estado de botones
- **display_timer**: 100ms - Procesamiento de mensajes desde FSM
- **pot_sensor_timer**: 200ms - Envío de estado de sensores de olla

## Patrones de 7 Segmentos Soportados

```
Dígitos:
  0 = 0b00111111    5 = 0b01101101
  1 = 0b00000110    6 = 0b01111101
  2 = 0b01011011    7 = 0b00000111
  3 = 0b01001111    8 = 0b01111111
  4 = 0b01100110    9 = 0b01101111

Letras:
  E = 0b01111001
  P = 0b01110011
  L = 0b00111000
```

## Notas de Diseño

1. **Reutilización**: El diseño reutiliza al máximo el código del proyecto BombaTemp:
   - Sistema de colas POSIX completo
   - Clase LEDIndicator (mejorada)
   - Estructura de MainWindow

2. **Escalabilidad**: Fácil añadir más fogones modificando constantes y duplicando código de botones

3. **Comunicación**: Arquitectura desacoplada mediante colas de mensajes POSIX, permite FSM independiente

4. **Enclavamiento**: Los sensores de olla usan QCheckBox que mantiene su estado (enclavamiento)
