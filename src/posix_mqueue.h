/**
 * @file posix_mqueue.h
 * @brief Wrapper C++ orientado a objetos para colas de mensajes POSIX (mqueue.h)
 * 
 * Esta librería proporciona una interfaz C++ type-safe y exception-safe para trabajar
 * con colas de mensajes POSIX. Es completamente independiente de Qt y puede ser usada
 * en cualquier aplicación C++ que requiera comunicación inter-proceso (IPC).
 * 
 * @author Sistema de Interfaz Qt
 * @date Diciembre 2025
 * @version 1.0
 * @note Contribuciones:
 *       - Corsino: Diseño de la arquitectura de comunicación inter-proceso mediante colas POSIX.
 *       - GitHub Copilot: Implementación del wrapper C++ type-safe y documentación Doxygen completa.
 *
 * 
 * @section usage Uso
 * 
 * La clase MessageQueue encapsula las operaciones de bajo nivel de POSIX mqueue,
 * proporcionando gestión automática de recursos (RAII) y manejo de errores mediante
 * excepciones.
 * 
 * @subsection example_basic Ejemplo básico de uso
 * 
 * @code
 * // Proceso emisor (interfaz)
 * MessageQueue queue_tx("/my_queue", MessageQueue::Mode::WRITE_ONLY, true, 10, 256);
 * uint8_t data[] = {0x01, 0x02, 0x03};
 * queue_tx.send(data, sizeof(data), 0);
 * 
 * // Proceso receptor (FSM)
 * MessageQueue queue_rx("/my_queue", MessageQueue::Mode::READ_ONLY);
 * uint8_t buffer[256];
 * size_t bytes = queue_rx.receive(buffer, sizeof(buffer));
 * if (bytes > 0) {
 *     // Procesar datos recibidos
 * }
 * @endcode
 * 
 * @section features Características
 * 
 * - Gestión automática de recursos (RAII - cierre automático en destructor)
 * - Type-safe: uso de tipos estándar de C++ (std::string, uint8_t*, etc.)
 * - Exception-safe: errores reportados mediante std::runtime_error
 * - Soporte para operaciones bloqueantes y no bloqueantes
 * - Compatible con aplicaciones Qt y aplicaciones C++ puras
 * - Sin dependencias de Qt (solo POSIX estándar)
 * 
 * @section requirements Requisitos
 * 
 * - Sistema operativo compatible con POSIX (Linux, Unix, macOS)
 * - Compilador C++11 o superior
 * - Libería rt (linkear con -lrt en Linux)
 * - Permisos de usuario para crear colas en /dev/mqueue
 * 
 * @section naming Convención de nombres
 * 
 * Los nombres de colas deben comenzar con "/" y seguir las reglas POSIX:
 * - Ejemplos válidos: "/queue_to_fsm", "/my_queue", "/sensor_data"
 * - Máximo 255 caracteres
 * - Solo caracteres alfanuméricos, guiones y guiones bajos
 * 
 * @section thread_safety Thread Safety
 * 
 * Las operaciones de una instancia de MessageQueue NO son thread-safe.
 * Si múltiples threads necesitan acceder a la misma cola, use sincronización
 * externa (mutex) o cree instancias separadas para cada thread.
 * 
 * @note Esta librería puede ser usada tanto en la interfaz Qt como en el código
 *       de la FSM sin modificaciones. Es completamente portable entre ambos.
 */

#ifndef POSIX_MQUEUE_H
#define POSIX_MQUEUE_H

#include <mqueue.h>
#include <string>
#include <cstdint>
#include <stdexcept>

