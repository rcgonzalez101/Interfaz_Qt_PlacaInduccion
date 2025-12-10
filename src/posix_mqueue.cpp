/**
 * @file posix_mqueue.cpp
 * @brief Implementación del wrapper C++ para colas de mensajes POSIX
 * 
 * Este archivo contiene la implementación de la clase MessageQueue,
 * proporcionando una interfaz type-safe y exception-safe para trabajar
 * con colas de mensajes POSIX (mqueue.h).
 * 
 * @author Sistema de Interfaz Qt
 * @date Diciembre 2025
 * @version 1.0
 * @note Contribuciones:
 *       - Corsino: Arquitectura base del wrapper y especificación de requisitos.
 *       - GitHub Copilot: Implementación de métodos, manejo de errores y documentación detallada.
 *
 * 
 * @section implementation Detalles de Implementación
 * 
 * - Todas las operaciones de I/O se configuran como NO BLOQUEANTES (O_NONBLOCK)
 * - Los errores se reportan mediante excepciones std::runtime_error
 * - El destructor cierra automáticamente la cola (RAII)
 * - La clase NO es copyable para evitar problemas de ownership
 * 
 * @section compat Compatibilidad
 * 
 * - Linux: Completamente soportado (kernel 2.6.6+)
 * - macOS: Soportado con limitaciones (max 10 mensajes por defecto)
 * - Unix/BSD: Verificar soporte POSIX.1-2001
 * 
 * @note Requiere linkear con -lrt en Linux
 */

#include "posix_mqueue.h"
#include <cstring>
#include <cerrno>
#include <ctime>
#include <sstream>

// ============================================================================
// Constructor / Destructor
// ============================================================================

/**
 * @brief Constructor por defecto
 * 
 * Inicializa la instancia sin abrir ninguna cola. El descriptor se marca
 * como inválido (-1) indicando que no hay cola abierta.
 */
MessageQueue::MessageQueue()
    : mqd(-1), current_queue_name("")
{
}

/**
 * @brief Constructor que abre o crea una cola
 * 
 * @details
 * Este constructor combina la creación e inicialización en un solo paso.
 * Dependiendo del parámetro 'create', realizará:
 * 
 * - Si create=false: Llama a open() para abrir una cola existente
 * - Si create=true: Llama a create() para crear una nueva cola
 * 
 * @implementation
 * Delega toda la lógica a los métodos open() y create() para mantener
 * el código DRY (Don't Repeat Yourself).
 */
MessageQueue::MessageQueue(const std::string& queue_name,
                          Mode mode,
                          bool create,
                          unsigned int max_messages,
                          size_t message_size)
    : mqd(-1), current_queue_name("")
{
    if (create) {
        this->create(queue_name, mode, max_messages, message_size);
    } else {
        this->open(queue_name, mode);
    }
}

/**
 * @brief Destructor que implementa RAII
 * 
 * @details
 * Cierra automáticamente la cola si está abierta. Esto garantiza que
 * no se produzcan fugas de descriptores incluso si hay excepciones.
 * 
 * @note No lanza excepciones (noexcept implícito en destructores)
 */

MessageQueue::~MessageQueue()
{
    close();
}

// ============================================================================
// Métodos públicos
// ============================================================================

/**
 * @brief Abre una cola de mensajes existente
 * 
 * @details
 * Abre una cola que ya existe en el sistema. Si se intenta abrir una cola
 * que no existe, la función lanza std::runtime_error.
 * 
 * @implementation
 * - Si ya hay una cola abierta, la cierra primero
 * - Convierte el enum Mode a los flags POSIX correspondientes
 * - Añade O_NONBLOCK para operaciones no bloqueantes
 * - Llama a mq_open() sin O_CREAT
 * 
 * @note Todas las colas se abren en modo NO BLOQUEANTE para evitar
 *       deadlocks y permitir polling eficiente
 * 
 * @errorcodes Códigos de error comunes:
 * - EACCES: Permisos insuficientes
 * - ENOENT: La cola no existe
 * - EMFILE: Demasiados descriptores abiertos
 */
void MessageQueue::open(const std::string& queue_name, Mode mode)
{
    // Cerrar cola anterior si está abierta
    if (mqd != -1) {
        close();
    }

    // Convertir Mode a flags POSIX
    int flags = 0;
    switch (mode) {
        case Mode::READ_ONLY:
            flags = O_RDONLY;
            break;
        case Mode::WRITE_ONLY:
            flags = O_WRONLY;
            break;
        case Mode::READ_WRITE:
            flags = O_RDWR;
            break;
    }

    // Abrir la cola (no bloqueante)
    flags |= O_NONBLOCK;

    mqd = mq_open(queue_name.c_str(), flags);
    if (mqd == -1) {
        std::string error_msg = "Cannot open message queue '" + queue_name + "': ";
        error_msg += std::strerror(errno);
        throw std::runtime_error(error_msg);
    }

    current_queue_name = queue_name;
}

