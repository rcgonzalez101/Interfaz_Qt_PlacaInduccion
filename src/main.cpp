/**
 * @file main.cpp
 * @brief Punto de entrada de la aplicación Qt - Interfaz Placa de Inducción
 * 
 * Inicializa la aplicación Qt y crea la ventana principal de la interfaz
 * gráfica para la simulación de una placa de inducción de 3 fogones.
 * 
 * @author Sistema de Interfaz Qt - Placa de Inducción
 * @date Diciembre 2025
 * @version 1.0
 * 
 * @note Contribuciones:
 *       - Corsino: Estructura del proyecto y configuración inicial.
 *       - GitHub Copilot: Implementación del main y configuración de la aplicación Qt.
 */

#include <QApplication>
#include "mainwindow.h"
#include <iostream>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    
#ifdef VERBOSE
    std::cout << "Starting Interfaz Qt Bomba Temporizada..." << std::endl;
#endif
    
    MainWindow window;
    window.show();
    
    return app.exec();
}