/**
 * @class MessageQueue
 * @brief Wrapper C++ type-safe para colas de mensajes POSIX
 * 
 * Esta clase encapsula las operaciones de bajo nivel de POSIX message queues,
 * proporcionando una interfaz moderna de C++ con gestión automática de recursos
 * y manejo de errores mediante excepciones.
 * 
 * La clase sigue el patrón RAII (Resource Acquisition Is Initialization):
 * - El constructor abre/crea la cola
 * - El destructor cierra automáticamente la cola
 * - No se permite copia (prevent resource leaks)
 * 
 * @note Esta clase es independiente de Qt y puede usarse en:
 *       - Aplicaciones Qt (interfaz gráfica)
 *       - Aplicaciones C++ puras (FSM, backend, servicios)
 *       - Ambos procesos comunicándose entre sí
 * 
 * @warning Las instancias de esta clase NO son thread-safe. Use sincronización
 *          externa si múltiples threads acceden a la misma instancia.
 * 
 * @par Ejemplo de uso entre procesos:
 * @code
 * // Proceso A (interfaz Qt) - Emisor
 * MessageQueue tx_queue("/queue_to_fsm", MessageQueue::Mode::WRITE_ONLY, true, 10, 256);
 * uint8_t msg[10];
 * // ... llenar msg ...
 * tx_queue.send(msg, sizeof(msg), 0);
 * 
 * // Proceso B (FSM C++) - Receptor
 * MessageQueue rx_queue("/queue_to_fsm", MessageQueue::Mode::READ_ONLY);
 * uint8_t buffer[256];
 * size_t n = rx_queue.receive(buffer, sizeof(buffer));
 * if (n > 0) {
 *     // Procesar mensaje
 * }
 * @endcode
 */
class MessageQueue {
public:
    /**
     * @enum Mode
     * @brief Modo de apertura de la cola de mensajes
     * 
     * Define los modos en que se puede abrir una cola de mensajes.
     * Estos modos se mapean internamente a los flags de POSIX:
     * - READ_ONLY  → O_RDONLY
     * - WRITE_ONLY → O_WRONLY  
     * - READ_WRITE → O_RDWR
     * 
     * @note En la mayoría de casos, un proceso solo necesita un modo:
     *       - Interfaz → WRITE_ONLY para enviar comandos
     *       - FSM → READ_ONLY para recibir comandos
     */
    enum class Mode {
        READ_ONLY,      ///< Solo lectura (O_RDONLY). Permite receive() pero no send()
        WRITE_ONLY,     ///< Solo escritura (O_WRONLY). Permite send() pero no receive()
        READ_WRITE      ///< Lectura y escritura (O_RDWR). Permite ambas operaciones
    };

    /**
     * @brief Constructor por defecto (sin cola abierta)
     * 
     * Crea una instancia sin abrir ninguna cola. Útil si se quiere
     * configurar la cola más tarde usando open() o create().
     * 
     * @note Debe llamar a open() o create() antes de usar send()/receive()
     * 
     * @par Ejemplo:
     * @code
     * MessageQueue queue;
     * queue.open("/my_queue", MessageQueue::Mode::READ_ONLY);
     * @endcode
     */
    MessageQueue();

    /**
     * @brief Constructor que abre o crea una cola de mensajes
     * 
     * Este constructor realiza la apertura completa de la cola en un solo paso.
     * Si create=true, creará la cola si no existe; si create=false, solo
     * intentará abrirla (fallará si no existe).
     * 
     * @param queue_name Nombre de la cola (debe comenzar con "/", ej: "/my_queue")
     * @param mode Modo de apertura (READ_ONLY, WRITE_ONLY o READ_WRITE)
     * @param create Si true, crea la cola si no existe (flag O_CREAT)
     * @param max_messages Número máximo de mensajes en cola (solo si create=true)
     * @param message_size Tamaño máximo de cada mensaje en bytes (solo si create=true)
     * 
     * @throws std::invalid_argument Si queue_name no comienza con "/"
     * @throws std::runtime_error Si falla mq_open()
     * 
     * @note Los parámetros max_messages y message_size solo se usan si create=true
     * 
     * @par Ejemplo - Crear cola nueva:
     * @code
     * MessageQueue queue("/sensor_data", MessageQueue::Mode::WRITE_ONLY, 
     *                    true, 10, 256);
     * @endcode
     * 
     * @par Ejemplo - Abrir cola existente:
     * @code
     * MessageQueue queue("/sensor_data", MessageQueue::Mode::READ_ONLY, false);
     * @endcode
     */
    MessageQueue(const std::string& queue_name,
                 Mode mode,
                 bool create = false,
                 unsigned int max_messages = 10,
                 size_t message_size = 4096);