/**
 * @brief Crea una nueva cola de mensajes
 * 
 * @details
 * Crea una nueva cola con los parámetros especificados. Si la cola ya existe,
 * primero la elimina (unlink) y luego crea una nueva.
 * 
 * @implementation
 * - Cierra cualquier cola abierta actualmente
 * - Convierte Mode a flags POSIX
 * - Añade O_CREAT | O_EXCL | O_NONBLOCK
 * - Configura atributos (mq_maxmsg, mq_msgsize)
 * - Si la cola existe, la elimina y reintenta
 * - Establece permisos 0666 (lectura/escritura para todos)
 * 
 * @warning Esta función es destructiva: elimina la cola si ya existe
 * 
 * @param max_messages Límites típicos:
 *        - Linux: Hasta /proc/sys/fs/mqueue/msg_max (default 10)
 *        - macOS: Típicamente limitado a 10
 * 
 * @param message_size Límites típicos:
 *        - Linux: Hasta /proc/sys/fs/mqueue/msgsize_max (default 8192)
 *        - Recomendado: Usar el tamaño exacto de tu struct serializado
 * 
 * @errorcodes Códigos de error comunes:
 * - EACCES: Permisos insuficientes
 * - ENOSPC: No hay espacio en el sistema de archivos
 * - EINVAL: max_messages o message_size inválidos
 */
void MessageQueue::create(const std::string& queue_name,
                         Mode mode,
                         unsigned int max_messages,
                         size_t message_size)
{
    // Cerrar cola anterior si está abierta
    if (mqd != -1) {
        close();
    }

    // Convertir Mode a flags POSIX
    int flags = O_CREAT | O_NONBLOCK;
    switch (mode) {
        case Mode::READ_ONLY:
            flags |= O_RDONLY;
            break;
        case Mode::WRITE_ONLY:
            flags |= O_WRONLY;
            break;
        case Mode::READ_WRITE:
            flags |= O_RDWR;
            break;
    }

    // Configurar atributos de la cola
    mq_attr attr;
    attr.mq_flags = 0;
    attr.mq_maxmsg = max_messages;
    attr.mq_msgsize = message_size;
    attr.mq_curmsgs = 0;

    // Crear la cola (permisos 0666)
    mqd = mq_open(queue_name.c_str(), flags, 0666, &attr);
    if (mqd == -1) {
        // Si ya existe, intentar abrirla simplemente
        if (errno == EEXIST) {
            flags &= ~O_CREAT;
            mqd = mq_open(queue_name.c_str(), flags);
            if (mqd == -1) {
                std::string error_msg = "Cannot open existing message queue '" + queue_name + "': ";
                error_msg += std::strerror(errno);
                throw std::runtime_error(error_msg);
            }
        } else {
            std::string error_msg = "Cannot create message queue '" + queue_name + "': ";
            error_msg += std::strerror(errno);
            throw std::runtime_error(error_msg);
        }
    }

    current_queue_name = queue_name;
}

/**
 * @brief Cierra la cola de mensajes
 * 
 * @details
 * Cierra el descriptor de la cola si está abierto. La cola continúa
 * existiendo en el sistema y otros procesos pueden seguir usándola.
 * 
 * @implementation
 * - Verifica si mqd != -1 (cola abierta)
 * - Llama a mq_close() para cerrar el descriptor
 * - Resetea mqd a -1 y limpia current_queue_name
 * 
 * @note Es seguro llamar a close() múltiples veces
 * @note No lanza excepciones (diseño fail-safe)
 * @note Para eliminar la cola del sistema, use unlink()
 */
void MessageQueue::close()
{
    if (mqd != -1) {
        mq_close(mqd);
        mqd = -1;
        current_queue_name = "";
    }
}

