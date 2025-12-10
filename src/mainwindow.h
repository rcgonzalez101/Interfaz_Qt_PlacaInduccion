/**
 * @file mainwindow.h
 * @brief Interfaz gráfica Qt para simulación de placa de inducción de 3 fogones
 * 
 * Define la ventana principal de la interfaz gráfica, incluyendo widgets personalizados
 * (LEDIndicator, PowerIndicator) y la clase MainWindow que gestiona toda la interfaz.
 * 
 * @author Sistema de Interfaz Qt - Placa de Inducción
 * @date Diciembre 2025
 * @version 1.0
 * 
 * @note Contribuciones:
 *       - Corsino: Diseño del layout de 3 fogones, especificación de elementos y reutilización del proyecto BombaTemp.
 *       - GitHub Copilot: Implementación completa de widgets, señales/slots Qt y comunicación con FSM.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPushButton>
#include <QLabel>
#include <QLCDNumber>
#include <QTimer>
#include <QCheckBox>
#include <memory>
#include "posix_mqueue.h"
#include "messages.h"

/**
 * @class LEDIndicator
 * @brief Widget que representa un LED (verde, amarillo, rojo, etc.)
 */
class LEDIndicator : public QLabel {
    Q_OBJECT

public:
    explicit LEDIndicator(const QString& color, QWidget* parent = nullptr, int size = 40);
    
    /**
     * @brief Enciende o apaga el LED
     */
    void setActive(bool active);
    
    /**
     * @brief Obtiene el estado actual del LED
     */
    bool isActive() const { return active; }

private:
    void updateColor();
    QString led_color;
    bool active;
    int led_size;
};

/**
 * @class PowerIndicator
 * @brief Widget que representa un indicador circular de potencia (grande)
 */
class PowerIndicator : public QLabel {
    Q_OBJECT

public:
    explicit PowerIndicator(QWidget* parent = nullptr);
    
    /**
     * @brief Activa o desactiva el indicador de potencia
     */
    void setActive(bool active);
    
    /**
     * @brief Obtiene el estado actual del indicador
     */
    bool isActive() const { return active; }

private:
    void updateAppearance();
    bool active;
};

/**
 * @class MainWindow
 * @brief Ventana principal de la interfaz Qt - Placa de Inducción
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    /**
     * @brief Slot para procesar mensajes desde la FSM
     */
    void processDisplayMessages();
    
    /**
     * @brief Slot para muestrear estado de botones
     */
    void sampleButtonStates();
    
    /**
     * @brief Slot para muestrear estado de sensores de olla
     */
    void samplePotSensors();
    
    // Manejadores de eventos de botones de fogones (3 fogones x 3 botones = 9)
    void onFogon1PlusPressed();
    void onFogon1PlusReleased();
    void onFogon1MinusPressed();
    void onFogon1MinusReleased();
    void onFogon1PPressed();
    void onFogon1PReleased();
    
    void onFogon2PlusPressed();
    void onFogon2PlusReleased();
    void onFogon2MinusPressed();
    void onFogon2MinusReleased();
    void onFogon2PPressed();
    void onFogon2PReleased();
    
    void onFogon3PlusPressed();
    void onFogon3PlusReleased();
    void onFogon3MinusPressed();
    void onFogon3MinusReleased();
    void onFogon3PPressed();
    void onFogon3PReleased();
    
    // Manejadores de botones de control (3 botones)
    void onButtonOnPressed();
    void onButtonOnReleased();
    void onButtonTempPressed();
    void onButtonTempReleased();
    void onButtonBloqPressed();
    void onButtonBloqReleased();

