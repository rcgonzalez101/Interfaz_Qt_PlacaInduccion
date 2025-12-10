/**
 * @file mainwindow.cpp
 * @brief Implementación de la interfaz gráfica Qt para placa de inducción
 * 
 * Implementa toda la lógica de la interfaz gráfica, incluyendo:
 * - Widgets personalizados (LEDIndicator, PowerIndicator)
 * - Layout de 3 fogones con controles independientes
 * - Comunicación bidireccional con FSM mediante colas POSIX
 * - Manejo de eventos de botones y sensores
 * 
 * @author Sistema de Interfaz Qt - Placa de Inducción
 * @date Diciembre 2025
 * @version 1.0
 * 
 * @note Contribuciones:
 *       - Corsino: Arquitectura general, reutilización de código del proyecto BombaTemp y diseño del UI.
 *       - GitHub Copilot: Implementación de setupUI(), conectores de señales, procesamiento de mensajes y lógica de timers.
 */

#include "mainwindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QApplication>
#include <QMessageBox>
#include <QCloseEvent>
#include <QGridLayout>
#include <ctime>
#include <iostream>

// ============================================================================
// LEDIndicator
// ============================================================================

LEDIndicator::LEDIndicator(const QString& color, QWidget* parent, int size)
    : QLabel(parent), led_color(color), active(false), led_size(size)
{
    setMinimumSize(led_size, led_size);
    setMaximumSize(led_size, led_size);
    setAlignment(Qt::AlignCenter);
    updateColor();
}

void LEDIndicator::setActive(bool active_state)
{
    if (active != active_state) {
        active = active_state;
        updateColor();
    }
}

void LEDIndicator::updateColor()
{
    QString style;
    int radius = led_size / 2;
    
    if (active) {
        if (led_color == "green") {
            style = QString("background-color: #00FF00; border-radius: %1px; border: 2px solid #00AA00;").arg(radius);
        } else if (led_color == "yellow") {
            style = QString("background-color: #FFFF00; border-radius: %1px; border: 2px solid #AAAA00;").arg(radius);
        } else if (led_color == "red") {
            style = QString("background-color: #FF0000; border-radius: %1px; border: 2px solid #AA0000;").arg(radius);
        }
    } else {
        if (led_color == "green") {
            style = QString("background-color: #003300; border-radius: %1px; border: 2px solid #001100;").arg(radius);
        } else if (led_color == "yellow") {
            style = QString("background-color: #333300; border-radius: %1px; border: 2px solid #111100;").arg(radius);
        } else if (led_color == "red") {
            style = QString("background-color: #330000; border-radius: %1px; border: 2px solid #110000;").arg(radius);
        }
    }
    setStyleSheet(style);
}

// ============================================================================
// PowerIndicator
// ============================================================================

PowerIndicator::PowerIndicator(QWidget* parent)
    : QLabel(parent), active(false)
{
    setMinimumSize(80, 80);
    setMaximumSize(80, 80);
    setAlignment(Qt::AlignCenter);
    updateAppearance();
}

void PowerIndicator::setActive(bool active_state)
{
    if (active != active_state) {
        active = active_state;
        updateAppearance();
    }
}

void PowerIndicator::updateAppearance()
{
    QString style;
    if (active) {
        // Rojo brillante cuando está activo
        style = "background-color: #FF0000; border-radius: 40px; border: 3px solid #AA0000;";
    } else {
        // Gris apagado cuando está inactivo
        style = "background-color: #404040; border-radius: 40px; border: 3px solid #202020;";
    }
    setStyleSheet(style);
}