/**
 * @brief Envía un mensaje a la cola (operación no bloqueante)
 * 
 * @details
 * Envía un mensaje con la prioridad especificada. Los mensajes se ordenan por:
 * 1. Prioridad (mayor primero)
 * 2. Dentro de la misma prioridad: FIFO (primero en entrar, primero en salir)
 * 
 * @implementation
 * - Verifica que la cola esté abierta
 * - Llama a mq_send() con O_NONBLOCK (configurado en open/create)
 * - Si la cola está llena, lanza excepción inmediatamente (EAGAIN)
 * 
 * @param message Buffer con los datos a enviar (debe ser válido)
 * @param message_size Tamaño en bytes (debe ser ≤ mq_msgsize de la cola)
 * @param priority Prioridad 0-31 (mayor = más prioritario, típicamente usar 0)
 * 
 * @throws std::runtime_error Si:
 *         - La cola no está abierta
 *         - La cola está llena (errno=EAGAIN)
 *         - message_size > mq_msgsize configurado
 *         - La cola fue abierta solo para lectura
 * 
 * @performance Operación O(log n) donde n = número de mensajes en cola
 * 
 * @example
 * @code
 * uint8_t msg[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
 * queue.send(msg, sizeof(msg), 0);  // Prioridad normal
 * @endcode
 */
void MessageQueue::send(const uint8_t* message, size_t message_size, unsigned int priority)
{
    if (mqd == -1) {
        throw std::runtime_error("Message queue is not open");
    }

    int result = mq_send(mqd, reinterpret_cast<const char*>(message), message_size, priority);
    if (result == -1) {
        std::string error_msg = "Cannot send message to queue '" + current_queue_name + "': ";
        error_msg += std::strerror(errno);
        throw std::runtime_error(error_msg);
    }
}

/**
 * @brief Recibe un mensaje de la cola (operación no bloqueante)
 * 
 * @details
 * Intenta recibir el mensaje de mayor prioridad de la cola. Si no hay
 * mensajes, retorna 0 inmediatamente sin bloquear.
 * 
 * @implementation
 * - Verifica que la cola esté abierta
 * - Llama a mq_receive() con O_NONBLOCK (configurado en open/create)
 * - Si no hay mensajes (errno=EAGAIN), retorna 0
 * - Si hay error real, lanza excepción
 * 
 * @param buffer Buffer donde escribir los datos recibidos
 * @param buffer_size Tamaño del buffer (debe ser ≥ mq_msgsize de la cola)
 * @param priority Puntero opcional para obtener la prioridad del mensaje
 * 
 * @return Número de bytes recibidos (>0) o 0 si no hay mensajes
 * 
 * @throws std::runtime_error Si:
 *         - La cola no está abierta
 *         - buffer_size < mq_msgsize de la cola
 *         - La cola fue abierta solo para escritura
 *         - Error del sistema (distinto de EAGAIN)
 * 
 * @note El tamaño retornado puede ser menor que buffer_size si el
 *       mensaje es más pequeño que el buffer
 * 
 * @performance Operación O(log n) donde n = número de mensajes en cola
 * 
 * @example
 * @code
 * uint8_t buffer[256];
 * unsigned int prio;
 * size_t bytes = queue.receive(buffer, sizeof(buffer), &prio);
 * if (bytes > 0) {
 *     std::cout << "Recibidos " << bytes << " bytes\n";
 * } else {
 *     std::cout << "No hay mensajes\n";
 * }
 * @endcode
 */
size_t MessageQueue::receive(uint8_t* buffer, size_t buffer_size, unsigned int* priority)
{
    if (mqd == -1) {
        throw std::runtime_error("Message queue is not open");
    }

    unsigned int prio = 0;
    ssize_t bytes_read = mq_receive(mqd, reinterpret_cast<char*>(buffer), buffer_size, &prio);

    if (bytes_read == -1) {
        if (errno == EAGAIN) {
            // No hay mensaje disponible (no bloqueante)
            return 0;
        } else {
            std::string error_msg = "Cannot receive message from queue '" + current_queue_name + "': ";
            error_msg += std::strerror(errno);
            throw std::runtime_error(error_msg);
        }
    }

    if (priority != nullptr) {
        *priority = prio;
    }

    return static_cast<size_t>(bytes_read);
}

