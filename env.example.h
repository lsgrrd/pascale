// Copy this file to env.h and fill in your own values.
// env.h is ignored by git so credentials never get committed.

#define scaleSetup 452.67f  // Starting point. Calibrating from the menu replaces it
#define maxTemp 135
#define minTemp 85
#define steamTemp 127
#define optimalMax 98
#define optimalMin 90
#define graphScale 5

// Cuatro botones táctiles (PCB de pcb_tht). Con false, o sin esta línea, la tara es un botón de GPIO 14 a GND
#define touchButtons false
// #define touchThreshold 1.0f  // % que debe subir la lectura para contar como dedo. Menos = más sensible
// #define touchGlow 40          // Luz de los botones en reposo, 0 a 255. 0 = solo al tocarlos

#define boardName "pascale"        // Nombre en tu red: pascale.local
#define mqttId "pascale"           // Sus temas en MQTT: pascale/state
#define mySsid "your-wifi-ssid"
#define myPassword "your-wifi-password"

// MQTT Configuration
#define mqttServer "192.168.1.100"   // IP del broker MQTT
#define mqttPort 1883                // Puerto MQTT
#define mqttUser ""                  // Usuario MQTT (vacío si no requiere)
#define mqttPassword ""              // Contraseña MQTT (vacío si no requiere)
