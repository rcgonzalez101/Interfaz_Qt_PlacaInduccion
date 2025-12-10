/**
 * @file messages.cpp
 * @brief Implementación de serialización de mensajes para comunicación IPC
 * 
 * Implementa los métodos de serialización y deserialización de las estructuras
 * ButtonMessage y DisplayMessage, utilizando formato little-endian para portabilidad.
 * 
 * @author Sistema de Interfaz Qt - Placa de Inducción
 * @date Diciembre 2025
 * @version 1.0
 * 
 * @note Contribuciones:
 *       - Corsino: Especificación del protocolo binario y tabla de segmentos 7-seg.
 *       - GitHub Copilot: Implementación de métodos de serialización little-endian.
 */

#include "messages.h"

// ============================================================================
// Tabla de segmentos para dígitos 0-9 y A-F (7 segmentos)
// ============================================================================
// Mapeo de bits: bit0=a, bit1=b, bit2=c, bit3=d, bit4=e, bit5=f, bit6=g
//
//  aaa       (bit 0)
// f   b     (bits 5,1)
//  ggg      (bit 6)
// e   c     (bits 4,2)
//  ddd      (bit 3)
//
// Ejemplos:
// '0' = 0x3F = 0b00111111 = a,b,c,d,e,f (sin g)
// '1' = 0x06 = 0b00000110 = b,c
// '8' = 0x7F = 0b01111111 = todos
// '-' = 0x40 = 0b01000000 = solo g

/**
 * @brief Tabla precomputada de segmentos para dígitos hex (0-F) en formato 7 segmentos.
 * @details Cada entrada es una máscara de bits con el layout descrito en el encabezado.
 */
const uint8_t SEGMENT_TABLE[16] = {
    0x3F,  // 0: a,b,c,d,e,f
    0x06,  // 1: b,c
    0x5B,  // 2: a,b,d,e,g
    0x4F,  // 3: a,b,c,d,g
    0x66,  // 4: b,c,f,g
    0x6D,  // 5: a,c,d,f,g
    0x7D,  // 6: a,c,d,e,f,g
    0x07,  // 7: a,b,c
    0x7F,  // 8: a,b,c,d,e,f,g (todos)
    0x6F,  // 9: a,b,c,d,f,g
    0x77,  // A: a,b,c,e,f,g
    0x7C,  // b: c,d,e,f,g
    0x39,  // C: a,d,e,f
    0x5E,  // d: b,c,d,e,g
    0x79,  // E: a,d,e,f,g
    0x71   // F: a,e,f,g
};

// ============================================================================
// ButtonMessage
// ============================================================================

/** @copydoc ButtonMessage::serialize */
size_t ButtonMessage::serialize(uint8_t* buffer) const {
    size_t offset = 0;
    
    // button_id (1 byte)
    buffer[offset++] = button_id;
    
    // state (1 byte)
    buffer[offset++] = state;
    
    // timestamp_ms (8 bytes, little-endian)
    for (int i = 0; i < 8; ++i) {
        buffer[offset++] = static_cast<uint8_t>((timestamp_ms >> (i * 8)) & 0xFF);
    }
    
    return offset;  // Debe ser 10
}

/** @copydoc ButtonMessage::deserialize */
size_t ButtonMessage::deserialize(const uint8_t* buffer) {
    size_t offset = 0;
    
    // button_id (1 byte)
    button_id = buffer[offset++];
    
    // state (1 byte)
    state = buffer[offset++];
    
    // timestamp_ms (8 bytes, little-endian)
    timestamp_ms = 0;
    for (int i = 0; i < 8; ++i) {
        timestamp_ms |= (static_cast<uint64_t>(buffer[offset++]) << (i * 8));
    }
    
    return offset;  // Debe ser 10
}

// ============================================================================
// DisplayMessage
// ============================================================================

/** @copydoc DisplayMessage::serialize */
size_t DisplayMessage::serialize(uint8_t* buffer) const {
    size_t offset = 0;
    
    // display_id (1 byte)
    buffer[offset++] = display_id;
    
    // segments (1 byte)
    buffer[offset++] = segments;
    
    return offset;  // Debe ser 2
}

/** @copydoc DisplayMessage::deserialize */
size_t DisplayMessage::deserialize(const uint8_t* buffer) {
    size_t offset = 0;
    
    // display_id (1 byte)
    display_id = buffer[offset++];
    
    // segments (1 byte)
    segments = buffer[offset++];
    
    return offset;  // Debe ser 2
}