// ============================================================================
// MainWindow
// ============================================================================

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      queue_to_fsm(nullptr),
      queue_from_fsm(nullptr),
      // Inicializar estados de botones fogón 1
      fogon1_plus_state(false),
      fogon1_minus_state(false),
      fogon1_p_state(false),
      // Inicializar estados de botones fogón 2
      fogon2_plus_state(false),
      fogon2_minus_state(false),
      fogon2_p_state(false),
      // Inicializar estados de botones fogón 3
      fogon3_plus_state(false),
      fogon3_minus_state(false),
      fogon3_p_state(false),
      // Inicializar estados de botones de control
      btn_on_state(false),
      btn_temp_state(false),
      btn_bloq_state(false),
      // Inicializar estados previos de sensores
      fogon1_pot_prev_state(false),
      fogon2_pot_prev_state(false),
      fogon3_pot_prev_state(false)
{
    setWindowTitle("Interfaz Placa de Inducción - 3 Fogones");
    setGeometry(100, 100, 900, 700);
    
    try {
        initializeMessageQueues();
        setupUI();
        connectSignals();
        
        // Iniciar timers
        sample_timer->start(50);        // Muestreo de botones cada 50ms
        display_timer->start(100);      // Procesar mensajes cada 100ms
        pot_sensor_timer->start(200);   // Enviar estado sensores cada 200ms
        
#ifdef VERBOSE
        std::cout << "Interface started successfully" << std::endl;
#endif
    } catch (const std::exception& e) {
        QMessageBox::critical(this, "Error", 
            QString("Error initializing interface: ") + e.what());
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

MainWindow::~MainWindow()
{
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // Detener timers
    if (sample_timer) sample_timer->stop();
    if (display_timer) display_timer->stop();
    if (pot_sensor_timer) pot_sensor_timer->stop();
    
    // Cerrar colas
    queue_to_fsm.reset();
    queue_from_fsm.reset();
    
#ifdef VERBOSE
    std::cout << "Interface closed" << std::endl;
#endif
    
    event->accept();
}

void MainWindow::initializeMessageQueues()
{
    const char* queue_to_fsm_name = "/queue_interface_to_fsm";
    const char* queue_from_fsm_name = "/queue_fsm_to_interface";
    
    // Crear cola de envío (interfaz -> FSM)
    queue_to_fsm = std::make_unique<MessageQueue>(
        queue_to_fsm_name,
        MessageQueue::Mode::WRITE_ONLY,
        true,  // create
        10,    // max_messages
        sizeof(ButtonMessage)  // message_size
    );
    
    // Crear cola de recepción (FSM -> interfaz)
    queue_from_fsm = std::make_unique<MessageQueue>(
        queue_from_fsm_name,
        MessageQueue::Mode::READ_ONLY,
        true,  // create
        10,    // max_messages
        sizeof(DisplayMessage)  // message_size
    );
    
#ifdef VERBOSE
    std::cout << "Message queues initialized" << std::endl;
#endif
}

void MainWindow::setupUI()
{
    // Widget central
    QWidget* central_widget = new QWidget(this);
    setCentralWidget(central_widget);
    
    // Layout principal vertical
    QVBoxLayout* main_layout = new QVBoxLayout(central_widget);
    main_layout->setSpacing(20);
    main_layout->setContentsMargins(20, 20, 20, 20);
    
    // ========================================================================
    // SECCIÓN DE FOGONES (3 fogones en horizontal)
    // ========================================================================
    QHBoxLayout* fogones_layout = new QHBoxLayout();
    fogones_layout->setSpacing(30);
    
    // --- FOGÓN 1 ---
    QGroupBox* fogon1_group = new QGroupBox("Fogón 1", central_widget);
    QVBoxLayout* fogon1_layout = new QVBoxLayout(fogon1_group);
    fogon1_layout->setAlignment(Qt::AlignCenter);
    
    // Indicador de potencia (círculo grande)
    fogon1_power_indicator = new PowerIndicator(fogon1_group);
    fogon1_layout->addWidget(fogon1_power_indicator, 0, Qt::AlignCenter);
    
    // Display de 7 segmentos
    fogon1_display = new QLCDNumber(1, fogon1_group);
    fogon1_display->setSegmentStyle(QLCDNumber::Flat);
    fogon1_display->setMinimumHeight(60);
    fogon1_display->display(0);
    fogon1_layout->addWidget(fogon1_display);
    
    // Botones + - P
    QHBoxLayout* fogon1_buttons_layout = new QHBoxLayout();
    fogon1_btn_plus = new QPushButton("+", fogon1_group);
    fogon1_btn_minus = new QPushButton("-", fogon1_group);
    fogon1_btn_p = new QPushButton("P", fogon1_group);
    fogon1_btn_plus->setMinimumSize(50, 40);
    fogon1_btn_minus->setMinimumSize(50, 40);
    fogon1_btn_p->setMinimumSize(50, 40);
    fogon1_buttons_layout->addWidget(fogon1_btn_plus);
    fogon1_buttons_layout->addWidget(fogon1_btn_minus);
    fogon1_buttons_layout->addWidget(fogon1_btn_p);
    fogon1_layout->addLayout(fogon1_buttons_layout);
    
    // Sensor de olla (checkbox con enclavamiento)
    fogon1_pot_sensor = new QCheckBox("Olla presente", fogon1_group);
    fogon1_pot_sensor->setChecked(false);
    fogon1_layout->addWidget(fogon1_pot_sensor, 0, Qt::AlignCenter);
    
    fogones_layout->addWidget(fogon1_group);
    
    // --- FOGÓN 2 ---
    QGroupBox* fogon2_group = new QGroupBox("Fogón 2", central_widget);
    QVBoxLayout* fogon2_layout = new QVBoxLayout(fogon2_group);
    fogon2_layout->setAlignment(Qt::AlignCenter);
    
    fogon2_power_indicator = new PowerIndicator(fogon2_group);
    fogon2_layout->addWidget(fogon2_power_indicator, 0, Qt::AlignCenter);
    
    fogon2_display = new QLCDNumber(1, fogon2_group);
    fogon2_display->setSegmentStyle(QLCDNumber::Flat);
    fogon2_display->setMinimumHeight(60);
    fogon2_display->display(0);
    fogon2_layout->addWidget(fogon2_display);
    
    QHBoxLayout* fogon2_buttons_layout = new QHBoxLayout();
    fogon2_btn_plus = new QPushButton("+", fogon2_group);
    fogon2_btn_minus = new QPushButton("-", fogon2_group);
    fogon2_btn_p = new QPushButton("P", fogon2_group);
    fogon2_btn_plus->setMinimumSize(50, 40);
    fogon2_btn_minus->setMinimumSize(50, 40);
    fogon2_btn_p->setMinimumSize(50, 40);
    fogon2_buttons_layout->addWidget(fogon2_btn_plus);
    fogon2_buttons_layout->addWidget(fogon2_btn_minus);
    fogon2_buttons_layout->addWidget(fogon2_btn_p);
    fogon2_layout->addLayout(fogon2_buttons_layout);
    
    fogon2_pot_sensor = new QCheckBox("Olla presente", fogon2_group);
    fogon2_pot_sensor->setChecked(false);
    fogon2_layout->addWidget(fogon2_pot_sensor, 0, Qt::AlignCenter);
    
    fogones_layout->addWidget(fogon2_group);
    
    // --- FOGÓN 3 ---
    QGroupBox* fogon3_group = new QGroupBox("Fogón 3", central_widget);
    QVBoxLayout* fogon3_layout = new QVBoxLayout(fogon3_group);
    fogon3_layout->setAlignment(Qt::AlignCenter);
    
    fogon3_power_indicator = new PowerIndicator(fogon3_group);
    fogon3_layout->addWidget(fogon3_power_indicator, 0, Qt::AlignCenter);
    
    fogon3_display = new QLCDNumber(1, fogon3_group);
    fogon3_display->setSegmentStyle(QLCDNumber::Flat);
    fogon3_display->setMinimumHeight(60);
    fogon3_display->display(0);
    fogon3_layout->addWidget(fogon3_display);
    
    QHBoxLayout* fogon3_buttons_layout = new QHBoxLayout();
    fogon3_btn_plus = new QPushButton("+", fogon3_group);
    fogon3_btn_minus = new QPushButton("-", fogon3_group);
    fogon3_btn_p = new QPushButton("P", fogon3_group);
    fogon3_btn_plus->setMinimumSize(50, 40);
    fogon3_btn_minus->setMinimumSize(50, 40);
    fogon3_btn_p->setMinimumSize(50, 40);
    fogon3_buttons_layout->addWidget(fogon3_btn_plus);
    fogon3_buttons_layout->addWidget(fogon3_btn_minus);
    fogon3_buttons_layout->addWidget(fogon3_btn_p);
    fogon3_layout->addLayout(fogon3_buttons_layout);
    
    fogon3_pot_sensor = new QCheckBox("Olla presente", fogon3_group);
    fogon3_pot_sensor->setChecked(false);
    fogon3_layout->addWidget(fogon3_pot_sensor, 0, Qt::AlignCenter);
    
    fogones_layout->addWidget(fogon3_group);
    
    main_layout->addLayout(fogones_layout);
    
    // ========================================================================
    // SECCIÓN DE TEMPORIZADOR Y CONTROLES
    // ========================================================================
    QGroupBox* control_group = new QGroupBox("Panel de Control", central_widget);
    QVBoxLayout* control_layout = new QVBoxLayout(control_group);
    
    // --- Temporizador (2 displays centrados) ---
    QGroupBox* timer_group = new QGroupBox("Temporizador", control_group);
    QHBoxLayout* timer_layout = new QHBoxLayout(timer_group);
    
    // Displays del timer centrados y más grandes
    QHBoxLayout* timer_displays_layout = new QHBoxLayout();
    timer_displays_layout->setSpacing(15);
    timer_displays_layout->setAlignment(Qt::AlignCenter);
    
    timer_display_tens = new QLCDNumber(1, timer_group);
    timer_display_tens->setSegmentStyle(QLCDNumber::Flat);
    timer_display_tens->setMinimumSize(90, 110);
    timer_display_tens->display(0);
    
    timer_display_units = new QLCDNumber(1, timer_group);
    timer_display_units->setSegmentStyle(QLCDNumber::Flat);
    timer_display_units->setMinimumSize(90, 110);
    timer_display_units->display(0);
    
    timer_displays_layout->addWidget(timer_display_tens);
    timer_displays_layout->addWidget(timer_display_units);
    
    timer_layout->addStretch();
    timer_layout->addLayout(timer_displays_layout);
    timer_layout->addStretch();
    control_layout->addWidget(timer_group);

    // LEDs del timer en fila horizontal (entre displays y botones)
    QHBoxLayout* timer_leds_row = new QHBoxLayout();
    timer_leds_row->setSpacing(25);
    timer_leds_row->setAlignment(Qt::AlignCenter);

    QLabel* led1_label = new QLabel("F1:", control_group);
    timer_led_fogon1 = new LEDIndicator("red", control_group, 28);
    timer_leds_row->addWidget(led1_label);
    timer_leds_row->addWidget(timer_led_fogon1);

    QLabel* led2_label = new QLabel("F2:", control_group);
    timer_led_fogon2 = new LEDIndicator("red", control_group, 28);
    timer_leds_row->addWidget(led2_label);
    timer_leds_row->addWidget(timer_led_fogon2);

    QLabel* led3_label = new QLabel("F3:", control_group);
    timer_led_fogon3 = new LEDIndicator("red", control_group, 28);
    timer_leds_row->addWidget(led3_label);
    timer_leds_row->addWidget(timer_led_fogon3);

    control_layout->addLayout(timer_leds_row);
    
    // --- Botones de control (ON, TEMP, BLOQ) ---
    QHBoxLayout* control_buttons_layout = new QHBoxLayout();
    control_buttons_layout->setSpacing(20);
    
    btn_on = new QPushButton("ON", control_group);
    btn_on->setMinimumSize(100, 50);
    btn_on->setStyleSheet("font-size: 16px; font-weight: bold;");
    
    btn_temp = new QPushButton("⏱\nTEMP", control_group);
    btn_temp->setMinimumSize(100, 50);
    btn_temp->setStyleSheet("font-size: 14px;");
    
    btn_bloq = new QPushButton("🔒\nBLOQ", control_group);
    btn_bloq->setMinimumSize(100, 50);
    btn_bloq->setStyleSheet("font-size: 14px;");
    
    control_buttons_layout->addStretch();
    control_buttons_layout->addWidget(btn_on);
    control_buttons_layout->addWidget(btn_temp);
    control_buttons_layout->addWidget(btn_bloq);
    control_buttons_layout->addStretch();
    
    control_layout->addLayout(control_buttons_layout);
    
    main_layout->addWidget(control_group);
    
    // ========================================================================
    // TIMERS
    // ========================================================================
    sample_timer = new QTimer(this);
    display_timer = new QTimer(this);
    pot_sensor_timer = new QTimer(this);
    
#ifdef VERBOSE
    std::cout << "UI setup complete" << std::endl;
#endif
}

void MainWindow::connectSignals()
{
    // Conectar timers
    connect(sample_timer, &QTimer::timeout, this, &MainWindow::sampleButtonStates);
    connect(display_timer, &QTimer::timeout, this, &MainWindow::processDisplayMessages);
    connect(pot_sensor_timer, &QTimer::timeout, this, &MainWindow::samplePotSensors);
    
    // Conectar botones de fogón 1
    connect(fogon1_btn_plus, &QPushButton::pressed, this, &MainWindow::onFogon1PlusPressed);
    connect(fogon1_btn_plus, &QPushButton::released, this, &MainWindow::onFogon1PlusReleased);
    connect(fogon1_btn_minus, &QPushButton::pressed, this, &MainWindow::onFogon1MinusPressed);
    connect(fogon1_btn_minus, &QPushButton::released, this, &MainWindow::onFogon1MinusReleased);
    connect(fogon1_btn_p, &QPushButton::pressed, this, &MainWindow::onFogon1PPressed);
    connect(fogon1_btn_p, &QPushButton::released, this, &MainWindow::onFogon1PReleased);
    
    // Conectar botones de fogón 2
    connect(fogon2_btn_plus, &QPushButton::pressed, this, &MainWindow::onFogon2PlusPressed);
    connect(fogon2_btn_plus, &QPushButton::released, this, &MainWindow::onFogon2PlusReleased);
    connect(fogon2_btn_minus, &QPushButton::pressed, this, &MainWindow::onFogon2MinusPressed);
    connect(fogon2_btn_minus, &QPushButton::released, this, &MainWindow::onFogon2MinusReleased);
    connect(fogon2_btn_p, &QPushButton::pressed, this, &MainWindow::onFogon2PPressed);
    connect(fogon2_btn_p, &QPushButton::released, this, &MainWindow::onFogon2PReleased);
    
    // Conectar botones de fogón 3
    connect(fogon3_btn_plus, &QPushButton::pressed, this, &MainWindow::onFogon3PlusPressed);
    connect(fogon3_btn_plus, &QPushButton::released, this, &MainWindow::onFogon3PlusReleased);
    connect(fogon3_btn_minus, &QPushButton::pressed, this, &MainWindow::onFogon3MinusPressed);
    connect(fogon3_btn_minus, &QPushButton::released, this, &MainWindow::onFogon3MinusReleased);
    connect(fogon3_btn_p, &QPushButton::pressed, this, &MainWindow::onFogon3PPressed);
    connect(fogon3_btn_p, &QPushButton::released, this, &MainWindow::onFogon3PReleased);
    
    // Conectar botones de control
    connect(btn_on, &QPushButton::pressed, this, &MainWindow::onButtonOnPressed);
    connect(btn_on, &QPushButton::released, this, &MainWindow::onButtonOnReleased);
    connect(btn_temp, &QPushButton::pressed, this, &MainWindow::onButtonTempPressed);
    connect(btn_temp, &QPushButton::released, this, &MainWindow::onButtonTempReleased);
    connect(btn_bloq, &QPushButton::pressed, this, &MainWindow::onButtonBloqPressed);
    connect(btn_bloq, &QPushButton::released, this, &MainWindow::onButtonBloqReleased);
    
#ifdef VERBOSE
    std::cout << "Signals connected" << std::endl;
#endif
}

// ============================================================================
// SLOTS DE MUESTREO
// ============================================================================

void MainWindow::sampleButtonStates()
{
    // Este método se ejecuta periódicamente para detectar cambios de estado
    // En este caso, los botones ya envían eventos pressed/released
    // pero esto sirve como backup o para polling si fuera necesario
}

void MainWindow::samplePotSensors()
{
    // Muestrear sensores de olla y enviar si hay cambios
    bool fogon1_current = fogon1_pot_sensor->isChecked();
    bool fogon2_current = fogon2_pot_sensor->isChecked();
    bool fogon3_current = fogon3_pot_sensor->isChecked();
    
    // Enviar siempre el estado actual (la FSM decidirá si ha cambiado)
    sendPotSensorMessage(1, fogon1_current ? 1 : 0);
    sendPotSensorMessage(2, fogon2_current ? 1 : 0);
    sendPotSensorMessage(3, fogon3_current ? 1 : 0);
    
    fogon1_pot_prev_state = fogon1_current;
    fogon2_pot_prev_state = fogon2_current;
    fogon3_pot_prev_state = fogon3_current;
}

void MainWindow::processDisplayMessages()
{
    if (!queue_from_fsm) return;
    
    DisplayMessage msg;
    uint8_t buffer[DISPLAY_MESSAGE_SIZE];
    while (queue_from_fsm->receive(buffer, sizeof(buffer)) > 0) {
        msg.deserialize(buffer);
        
#ifdef VERBOSE
        std::cout << "Received display message: display_id=" << (int)msg.display_id 
                  << " segments=0x" << std::hex << (int)msg.segments << std::dec << std::endl;
#endif
        
        // Procesar según el display_id
        // Asumimos que la FSM envía:
        // - display_id 1-3: displays de fogones 1-3
        // - display_id 10-11: displays del timer (decenas y unidades)
        // - display_id 20-22: indicadores de potencia fogones 1-3
        // - display_id 30-32: LEDs del timer fogones 1-3
        
        if (msg.display_id == 1) {
            // Display fogón 1
            QString value = segmentsToChar(msg.segments);
            if (value != "-") {
                fogon1_display->display(value);
            }
        } else if (msg.display_id == 2) {
            // Display fogón 2
            QString value = segmentsToChar(msg.segments);
            if (value != "-") {
                fogon2_display->display(value);
            }
        } else if (msg.display_id == 3) {
            // Display fogón 3
            QString value = segmentsToChar(msg.segments);
            if (value != "-") {
                fogon3_display->display(value);
            }
        } else if (msg.display_id == 10) {
            // Timer decenas
            QString value = segmentsToChar(msg.segments);
            if (value != "-") {
                timer_display_tens->display(value);
            }
        } else if (msg.display_id == 11) {
            // Timer unidades
            QString value = segmentsToChar(msg.segments);
            if (value != "-") {
                timer_display_units->display(value);
            }
        } else if (msg.display_id == 20) {
            // Indicador de potencia fogón 1
            fogon1_power_indicator->setActive(msg.segments != 0);
        } else if (msg.display_id == 21) {
            // Indicador de potencia fogón 2
            fogon2_power_indicator->setActive(msg.segments != 0);
        } else if (msg.display_id == 22) {
            // Indicador de potencia fogón 3
            fogon3_power_indicator->setActive(msg.segments != 0);
        } else if (msg.display_id == 30) {
            // LED timer fogón 1
            timer_led_fogon1->setActive(msg.segments != 0);
        } else if (msg.display_id == 31) {
            // LED timer fogón 2
            timer_led_fogon2->setActive(msg.segments != 0);
        } else if (msg.display_id == 32) {
            // LED timer fogón 3
            timer_led_fogon3->setActive(msg.segments != 0);
        }
    }
}

// ============================================================================
// SLOTS DE BOTONES - FOGÓN 1
// ============================================================================

void MainWindow::onFogon1PlusPressed()
{
    fogon1_plus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON1_PLUS, 1);
}

void MainWindow::onFogon1PlusReleased()
{
    fogon1_plus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON1_PLUS, 0);
}

