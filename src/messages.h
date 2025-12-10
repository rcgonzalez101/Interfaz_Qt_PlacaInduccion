/**
 * @file messages.h
 * @brief Definición de protocolos de mensajes para comunicación Interfaz ↔ FSM
 * 
 * Este archivo define las estructuras de mensajes y enumeraciones utilizadas
 * para la comunicación bidireccional entre la interfaz Qt y la máquina de estados
 * finita (FSM) de la placa de inducción.
 * 
 * @author Sistema de Interfaz Qt - Placa de Inducción
 * @date Diciembre 2025
 * @version 1.0
 * 
 * @note Contribuciones:
 *       - Corsino: Diseño del protocolo de mensajes adaptado a placa de inducción de 3 fogones.
 *       - GitHub Copilot: Implementación de serialización/deserialización y documentación.
 */

#ifndef MESSAGES_H
#define MESSAGES_H

#include <cstdint>
#include <cstring>
#include <vector>

// ============================================================================
// Mensajes Interfaz -> FSM
// ============================================================================

/**
 * @enum ButtonID
 * @brief Identificadores de los botones de la placa de inducción
 */
enum class ButtonID : uint8_t {
    // Botones del fogón 1
    BTN_FOGON1_PLUS = 0,
    BTN_FOGON1_MINUS = 1,
    BTN_FOGON1_P = 2,
    
    // Botones del fogón 2
    BTN_FOGON2_PLUS = 3,
    BTN_FOGON2_MINUS = 4,
    BTN_FOGON2_P = 5,
    
    // Botones del fogón 3
    BTN_FOGON3_PLUS = 6,
    BTN_FOGON3_MINUS = 7,
    BTN_FOGON3_P = 8,
    
    // Botones de control
    BTN_ON = 9,
    BTN_TEMP = 10,
    BTN_BLOQ = 11,
    
    // Sensores de olla (simulados con checkboxes)
    BTN_SENSOR_POT1 = 12,
    BTN_SENSOR_POT2 = 13,
    BTN_SENSOR_POT3 = 14
};

/**
 * @struct ButtonMessage
 * @brief Mensaje enviado por el interfaz cuando un botón cambia de estado
 * 
 * Campos:
 * - button_id: ID del botón que cambió (ButtonID)
 * - state: Estado actual del botón (0 = liberado/LOW, 1 = presionado/HIGH)
 * - timestamp_ms: Timestamp en milisegundos (clock_gettime CLOCK_MONOTONIC)
 * 
 * Tamaño serializado: 10 bytes
 */
struct ButtonMessage {
    uint8_t button_id;   ///< ID del botón (cast seguro desde ButtonID)
    uint8_t state;       ///< Estado del botón: 0 = liberado, 1 = presionado
    uint64_t timestamp_ms; ///< Timestamp en ms (CLOCK_MONOTONIC)

    /**
     * @brief Serializa el mensaje a un buffer
     * @param buffer Buffer donde escribir (debe tener al menos 10 bytes)
     * @return Número de bytes escritos (10)
     */
    size_t serialize(uint8_t* buffer) const;

    /**
     * @brief Deserializa un mensaje desde un buffer
     * @param buffer Buffer con los datos (debe tener al menos 10 bytes)
     * @return Número de bytes leídos (10)
     */
    size_t deserialize(const uint8_t* buffer);
};

// ============================================================================
// Mensajes FSM -> Interfaz
// ============================================================================

/**
 * @struct DisplayMessage
 * @brief Mensaje enviado por la FSM para actualizar los displays, LEDs e indicadores
 * 
 * Campos:
 * - display_id: ID del display/LED a actualizar
 *               1-3: Displays de fogones 1-3
 *               10-11: Displays del timer (decenas y unidades)
 *               20-22: Indicadores de potencia fogones 1-3 (0=apagado, 1=encendido)
 *               30-32: LEDs del timer fogones 1-3 (0=apagado, 1=encendido)
 * - segments: Para displays 1-3 y 10-11: Bitmask de los 7 segmentos
 *             Formato: bit 6=g, 5=f, 4=e, 3=d, 2=c, 1=b, 0=a
 *             Ejemplo: 0x3F = 0b00111111 = segmentos a,b,c,d,e,f (dígito "0")
 *             Para indicadores y LEDs: 0=apagado, 1=encendido
 * 
 * Tamaño serializado: 2 bytes
 */
struct DisplayMessage {
    uint8_t display_id; ///< Identificador del display/LED a actualizar
    uint8_t segments;   ///< Bitmask de segmentos o flag de encendido

    /**
     * @brief Serializa el mensaje a un buffer
     * @param buffer Buffer donde escribir (debe tener al menos 2 bytes)
     * @return Número de bytes escritos (2)
     */
    size_t serialize(uint8_t* buffer) const;

    /**
     * @brief Deserializa un mensaje desde un buffer
     * @param buffer Buffer con los datos (debe tener al menos 2 bytes)
     * @return Número de bytes leídos (2)
     */
    size_t deserialize(const uint8_t* buffer);
};

// ============================================================================
// Constantes de tamaño
// ============================================================================

/** @brief Tamaño serializado (bytes) de ButtonMessage. */
constexpr size_t BUTTON_MESSAGE_SIZE = 10;

/** @brief Tamaño serializado (bytes) de DisplayMessage. */
constexpr size_t DISPLAY_MESSAGE_SIZE = 2;

// ============================================================================
// Tabla de segmentos para dígitos (7 segmentos)
// ============================================================================

/**
 * @brief Tabla de segmentos para cada dígito hexadecimal (0-F)
 * 
 * Nomenclatura estándar de 7 segmentos:
 *  aaa
 * f   b
 *  ggg
 * e   c
 *  ddd
 * 
 * Mapeo de bits:
 * bit 0 = a, bit 1 = b, bit 2 = c, bit 3 = d, bit 4 = e, bit 5 = f, bit 6 = g
 */
extern const uint8_t SEGMENT_TABLE[16];

#endif // MESSAGES_H