    /**
     * @brief Destructor - cierra automáticamente la cola
     * 
     * Implementa el patrón RAII cerrando automáticamente la cola si está abierta.
     * Esto garantiza que no se produzcan fugas de recursos incluso si hay excepciones.
     * 
     * @note La cola no se elimina del sistema, solo se cierra este descriptor.
     *       Para eliminar la cola del sistema, use MessageQueue::unlink()
     */
    ~MessageQueue();

    // Deshabilitar copia para prevenir problemas con ownership del descriptor
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    /**
     * @brief Abre una cola existente
     * 
     * Abre una cola que ya existe en el sistema. Si la cola no existe, lanza excepción.
     * 
     * @param queue_name Nombre de la cola (debe comenzar con "/")
     * @param mode Modo de apertura
     * 
     * @throws std::invalid_argument Si queue_name no comienza con "/"
     * @throws std::runtime_error Si la cola no existe o no se puede abrir
     * 
     * @note Si la instancia ya tiene una cola abierta, la cierra primero
     * 
     * @par Ejemplo:
     * @code
     * MessageQueue queue;
     * queue.open("/existing_queue", MessageQueue::Mode::READ_ONLY);
     * @endcode
     */
    void open(const std::string& queue_name, Mode mode);

    /**
     * @brief Crea y abre una nueva cola de mensajes
     * 
     * Crea una nueva cola con los parámetros especificados. Si la cola ya existe,
     * la elimina primero y crea una nueva (comportamiento destructivo).
     * 
     * @param queue_name Nombre de la cola (debe comenzar con "/")
     * @param mode Modo de apertura
     * @param max_messages Número máximo de mensajes que puede contener la cola
     * @param message_size Tamaño máximo de cada mensaje en bytes
     * 
     * @throws std::invalid_argument Si queue_name no comienza con "/"
     * @throws std::runtime_error Si falla la creación
     * 
     * @warning Esta función elimina la cola si ya existe (mq_unlink + mq_open)
     * 
     * @note Los valores típicos son:
     *       - max_messages: 10-100 (depende de la frecuencia de mensajes)
     *       - message_size: tamaño de tu struct de mensaje serializado
     * 
     * @par Ejemplo:
     * @code
     * MessageQueue queue;
     * queue.create("/new_queue", MessageQueue::Mode::READ_WRITE, 20, 512);
     * @endcode
     */
    void create(const std::string& queue_name,
                Mode mode,
                unsigned int max_messages = 10,
                size_t message_size = 4096);

    /**
     * @brief Cierra la cola de mensajes
     * 
     * Cierra el descriptor de la cola. La cola sigue existiendo en el sistema
     * y otros procesos pueden seguir usándola.
     * 
     * @note Es seguro llamar a close() múltiples veces
     * @note El destructor llama automáticamente a close()
     * 
     * @par Ejemplo:
     * @code
     * MessageQueue queue("/my_queue", MessageQueue::Mode::READ_ONLY);
     * // ... usar la cola ...
     * queue.close();  // Cierre explícito (opcional)
     * @endcode
     */
    void close();