void MainWindow::onFogon1MinusPressed()
{
    fogon1_minus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON1_MINUS, 1);
}

void MainWindow::onFogon1MinusReleased()
{
    fogon1_minus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON1_MINUS, 0);
}

void MainWindow::onFogon1PPressed()
{
    fogon1_p_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON1_P, 1);
}

void MainWindow::onFogon1PReleased()
{
    fogon1_p_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON1_P, 0);
}

// ============================================================================
// SLOTS DE BOTONES - FOGÓN 2
// ============================================================================

void MainWindow::onFogon2PlusPressed()
{
    fogon2_plus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON2_PLUS, 1);
}

void MainWindow::onFogon2PlusReleased()
{
    fogon2_plus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON2_PLUS, 0);
}

void MainWindow::onFogon2MinusPressed()
{
    fogon2_minus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON2_MINUS, 1);
}

void MainWindow::onFogon2MinusReleased()
{
    fogon2_minus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON2_MINUS, 0);
}

void MainWindow::onFogon2PPressed()
{
    fogon2_p_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON2_P, 1);
}

void MainWindow::onFogon2PReleased()
{
    fogon2_p_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON2_P, 0);
}

// ============================================================================
// SLOTS DE BOTONES - FOGÓN 3
// ============================================================================