private:
    /**
     * @brief Inicializa las colas de mensajes POSIX
     */
    void initializeMessageQueues();
    
    /**
     * @brief Crea los widgets de la interfaz
     */
    void setupUI();
    
    /**
     * @brief Conecta las señales a los slots
     */
    void connectSignals();
    
    /**
     * @brief Envía un mensaje de botón a la FSM
     */
    void sendButtonMessage(ButtonID button_id, uint8_t state);
    
    /**
     * @brief Envía un mensaje de sensor de olla a la FSM
     */
    void sendPotSensorMessage(uint8_t fogon_id, uint8_t pot_present);
    
    /**
     * @brief Obtiene el timestamp actual en milisegundos
     */
    uint64_t getCurrentTimestampMs() const;
    
    /**
     * @brief Valida un patrón de segmentos y devuelve el carácter correspondiente
     * @param segments Patrón de segmentos de 7 bits
     * @return String con el carácter (0-9, E, P, L) si es válido, "-" si no
     */
    QString segmentsToChar(uint8_t segments) const;
    
    // Colas de mensajes
    std::unique_ptr<MessageQueue> queue_to_fsm;      // Interfaz -> FSM
    std::unique_ptr<MessageQueue> queue_from_fsm;    // FSM -> Interfaz
    
    // Widgets de interfaz - FOGÓN 1
    QPushButton* fogon1_btn_plus;
    QPushButton* fogon1_btn_minus;
    QPushButton* fogon1_btn_p;
    QCheckBox* fogon1_pot_sensor;        // Sensor de olla (toggle con enclavamiento)
    QLCDNumber* fogon1_display;          // Display de 7 segmentos
    PowerIndicator* fogon1_power_indicator;  // Círculo rojo/gris
    
    // Widgets de interfaz - FOGÓN 2
    QPushButton* fogon2_btn_plus;
    QPushButton* fogon2_btn_minus;
    QPushButton* fogon2_btn_p;
    QCheckBox* fogon2_pot_sensor;
    QLCDNumber* fogon2_display;
    PowerIndicator* fogon2_power_indicator;
    
    // Widgets de interfaz - FOGÓN 3
    QPushButton* fogon3_btn_plus;
    QPushButton* fogon3_btn_minus;
    QPushButton* fogon3_btn_p;
    QCheckBox* fogon3_pot_sensor;
    QLCDNumber* fogon3_display;
    PowerIndicator* fogon3_power_indicator;
    
    // Widgets de temporizador
    QLCDNumber* timer_display_tens;      // Dígito de decenas del timer
    QLCDNumber* timer_display_units;     // Dígito de unidades del timer
    LEDIndicator* timer_led_fogon1;      // LED rojo del timer para fogón 1
    LEDIndicator* timer_led_fogon2;      // LED rojo del timer para fogón 2
    LEDIndicator* timer_led_fogon3;      // LED rojo del timer para fogón 3
    
    // Botones de control
    QPushButton* btn_on;                 // Botón ON
    QPushButton* btn_temp;               // Botón TEMP (acceso a temporizador)
    QPushButton* btn_bloq;               // Botón BLOQ (bloqueo)
    
    // Timers
    QTimer* sample_timer;                // Timer para muestreo de botones
    QTimer* display_timer;               // Timer para recibir mensajes de FSM
    QTimer* pot_sensor_timer;            // Timer para enviar estado de sensores de olla
    
    // Estado actual de botones (para detectar cambios)
    // Fogón 1
    bool fogon1_plus_state;
    bool fogon1_minus_state;
    bool fogon1_p_state;
    // Fogón 2
    bool fogon2_plus_state;
    bool fogon2_minus_state;
    bool fogon2_p_state;
    // Fogón 3
    bool fogon3_plus_state;
    bool fogon3_minus_state;
    bool fogon3_p_state;
    // Botones de control
    bool btn_on_state;
    bool btn_temp_state;
    bool btn_bloq_state;
    
    // Estado previo de sensores de olla (para detectar cambios)
    bool fogon1_pot_prev_state;
    bool fogon2_pot_prev_state;
    bool fogon3_pot_prev_state;
};

#endif // MAINWINDOW_H