    /**
     * @brief Envía un mensaje a la cola (operación no bloqueante)
     * 
     * Envía un mensaje a la cola con la prioridad especificada. Si la cola está
     * llena, la operación falla inmediatamente con excepción (no bloquea).
     * 
     * @param message Puntero al buffer con los datos del mensaje
     * @param message_size Tamaño del mensaje en bytes (debe ser ≤ mq_msgsize)
     * @param priority Prioridad del mensaje (0-31, mayor = más prioritario)
     * 
     * @throws std::runtime_error Si:
     *         - La cola no está abierta
     *         - La cola está llena (EAGAIN)
     *         - message_size > tamaño máximo configurado
     *         - La cola no fue abierta con permisos de escritura
     * 
     * @note Los mensajes se entregan en orden de prioridad (mayor primero)
     *       y dentro de la misma prioridad, en orden FIFO
     * 
     * @par Ejemplo:
     * @code
     * struct MyMessage {
     *     uint8_t type;
     *     uint32_t value;
     * } msg = {1, 42};
     * 
     * uint8_t buffer[sizeof(MyMessage)];
     * memcpy(buffer, &msg, sizeof(msg));
     * 
     * queue.send(buffer, sizeof(buffer), 0);  // Prioridad 0 (normal)
     * @endcode
     */
    void send(const uint8_t* message, size_t message_size, unsigned int priority = 0);

    /**
     * @brief Recibe un mensaje de la cola (operación no bloqueante)
     * 
     * Intenta recibir un mensaje de la cola. Si hay mensajes disponibles,
     * recibe el de mayor prioridad. Si la cola está vacía, retorna 0
     * inmediatamente (no bloquea).
     * 
     * @param buffer Puntero al buffer donde guardar los datos recibidos
     * @param buffer_size Tamaño del buffer (debe ser ≥ mq_msgsize de la cola)
     * @param priority Puntero opcional donde guardar la prioridad del mensaje
     * 
     * @return Número de bytes recibidos (0 si la cola está vacía)
     * 
     * @throws std::runtime_error Si:
     *         - La cola no está abierta
     *         - buffer_size < tamaño máximo de mensaje de la cola
     *         - La cola no fue abierta con permisos de lectura
     *         - Error del sistema (distinto de EAGAIN)
     * 
     * @note Esta función es no bloqueante. Si quiere bloquear hasta que
     *       llegue un mensaje, use receive_timeout() con timeout > 0
     * 
     * @par Ejemplo:
     * @code
     * uint8_t buffer[256];
     * unsigned int priority;
     * 
     * size_t bytes = queue.receive(buffer, sizeof(buffer), &priority);
     * if (bytes > 0) {
     *     std::cout << "Recibido " << bytes << " bytes, prioridad=" 
     *               << priority << std::endl;
     *     // Procesar buffer[0..bytes-1]
     * } else {
     *     std::cout << "Cola vacía" << std::endl;
     * }
     * @endcode
     */
    size_t receive(uint8_t* buffer, size_t buffer_size, unsigned int* priority = nullptr);

    /**
     * @brief Recibe un mensaje con timeout (operación bloqueante configurable)
     * 
     * Recibe un mensaje de la cola, bloqueando hasta que:
     * - Llegue un mensaje (retorna bytes recibidos)
     * - Se cumpla el timeout (retorna 0)
     * 
     * @param buffer Puntero al buffer donde guardar los datos
     * @param buffer_size Tamaño del buffer
     * @param timeout_ms Timeout en milisegundos (0 = no bloqueante, -1 = infinito)
     * @param priority Puntero opcional donde guardar la prioridad
     * 
     * @return Número de bytes recibidos (0 si timeout)
     * 
     * @throws std::runtime_error Si error distinto de timeout
     * 
     * @note timeout_ms=0 equivale a receive() no bloqueante
     * @note timeout_ms=-1 bloquea indefinidamente hasta recibir mensaje
     * 
     * @par Ejemplo - Espera con timeout:
     * @code
     * uint8_t buffer[256];
     * size_t bytes = queue.receive_timeout(buffer, sizeof(buffer), 1000);
     * if (bytes > 0) {
     *     // Mensaje recibido dentro de 1 segundo
     * } else {
     *     // Timeout: no llegó mensaje en 1 segundo
     * }
     * @endcode
     * 
     * @par Ejemplo - Espera bloqueante infinita:
     * @code
     * size_t bytes = queue.receive_timeout(buffer, sizeof(buffer), -1);
     * // Siempre retorna > 0 (bloquea hasta que llegue mensaje)
     * @endcode
     */
    size_t receive_timeout(uint8_t* buffer, size_t buffer_size, int timeout_ms, 
                          unsigned int* priority = nullptr);

