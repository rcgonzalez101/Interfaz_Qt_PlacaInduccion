# Tutorial: Integración de la FSM con el Interfaz Gráfico Qt

## Índice
1. [Filosofía del Interfaz](#filosofía-del-interfaz)
2. [Diseño del Interfaz para Cada Elemento](#diseño-del-interfaz-para-cada-elemento)
3. [Protocolo de Mensajes](#protocolo-de-mensajes)
4. [Uso de las Librerías](#uso-de-las-librerías)
5. [Implementación en la FSM](#implementación-en-la-fsm)

---

## Filosofía del Interfaz

### Concepto: Mock Gráfico del Hardware Real

El interfaz gráfico Qt actúa como un **simulador visual del hardware** que la placa de inducción controlaría en la realidad. En lugar de interactuar con componentes electrónicos reales (displays de 7 segmentos, LEDs, pulsadores en GPIO), la máquina de estados se comunica con un proceso Qt que representa gráficamente esos elementos.

#### Analogía con GPIO Real

En un sistema embebido típico, la FSM interactuaría con el hardware mediante:

- **Entradas digitales (GPIO de lectura):**
  - Pulsadores: leen el nivel lógico (HIGH/LOW) en los pines
  - Sensores: generan eventos de flanco ascendente/descendente

- **Salidas digitales (GPIO de escritura):**
  - LEDs: establecen nivel HIGH (encendido) o LOW (apagado)
  - Displays: envían patrones de 7 segmentos al controlador

- **Modelos de comunicación:**
  - **Polling:** Lectura periódica del estado (ej: cada 50ms)
  - **Interrupciones:** Eventos generados por cambios de flanco

### Implementación con Colas POSIX

En este proyecto, reemplazamos el hardware con comunicación inter-proceso:

```
┌─────────────────────┐                    ┌──────────────────────┐
│  Interfaz Qt        │                    │  Proceso FSM         │
│  (Simulador Visual) │◄──────────────────►│  (Máquina Estados)   │
│                     │  Colas POSIX       │                      │
│ • Pulsadores        │  mqueue            │ • Lógica             │
│ • Displays          │                    │ • Observador         │
│ • LEDs              │                    │ • Thread receptor    │
│ • Sensores          │                    │                      │
└─────────────────────┘                    └──────────────────────┘
   ↑ Entrada de Usuario              ↓ Salida de Control
```

**Ventajas:**
- Desarrollo y testing sin hardware real
- Visualización clara del comportamiento
- Facilita debugging de la lógica de control
- Los protocolos de mensaje simulan exactamente los que usaría en hardware real

---

## Diseño del Interfaz para Cada Elemento

### 1. Pulsadores (Botones)

#### Función: Entrada de eventos al usuario

**Comportamiento en el Interfaz:**
- El usuario hace clic en un botón Qt
- Se genera un mensaje `ButtonMessage` con:
  - `button_id`: identificador único del botón
  - `state`: 0 (liberado) o 1 (presionado)
  - `timestamp_ms`: momento exacto del evento

**Lógica:**
```
Usuario clickea botón [+] Fogón 1
        ↓
InterfazQt detecta evento Qt SIGNAL
        ↓
Crea ButtonMessage (BTN_FOGON1_PLUS, state=1, timestamp)
        ↓
Serializa a 10 bytes
        ↓
Envía a cola "/queue_interface_to_fsm"
        ↓
FSM recibe y procesa evento
```

**Equivalencia GPIO:** Similar a leer un pin digital mediante polling. Cada clic simula un flanco de subida (press) y potencialmente una bajada (release) en un GPIO de entrada.

### 2. Sensores de Olla

#### Función: Entrada de estado booleano

**Comportamiento:**
- `QCheckBox` representa la presencia/ausencia de olla
- Se genera `ButtonMessage` con:
  - `button_id`: `BTN_SENSOR_POT1`, `BTN_SENSOR_POT2`, `BTN_SENSOR_POT3`
  - `state`: 0 (no hay olla) o 1 (hay olla)

**Muestreo Periódico:**
```
Timer cada 200ms
    ↓
Verifica checkbox de cada olla
    ↓
Compara con estado anterior
    ↓
Si cambió: crea y envía ButtonMessage
    ↓
FSM recibe evento de cambio
```

**Equivalencia GPIO:** Simulan un sensor booleano conectado a un GPIO, leído periódicamente mediante polling.

### 3. Displays de 7 Segmentos

#### Función: Salida de información (dígitos)

**Elementos del Interfaz:**
- Un `QLCDNumber` por dígito (en este proyecto: displays de fogones + timer)
- Cada display recibe actualizaciones mediante `DisplayMessage`

**Comportamiento:**
```
FSM decide mostrar valor "5" en display fogón 1
    ↓
Crea DisplayMessage (display_id=1, segments=0x6D)
    ↓
Envía a cola "/queue_fsm_to_interface"
    ↓
InterfazQt recibe y deserializa
    ↓
Extrae patrón 7-seg (0x6D = "5")
    ↓
Actualiza QLCDNumber con ese dígito
    ↓
Usuario ve el número en pantalla
```

**Tabla de Segmentos:**
```
Nomenclatura:        Mapeo de bits:
  aaa               bit 0 = a
 f   b              bit 1 = b
  ggg               bit 2 = c
 e   c              bit 3 = d
  ddd               bit 4 = e
                    bit 5 = f
                    bit 6 = g

Ejemplo: "5" = 0x6D = 0b01101101 = segmentos a,c,d,f,g
```

**Equivalencia GPIO:** Un display de 7 segmentos real tiene 7 pines de salida. Cada bit del `segments` controlaría un segmento (HIGH=encendido, LOW=apagado).

### 4. LEDs de Estado

#### Función: Indicador booleano (encendido/apagado)

**Elementos del Interfaz:**
- `LEDIndicator`: widget personalizado que dibuja un círculo de color

**Comportamiento:**
```
FSM quiere indicar "timer activo en fogón 1"
    ↓
Crea DisplayMessage (display_id=30, segments=1)
    ↓
Envía a cola "/queue_fsm_to_interface"
    ↓
InterfazQt recibe
    ↓
Interpreta segments=1 como "LED encendido"
    ↓
Cambia color del LEDIndicator (rojo brillante)
```

**Interpretación del Campo `segments`:**
- Para LEDs: `segments = 0` → apagado, `segments = 1` → encendido
- Representa un GPIO de salida digital

### 5. Indicadores de Potencia

#### Función: Salida booleana (potencia activa/inactiva)

**Similaridad con LEDs:**
- Misma lógica que LEDs
- Campo `segments` = 0 (apagado) o 1 (encendido)
- Diferencia visual: color o forma distinta en el interfaz

---

## Protocolo de Mensajes

### Estructura General

#### 1. ButtonMessage (Interfaz → FSM)

**Propósito:** Notificar eventos de entrada (botones, sensores)

**Serialización (10 bytes, little-endian):**
```cpp
struct ButtonMessage {
    uint8_t button_id;      // bytes 0
    uint8_t state;          // byte 1
    uint64_t timestamp_ms;  // bytes 2-9 (little-endian)
};
```

**Ejemplo de uso en código:**
```cpp
ButtonMessage msg;
msg.button_id = static_cast<uint8_t>(ButtonID::BTN_FOGON1_PLUS);
msg.state = 1;  // presionado
msg.timestamp_ms = getCurrentTimestampMs();

uint8_t buffer[BUTTON_MESSAGE_SIZE];
msg.serialize(buffer);
queue_to_fsm->send(buffer, sizeof(buffer), 0);
```

#### 2. DisplayMessage (FSM → Interfaz)

**Propósito:** Controlar displays, LEDs e indicadores

**Serialización (2 bytes, little-endian):**
```cpp
struct DisplayMessage {
    uint8_t display_id;  // byte 0
    uint8_t segments;    // byte 1
};
```

**Identificadores de Display:**
```
Display ID   Elemento                 Uso de segments
1-3          Display fogón 1-3        Bitmask 7-seg (0x00-0x7F)
10-11        Display timer (dec/uni)  Bitmask 7-seg
20-22        Power indicator 1-3      0=off, 1=on
30-32        Timer LED fogón 1-3      0=off, 1=on
```

**Ejemplo de uso:**
```cpp
DisplayMessage msg;
msg.display_id = 1;     // Display fogón 1
msg.segments = 0x3F;    // Patrón para "0"

uint8_t buffer[DISPLAY_MESSAGE_SIZE];
msg.serialize(buffer);
queue_to_fsm->send(buffer, sizeof(buffer), 0);
```

### Formato de Serialización: Little-Endian

**¿Por qué little-endian?**
- Estándar en la mayoría de procesadores x86/ARM
- Facilita portabilidad entre procesos en la misma máquina

**Ejemplo de serialización de timestamp:**
```cpp
uint64_t timestamp = 0x0102030405060708;

// Serialización little-endian:
buffer[2] = 0x08  // byte menos significativo
buffer[3] = 0x07
buffer[4] = 0x06
buffer[5] = 0x05
buffer[6] = 0x04
buffer[7] = 0x03
buffer[8] = 0x02
buffer[9] = 0x01  // byte más significativo
```

---

## Uso de las Librerías

### Librería: `posix_mqueue.h` / `posix_mqueue.cpp`

Wrapper C++ type-safe para colas POSIX mqueue.

#### Clase: `MessageQueue`

##### Constructor - Crear una Cola

```cpp
#include "posix_mqueue.h"

// Crear una cola nueva para enviar (interfaz → FSM)
MessageQueue queue_tx(
    "/queue_interface_to_fsm",           // nombre
    MessageQueue::Mode::WRITE_ONLY,      // solo escritura
    true,                                 // crear si no existe
    10,                                   // máximo 10 mensajes
    256                                   // tamaño máximo del mensaje
);

// Abrir una cola existente para leer (FSM ← interfaz)
MessageQueue queue_rx(
    "/queue_interface_to_fsm",           // nombre
    MessageQueue::Mode::READ_ONLY        // solo lectura
);
```

##### Enviar un Mensaje

```cpp
uint8_t buffer[BUTTON_MESSAGE_SIZE];
// ... llenar buffer con datos serializados ...

try {
    queue_to_fsm.send(buffer, sizeof(buffer), 0);
#ifdef VERBOSE
    std::cout << "Mensaje enviado" << std::endl;
#endif
} catch (const std::exception& e) {
#ifdef VERBOSE
    std::cerr << "Error: " << e.what() << std::endl;
#endif
}
```

**Parámetros:**
- `buffer`: datos a enviar
- `sizeof(buffer)`: número de bytes
- `0`: prioridad (POSIX mqueue, típicamente 0)

##### Recibir un Mensaje

```cpp
uint8_t buffer[BUTTON_MESSAGE_SIZE];
size_t bytes_received = 0;

try {
    bytes_received = queue_from_fsm.receive(buffer, sizeof(buffer));
    
    if (bytes_received > 0) {
        ButtonMessage msg;
        msg.deserialize(buffer);
        
        // Procesar mensaje
        procesarEventoFSM(msg.button_id, msg.state);
    }
} catch (const std::exception& e) {
    // La excepción indica error real, no ausencia de mensajes
#ifdef VERBOSE
    std::cerr << "Error recibiendo: " << e.what() << std::endl;
#endif
}
```

##### Métodos Disponibles

```cpp
// Abrir una cola existente
void open(const std::string& queue_name, Mode mode);

// Crear una cola nueva
void create(const std::string& queue_name, Mode mode, 
            unsigned int max_messages, size_t message_size);

// Enviar mensaje
void send(const uint8_t* data, size_t data_size, unsigned int priority);

// Recibir mensaje (no bloqueante)
size_t receive(uint8_t* buffer, size_t buffer_size);

// Cerrar la cola
void close();

// Consultar descriptor
mqd_t getDescriptor() const;

// Consultar nombre
const std::string& getQueueName() const;

// Eliminar (desenlazar) la cola del sistema
static void unlink(const std::string& queue_name);
```

### Librería: `messages.h` / `messages.cpp`

Define estructuras y protocolos de mensajes.

#### Enumeración: `ButtonID`

```cpp
enum class ButtonID : uint8_t {
    // Fogón 1
    BTN_FOGON1_PLUS = 0,
    BTN_FOGON1_MINUS = 1,
    BTN_FOGON1_P = 2,
    
    // Fogón 2
    BTN_FOGON2_PLUS = 3,
    BTN_FOGON2_MINUS = 4,
    BTN_FOGON2_P = 5,
    
    // Fogón 3
    BTN_FOGON3_PLUS = 6,
    BTN_FOGON3_MINUS = 7,
    BTN_FOGON3_P = 8,
    
    // Control
    BTN_ON = 9,
    BTN_TEMP = 10,
    BTN_BLOQ = 11,
    
    // Sensores
    BTN_SENSOR_POT1 = 12,
    BTN_SENSOR_POT2 = 13,
    BTN_SENSOR_POT3 = 14
};
```

#### Estructura: `ButtonMessage`

```cpp
struct ButtonMessage {
    uint8_t button_id;
    uint8_t state;
    uint64_t timestamp_ms;
    
    size_t serialize(uint8_t* buffer) const;
    size_t deserialize(const uint8_t* buffer);
};
```

**Métodos de Serialización:**
```cpp
// Convertir a bytes para enviar
ButtonMessage msg = { ButtonID::BTN_FOGON1_PLUS, 1, 12345 };
uint8_t buffer[BUTTON_MESSAGE_SIZE];
msg.serialize(buffer);

// Convertir desde bytes recibidos
ButtonMessage received_msg;
received_msg.deserialize(buffer);
```

#### Estructura: `DisplayMessage`

```cpp
struct DisplayMessage {
    uint8_t display_id;
    uint8_t segments;
    
    size_t serialize(uint8_t* buffer) const;
    size_t deserialize(const uint8_t* buffer);
};
```

#### Tabla: `SEGMENT_TABLE`

```cpp
extern const uint8_t SEGMENT_TABLE[16];
```

**Acceso:**
```cpp
uint8_t digit = 5;
uint8_t segments = SEGMENT_TABLE[digit];  // 0x6D para dígito 5
```

**Tabla completa:**
```
SEGMENT_TABLE[16] = {
    0x3F,  // 0
    0x06,  // 1
    0x5B,  // 2
    0x4F,  // 3
    0x66,  // 4
    0x6D,  // 5
    0x7D,  // 6
    0x07,  // 7
    0x7F,  // 8
    0x6F,  // 9
    0x77,  // A
    0x7C,  // b
    0x39,  // C
    0x5E,  // d
    0x79,  // E
    0x71   // F
};
```

---

## Implementación en la FSM

### Arquitectura Recomendada

```
┌─────────────────────────────────────────────────────┐
│                  Proceso FSM                        │
│                                                     │
│  ┌───────────────────────────────────────────────┐  │
│  │     Máquina de Estados (main thread)          │  │
│  │                                               │  │
│  │  • Lógica de control                          │  │
│  │  • Estados y transiciones                     │  │
│  │  • Observador (notifica cambios de estado)    │  │
│  └───────────────────────────────────────────────┘  │
│           ↑                              ↓           │
│         recibe                        envía          │
│       Observador.onStateChange()  DisplayMessage     │
│           │                            │            │
│  ┌────────┴─────────────────────────────┴────────┐  │
│  │    Thread Receptor de Mensajes                │  │
│  │                                               │  │
│  │  • Lee cola "/queue_interface_to_fsm"        │  │
│  │  • Deserializa ButtonMessage                 │  │
│  │  • Convierte a evento/comando de FSM         │  │
│  │  • Inyecta evento en la máquina               │  │
│  └───────────────────────────────────────────────┘  │
│           ↑                                          │
│         lee                                          │
│    ButtonMessage (colas POSIX)                      │
│                                                     │
└─────────────────────────────────────────────────────┘
         ↑                                    ↓
       lee                                  envía
   ButtonMessage                        DisplayMessage
         ↑                                    ↓
    ┌────────────────────────────────────────┐
    │   Interfaz Qt (Simulador Visual)       │
    └────────────────────────────────────────┘
```

### Paso 1: Patrón Observador

**Interfaz del Observador:**

```cpp
// observer.h
class FsmStateObserver {
public:
    virtual ~FsmStateObserver() = default;
    
    /**
     * Se llama cuando la máquina cambia de estado
     * @param new_state: nuevo estado
     * @param context: contexto/datos relevantes
     */
    virtual void onStateChanged(int new_state, const void* context) = 0;
    
    /**
     * Se llama cuando cambia un valor de salida (display, LED, etc)
     * @param output_id: identificador de salida
     * @param value: nuevo valor
     */
    virtual void onOutputChanged(int output_id, int value) = 0;
};
```

**Implementación del Observador en la FSM:**

```cpp
// fsm_observer.h
#include "observer.h"
#include "posix_mqueue.h"
#include "messages.h"

class FsmToInterfaceObserver : public FsmStateObserver {
private:
    std::unique_ptr<MessageQueue> queue_to_interface;
    
public:
    FsmToInterfaceObserver() {
        queue_to_interface = std::make_unique<MessageQueue>(
            "/queue_fsm_to_interface",
            MessageQueue::Mode::WRITE_ONLY,
            true,  // crear si no existe
            20,    // mensajes
            256    // tamaño
        );
    }
    
    void onStateChanged(int new_state, const void* context) override {
        // Lógica para notificar cambios de estado si es necesario
    }
    
    void onOutputChanged(int output_id, int value) override {
        try {
            DisplayMessage msg;
            msg.display_id = output_id;
            msg.segments = value;
            
            uint8_t buffer[DISPLAY_MESSAGE_SIZE];
            msg.serialize(buffer);
            
            queue_to_interface->send(buffer, sizeof(buffer), 0);
        } catch (const std::exception& e) {
            // Manejar error
        }
    }
};
```

### Paso 2: Thread Receptor de Mensajes

**Función del Thread:**

```cpp
// fsm_message_receiver.h
#include <thread>
#include <atomic>
#include "posix_mqueue.h"
#include "messages.h"

class FsmMessageReceiver {
private:
    std::unique_ptr<std::thread> receiver_thread;
    std::atomic<bool> running{false};
    std::unique_ptr<MessageQueue> queue_from_interface;
    
    // Callback para procesar eventos
    std::function<void(ButtonID, uint8_t)> event_handler;
    
    void threadMain() {
        uint8_t buffer[BUTTON_MESSAGE_SIZE];
        
        while (running) {
            try {
                size_t bytes = queue_from_interface->receive(buffer, sizeof(buffer));
                
                if (bytes == BUTTON_MESSAGE_SIZE) {
                    ButtonMessage msg;
                    msg.deserialize(buffer);
                    
                    // Procesar el evento
                    if (event_handler) {
                        event_handler(
                            static_cast<ButtonID>(msg.button_id),
                            msg.state
                        );
                    }
                }
            } catch (const std::exception& e) {
                // La cola está vacía (no bloqueante)
                // Dormir un poco para no consumir CPU
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
    }
    
public:
    FsmMessageReceiver() {
        queue_from_interface = std::make_unique<MessageQueue>(
            "/queue_interface_to_fsm",
            MessageQueue::Mode::READ_ONLY
        );
    }
    
    /**
     * Inicia el thread receptor
     * @param handler: función a llamar cuando llega un evento
     */
    void start(std::function<void(ButtonID, uint8_t)> handler) {
        event_handler = handler;
        running = true;
        receiver_thread = std::make_unique<std::thread>(
            &FsmMessageReceiver::threadMain, this
        );
    }
    
    /**
     * Detiene el thread receptor
     */
    void stop() {
        running = false;
        if (receiver_thread && receiver_thread->joinable()) {
            receiver_thread->join();
        }
    }
    
    ~FsmMessageReceiver() {
        stop();
    }
};
```

### Paso 3: Integración en la FSM

**Ejemplo de uso en main:**

```cpp
#include "fsm_observer.h"
#include "fsm_message_receiver.h"
#include "finite_state_machine.h"

int main() {
    // Crear la máquina de estados
    FiniteStateMachine fsm;
    
    // Crear el observador (que envía cambios a Qt)
    auto observer = std::make_unique<FsmToInterfaceObserver>();
    fsm.registerObserver(observer.get());
    
    // Crear receptor de mensajes (thread que escucha al Qt)
    FsmMessageReceiver receiver;
    
    // Handler de eventos: cuando llega un botón, inyectarlo en la FSM
    receiver.start([&fsm](ButtonID button_id, uint8_t state) {
        // Convertir ButtonID a evento de la máquina
        FsmEvent event = buttonIdToFsmEvent(button_id, state);
        fsm.processEvent(event);
    });
    
    // Loop principal de la máquina
    while (true) {
        fsm.update();  // Ejecutar un ciclo de la máquina
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    receiver.stop();
    return 0;
}
```

### Paso 4: Mapeo de Botones a Eventos FSM

**Función auxiliar:**

```cpp
FsmEvent buttonIdToFsmEvent(ButtonID button_id, uint8_t state) {
    switch (button_id) {
        // Fogón 1
        case ButtonID::BTN_FOGON1_PLUS:
            return state ? FsmEvent::FOGON1_UP_PRESSED : FsmEvent::FOGON1_UP_RELEASED;
        case ButtonID::BTN_FOGON1_MINUS:
            return state ? FsmEvent::FOGON1_DOWN_PRESSED : FsmEvent::FOGON1_DOWN_RELEASED;
        case ButtonID::BTN_FOGON1_P:
            return state ? FsmEvent::FOGON1_P_PRESSED : FsmEvent::FOGON1_P_RELEASED;
        
        // Similar para fogones 2 y 3...
        
        // Controles globales
        case ButtonID::BTN_ON:
            return state ? FsmEvent::POWER_ON : FsmEvent::POWER_OFF;
        case ButtonID::BTN_TEMP:
            return state ? FsmEvent::TIMER_PRESSED : FsmEvent::TIMER_RELEASED;
        case ButtonID::BTN_BLOQ:
            return state ? FsmEvent::LOCK_PRESSED : FsmEvent::LOCK_RELEASED;
        
        // Sensores
        case ButtonID::BTN_SENSOR_POT1:
            return state ? FsmEvent::POT1_DETECTED : FsmEvent::POT1_REMOVED;
        case ButtonID::BTN_SENSOR_POT2:
            return state ? FsmEvent::POT2_DETECTED : FsmEvent::POT2_REMOVED;
        case ButtonID::BTN_SENSOR_POT3:
            return state ? FsmEvent::POT3_DETECTED : FsmEvent::POT3_REMOVED;
        
        default:
            return FsmEvent::UNKNOWN;
    }
}
```

---

## Resumen del Flujo Completo

### Escenario: Usuario presiona botón [+] del Fogón 1

```
1. Usuario hace clic en [+] fogón 1 en Qt
   ↓
2. InterfazQt detecta evento Qt (mouse click)
   ↓
3. Crea ButtonMessage:
   - button_id = BTN_FOGON1_PLUS (0)
   - state = 1 (presionado)
   - timestamp_ms = 1234567890
   ↓
4. Serializa a 10 bytes (buffer)
   ↓
5. Envía a MessageQueue "/queue_interface_to_fsm"
   ↓
6. Thread receptor de FSM despierta
   ↓
7. Recibe y deserializa ButtonMessage
   ↓
8. Convierte ButtonID::BTN_FOGON1_PLUS + state=1
   → FsmEvent::FOGON1_UP_PRESSED
   ↓
9. Inyecta evento en máquina de estados
   ↓
10. FSM procesa la transición
    ↓
11. Observador detecta cambio de salida (ej: aumentar potencia)
    ↓
12. Crea DisplayMessage:
    - display_id = 1 (display fogón 1)
    - segments = 0x66 (dígito "4")
    ↓
13. Serializa a 2 bytes
    ↓
14. Envía a MessageQueue "/queue_fsm_to_interface"
    ↓
15. InterfazQt recibe DisplayMessage
    ↓
16. Deserializa y actualiza display
    ↓
17. Usuario ve "4" en el display del fogón 1 ✓
```

---

## Consideraciones Importantes

### Thread-Safety

Las colas POSIX mqueue son thread-safe, pero:
- No accedas a los mismos objetos `MessageQueue` desde múltiples threads
- Crea instancias separadas si necesitas múltiples lectores/escritores
- Usa mutex si modificas estructuras compartidas desde múltiples threads

### Gestión de Errores

```cpp
try {
    queue->send(buffer, sizeof(buffer), 0);
} catch (const std::runtime_error& e) {
    // Error crítico: cola llena, permisos, etc
    std::cerr << "Error enviando: " << e.what() << std::endl;
}

// Para receive():
try {
    size_t bytes = queue->receive(buffer, sizeof(buffer));
    if (bytes > 0) {
        // Mensaje recibido
    } else {
        // Cola vacía (receive no bloqueante)
    }
} catch (const std::exception& e) {
    // Error real (no solo cola vacía)
}
```

### Compilación con VERBOSE

```bash
# Compilar con mensajes de debug
cmake -DCMAKE_CXX_FLAGS="-DVERBOSE" ..
make

# Compilar sin mensajes (modo normal)
cmake ..
make
```

---

## Archivos de Referencia

- **Interfaz Qt:** `src/mainwindow.h`, `src/mainwindow.cpp`
- **Librería Mensajes:** `src/messages.h`, `src/messages.cpp`
- **Librería Colas:** `src/posix_mqueue.h`, `src/posix_mqueue.cpp`
- **Enumeraciones:** Consulta `ButtonID` en `src/messages.h`

---

**Fin del Tutorial**

Para preguntas o aclaraciones, consulta la documentación Doxygen en las librerías o contacta con los desarrolladores del proyecto.