void MainWindow::onFogon3PlusPressed()
{
    fogon3_plus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON3_PLUS, 1);
}

void MainWindow::onFogon3PlusReleased()
{
    fogon3_plus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON3_PLUS, 0);
}

void MainWindow::onFogon3MinusPressed()
{
    fogon3_minus_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON3_MINUS, 1);
}

void MainWindow::onFogon3MinusReleased()
{
    fogon3_minus_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON3_MINUS, 0);
}

void MainWindow::onFogon3PPressed()
{
    fogon3_p_state = true;
    sendButtonMessage(ButtonID::BTN_FOGON3_P, 1);
}

void MainWindow::onFogon3PReleased()
{
    fogon3_p_state = false;
    sendButtonMessage(ButtonID::BTN_FOGON3_P, 0);
}

// ============================================================================
// SLOTS DE BOTONES - CONTROL
// ============================================================================

void MainWindow::onButtonOnPressed()
{
    btn_on_state = true;
    sendButtonMessage(ButtonID::BTN_ON, 1);
}

void MainWindow::onButtonOnReleased()
{
    btn_on_state = false;
    sendButtonMessage(ButtonID::BTN_ON, 0);
}

void MainWindow::onButtonTempPressed()
{
    btn_temp_state = true;
    sendButtonMessage(ButtonID::BTN_TEMP, 1);
}