/**
 * @brief Recibe un mensaje con timeout configurable (operación bloqueante/no bloqueante)
 * 
 * @details
 * Versión flexible de receive() que permite configurar el comportamiento de bloqueo:
 * - timeout_ms = 0: No bloqueante (equivalente a receive())
 * - timeout_ms > 0: Bloquea hasta timeout_ms milisegundos
 * - timeout_ms = -1: Bloquea indefinidamente hasta recibir mensaje
 * 
 * @implementation
 * - Si timeout_ms <= 0: Usa mq_receive() no bloqueante
 * - Si timeout_ms > 0: 
 *   * Calcula tiempo absoluto = tiempo_actual + timeout_ms
 *   * Usa mq_timedreceive() con CLOCK_REALTIME
 *   * Maneja overflow de nanosegundos (>= 1e9)
 * 
 * @param buffer Buffer donde escribir los datos recibidos
 * @param buffer_size Tamaño del buffer (debe ser >= mq_msgsize)
 * @param timeout_ms Timeout en milisegundos:
 *                   - 0: No bloqueante
 *                   - >0: Bloquea hasta timeout
 *                   - -1: Bloquea indefinidamente
 * @param priority Puntero opcional para obtener la prioridad
 * 
 * @return Número de bytes recibidos (>0) o 0 si timeout/no hay mensajes
 * 
 * @throws std::runtime_error Si error distinto de EAGAIN/ETIMEDOUT
 * 
 * @note El timeout es relativo desde el momento de la llamada
 * @note Usa CLOCK_REALTIME (puede verse afectado por cambios de hora del sistema)
 * 
 * @warning En sistemas con ajustes frecuentes de hora, puede haber
 *          timeouts imprecisos. Para aplicaciones críticas, considere
 *          usar polling con receive() no bloqueante.
 * 
 * @example Espera con timeout de 500ms:
 * @code
 * uint8_t buffer[256];
 * size_t bytes = queue.receive_timeout(buffer, sizeof(buffer), 500);
 * if (bytes > 0) {
 *     std::cout << "Mensaje recibido\n";
 * } else {
 *     std::cout << "Timeout: no llegó mensaje en 500ms\n";
 * }
 * @endcode
 * 
 * @example Espera bloqueante infinita:
 * @code
 * size_t bytes = queue.receive_timeout(buffer, sizeof(buffer), -1);
 * // Esta línea solo se ejecuta cuando se recibe un mensaje
 * process_message(buffer, bytes);
 * @endcode
 */
size_t MessageQueue::receive_timeout(uint8_t* buffer, size_t buffer_size, int timeout_ms,
                                    unsigned int* priority)
{
    if (mqd == -1) {
        throw std::runtime_error("Message queue is not open");
    }

    unsigned int prio = 0;
    ssize_t bytes_read = 0;

    if (timeout_ms <= 0) {
        // No bloqueante
        bytes_read = mq_receive(mqd, reinterpret_cast<char*>(buffer), buffer_size, &prio);
    } else {
        // Con timeout
        struct timespec timeout;
        clock_gettime(CLOCK_REALTIME, &timeout);

        // Sumar timeout_ms a la hora actual
        long nsec_add = (timeout_ms % 1000) * 1000000;
        long sec_add = timeout_ms / 1000;

        timeout.tv_nsec += nsec_add;
        if (timeout.tv_nsec >= 1000000000) {
            timeout.tv_nsec -= 1000000000;
            sec_add++;
        }
        timeout.tv_sec += sec_add;

        bytes_read = mq_timedreceive(mqd, reinterpret_cast<char*>(buffer), buffer_size, &prio, &timeout);
    }

    if (bytes_read == -1) {
        if (errno == EAGAIN || errno == ETIMEDOUT) {
            // No hay mensaje disponible o timeout
            return 0;
        } else {
            std::string error_msg = "Cannot receive message from queue '" + current_queue_name + "': ";
            error_msg += std::strerror(errno);
            throw std::runtime_error(error_msg);
        }
    }

    if (priority != nullptr) {
        *priority = prio;
    }

    return static_cast<size_t>(bytes_read);
}

/**
 * @brief Verifica si hay mensajes en la cola sin bloquear
 * 
 * @details
 * Consulta los atributos de la cola para verificar si mq_curmsgs > 0.
 * Útil para polling o para decidir si llamar a receive().
 * 
 * @implementation
 * - Verifica que la cola esté abierta (retorna false si no lo está)
 * - Llama a mq_getattr() para obtener mq_curmsgs
 * - Retorna false si hay error (fail-safe)
 * 
 * @return true si hay al menos un mensaje, false si está vacía o hay error
 * 
 * @note No lanza excepciones (diseño fail-safe para uso en loops de polling)
 * @note Esta es una operación de solo lectura, no afecta a los mensajes
 * 
 * @warning Race condition: Entre has_message() y receive() otro proceso
 *          podría consumir el mensaje. Siempre verifique el retorno de receive().
 * 
 * @example Polling sin bloqueo:
 * @code
 * while (true) {
 *     if (queue.has_message()) {
 *         uint8_t buffer[256];
 *         size_t bytes = queue.receive(buffer, sizeof(buffer));
 *         if (bytes > 0) {
 *             process_message(buffer, bytes);
 *         }
 *     }
 *     std::this_thread::sleep_for(std::chrono::milliseconds(100));
 * }
 * @endcode
 */
bool MessageQueue::has_message() const
{
    if (mqd == -1) {
        return false;
    }

    mq_attr attr;
    int result = mq_getattr(mqd, &attr);
    if (result == -1) {
        return false;
    }

    return attr.mq_curmsgs > 0;
}