    /**
     * @brief Verifica si hay mensajes disponibles en la cola
     * 
     * Consulta los atributos de la cola para saber si contiene mensajes
     * pendientes de lectura.
     * 
     * @return true si hay al menos un mensaje en la cola, false si está vacía
     * 
     * @throws std::runtime_error Si la cola no está abierta o falla mq_getattr
     * 
     * @note Esta función es útil para polling antes de llamar a receive()
     * 
     * @par Ejemplo:
     * @code
     * if (queue.has_message()) {
     *     uint8_t buffer[256];
     *     size_t bytes = queue.receive(buffer, sizeof(buffer));
     *     // Procesar mensaje
     * }
     * @endcode
     */
    bool has_message() const;

    /**
     * @brief Obtiene los atributos actuales de la cola
     * 
     * Consulta el estado actual de la cola (número de mensajes, tamaño máximo, etc.)
     * 
     * @param attr Puntero a estructura mq_attr donde guardar los atributos
     * 
     * @throws std::runtime_error Si la cola no está abierta o falla mq_getattr
     * 
     * @note La estructura mq_attr contiene:
     *       - mq_flags: Flags actuales (O_NONBLOCK, etc.)
     *       - mq_maxmsg: Máximo número de mensajes en cola
     *       - mq_msgsize: Tamaño máximo de cada mensaje
     *       - mq_curmsgs: Número actual de mensajes en cola
     * 
     * @par Ejemplo:
     * @code
     * mq_attr attr;
     * queue.get_attributes(&attr);
     * std::cout << "Mensajes en cola: " << attr.mq_curmsgs << "/"
     *           << attr.mq_maxmsg << std::endl;
     * std::cout << "Tamaño máximo mensaje: " << attr.mq_msgsize 
     *           << " bytes" << std::endl;
     * @endcode
     */
    void get_attributes(mq_attr* attr) const;

    /**
     * @brief Comprueba si la cola está abierta
     * 
     * Verifica si esta instancia tiene una cola abierta actualmente.
     * 
     * @return true si la cola está abierta, false en caso contrario
     * 
     * @note Una cola cerrada no puede usarse para send() o receive()
     * 
     * @par Ejemplo:
     * @code
     * MessageQueue queue;
     * if (!queue.is_open()) {
     *     queue.open("/my_queue", MessageQueue::Mode::READ_ONLY);
     * }
     * @endcode
     */
    bool is_open() const { return mqd != -1; }

    /**
     * @brief Elimina una cola de mensajes del sistema (operación estática)
     * 
     * Elimina permanentemente una cola del sistema. Todos los procesos que
     * tengan la cola abierta pueden seguir usándola, pero no se podrán abrir
     * nuevas conexiones hasta que se recree.
     * 
     * @param queue_name Nombre de la cola a eliminar
     * 
     * @throws std::runtime_error Si la cola no existe o no se puede eliminar
     * 
     * @note Esta es una función estática. No requiere una instancia de MessageQueue
     * @note En Linux, las colas se encuentran en /dev/mqueue/
     * @warning Operación destructiva: la cola se pierde permanentemente
     * 
     * @par Ejemplo - Limpieza de cola:
     * @code
     * // Cerrar todas las instancias primero
     * queue.close();
     * 
     * // Eliminar la cola del sistema
     * MessageQueue::unlink("/old_queue");
     * @endcode
     * 
     * @par Ejemplo - Recrear cola limpia:
     * @code
     * MessageQueue::unlink("/my_queue");  // Eliminar si existe
     * MessageQueue queue("/my_queue", MessageQueue::Mode::READ_WRITE,
     *                    true, 10, 256);  // Crear nueva
     * @endcode
     */
    static void unlink(const std::string& queue_name);

private:
    mqd_t mqd;                      ///< Descriptor de la cola de mensajes POSIX
    std::string current_queue_name; ///< Nombre de la cola actualmente abierta
};

#endif // POSIX_MQUEUE_H