void MainWindow::onButtonTempReleased()
{
    btn_temp_state = false;
    sendButtonMessage(ButtonID::BTN_TEMP, 0);
}

void MainWindow::onButtonBloqPressed()
{
    btn_bloq_state = true;
    sendButtonMessage(ButtonID::BTN_BLOQ, 1);
}

void MainWindow::onButtonBloqReleased()
{
    btn_bloq_state = false;
    sendButtonMessage(ButtonID::BTN_BLOQ, 0);
}

// ============================================================================
// MÉTODOS AUXILIARES
// ============================================================================

void MainWindow::sendButtonMessage(ButtonID button_id, uint8_t state)
{
    if (!queue_to_fsm) return;
    
    ButtonMessage msg;
    msg.button_id = static_cast<uint8_t>(button_id);
    msg.state = state;
    msg.timestamp_ms = getCurrentTimestampMs();
    
    uint8_t buffer[BUTTON_MESSAGE_SIZE];
    msg.serialize(buffer);
    
    try {
        queue_to_fsm->send(buffer, sizeof(buffer), 0);
        
#ifdef VERBOSE
        std::cout << "Sent button message: button_id=" << (int)button_id 
                  << " state=" << (int)state << std::endl;
#endif
    } catch (const std::exception& e) {
        // Mensaje solo en compilaciones VERBOSE para evitar ruido en uso normal
#ifdef VERBOSE
        std::cerr << "Error sending button message: " << e.what() << std::endl;
#endif
    }
}