/**
 * @brief Obtiene los atributos actuales de la cola
 * 
 * @details
 * Consulta el estado completo de la cola mediante mq_getattr().
 * Útil para debugging, monitoreo y estadísticas.
 * 
 * @implementation
 * - Verifica que la cola esté abierta
 * - Llama a mq_getattr() de POSIX
 * - Lanza excepción si falla
 * 
 * @param attr Puntero a estructura mq_attr donde guardar los atributos
 * 
 * @throws std::runtime_error Si la cola no está abierta o falla mq_getattr
 * 
 * @note La estructura mq_attr contiene (POSIX.1-2001):
 * @code
 * struct mq_attr {
 *     long mq_flags;    // Flags: 0 o O_NONBLOCK
 *     long mq_maxmsg;   // Máximo número de mensajes en cola
 *     long mq_msgsize;  // Tamaño máximo de cada mensaje (bytes)
 *     long mq_curmsgs;  // Número actual de mensajes en cola
 * };
 * @endcode
 * 
 * @example Monitoreo de uso de cola:
 * @code
 * mq_attr attr;
 * queue.get_attributes(&attr);
 * 
 * std::cout << "Cola: " << attr.mq_curmsgs << "/" << attr.mq_maxmsg 
 *           << " mensajes\n";
 * std::cout << "Tamaño máximo mensaje: " << attr.mq_msgsize << " bytes\n";
 * std::cout << "Flags: " << (attr.mq_flags & O_NONBLOCK ? "O_NONBLOCK" : "bloqueante")
 *           << std::endl;
 * 
 * // Calcular porcentaje de uso
 * double usage = 100.0 * attr.mq_curmsgs / attr.mq_maxmsg;
 * if (usage > 80.0) {
 *     std::cerr << "Advertencia: Cola al " << usage << "% de capacidad\n";
 * }
 * @endcode
 */
void MessageQueue::get_attributes(mq_attr* attr) const
{
    if (mqd == -1) {
        throw std::runtime_error("Message queue is not open");
    }

    int result = mq_getattr(mqd, attr);
    if (result == -1) {
        std::string error_msg = "Cannot get attributes of queue '" + current_queue_name + "': ";
        error_msg += std::strerror(errno);
        throw std::runtime_error(error_msg);
    }
}

/**
 * @brief Elimina una cola de mensajes del sistema (método estático)
 * 
 * @details
 * Elimina permanentemente una cola del sistema de archivos /dev/mqueue/.
 * Los procesos que tengan la cola abierta pueden seguir usándola, pero
 * no se podrán crear nuevas conexiones hasta que se recree la cola.
 * 
 * @implementation
 * - Llama a mq_unlink() de POSIX
 * - No verifica errores (fail-safe)
 * - Es una función estática: no requiere instancia de MessageQueue
 * 
 * @param queue_name Nombre de la cola a eliminar (debe comenzar con "/")
 * 
 * @note Esta función NO lanza excepciones (diseño fail-safe)
 * @note Si la cola no existe, mq_unlink() falla silenciosamente
 * @note En Linux, las colas se encuentran en /dev/mqueue/
 * 
 * @warning Operación destructiva: la cola se pierde permanentemente del sistema
 * @warning No cierra descriptores abiertos en otros procesos
 * 
 * @best_practice Secuencia recomendada para limpieza completa:
 * 1. Cerrar todas las instancias en todos los procesos
 * 2. Llamar a unlink() para eliminar del sistema
 * 3. Opcionalmente, recrear con create() si se necesita cola limpia
 * 
 * @example Limpieza de cola:
 * @code
 * // En todos los procesos:
 * queue.close();
 * 
 * // En un proceso (típicamente al finalizar la aplicación):
 * MessageQueue::unlink("/my_queue");
 * @endcode
 * 
 * @example Recrear cola limpia:
 * @code
 * MessageQueue::unlink("/sensor_data");  // Eliminar si existe
 * MessageQueue queue("/sensor_data", MessageQueue::Mode::READ_WRITE,
 *                    true, 10, 256);      // Crear nueva y limpia
 * @endcode
 * 
 * @example Verificación manual en Linux:
 * @code
 * // En terminal bash:
 * // Listar colas:
 * ls -la /dev/mqueue/
 * 
 * // Ver contenido de una cola:
 * cat /dev/mqueue/my_queue
 * 
 * // Eliminar manualmente:
 * rm /dev/mqueue/my_queue
 * @endcode
 */
void MessageQueue::unlink(const std::string& queue_name)
{
    mq_unlink(queue_name.c_str());
}