void MainWindow::sendPotSensorMessage(uint8_t fogon_id, uint8_t pot_present)
{
    if (!queue_to_fsm) return;
    
    // Usamos ButtonID especiales para los sensores de olla
    // BTN_SENSOR_POT1, BTN_SENSOR_POT2, BTN_SENSOR_POT3
    ButtonID sensor_id;
    if (fogon_id == 1) sensor_id = ButtonID::BTN_SENSOR_POT1;
    else if (fogon_id == 2) sensor_id = ButtonID::BTN_SENSOR_POT2;
    else if (fogon_id == 3) sensor_id = ButtonID::BTN_SENSOR_POT3;
    else return;
    
    ButtonMessage msg;
    msg.button_id = static_cast<uint8_t>(sensor_id);
    msg.state = pot_present;
    msg.timestamp_ms = getCurrentTimestampMs();
    
    uint8_t buffer[BUTTON_MESSAGE_SIZE];
    msg.serialize(buffer);
    
    try {
        queue_to_fsm->send(buffer, sizeof(buffer), 0);
        
#ifdef VERBOSE
        std::cout << "Sent pot sensor message: fogon=" << (int)fogon_id 
                  << " pot_present=" << (int)pot_present << std::endl;
#endif
    } catch (const std::exception& e) {
        // Mensaje solo en compilaciones VERBOSE para evitar ruido en uso normal
#ifdef VERBOSE
        std::cerr << "Error sending pot sensor message: " << e.what() << std::endl;
#endif
    }
}

uint64_t MainWindow::getCurrentTimestampMs() const
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000ULL + 
           static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL;
}

QString MainWindow::segmentsToChar(uint8_t segments) const
{
    // Tabla de patrones de 7 segmentos
    // Bits: gfedcba (bit 7 no usado, bits 6-0 corresponden a segmentos)
    //
    //   aaa
    //  f   b
    //   ggg
    //  e   c
    //   ddd
    
    // Dígitos 0-9
    if (segments == 0b00111111) return "0";  // abcdef
    if (segments == 0b00000110) return "1";  // bc
    if (segments == 0b01011011) return "2";  // abdeg
    if (segments == 0b01001111) return "3";  // abcdg
    if (segments == 0b01100110) return "4";  // bcfg
    if (segments == 0b01101101) return "5";  // acdfg
    if (segments == 0b01111101) return "6";  // acdefg
    if (segments == 0b00000111) return "7";  // abc
    if (segments == 0b01111111) return "8";  // abcdefg
    if (segments == 0b01101111) return "9";  // abcdfg
    
    // Letras especiales
    if (segments == 0b01111001) return "E";  // adefg
    if (segments == 0b01110011) return "P";  // abefg
    if (segments == 0b00111000) return "L";  // def
    
    // Patrón desconocido
    return "-";
}
