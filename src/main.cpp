#include "Zigbee.h"

// LED_BUILTIN is already defined as 15 for XIAO ESP32C6

// Relay pin - adjust this to match your actual hardware
// Common XIAO ESP32C6 GPIO pins: 2, 3, 4, 5, 6, 7, 21
#define PIR_PIN 0

// Defer PIR updates from ISR to loop (never call Zigbee APIs in an ISR)
volatile bool g_pirChanged = false;
volatile uint32_t g_pirLastIsrMs = 0;

// Zigbee endpoint number (arbitrary, e.g. 1)
#define ZIGBEE_PIR_ENDPOINT 1
#define ZIGBEE_LED_ENDPOINT 10

// Create a ZigbeeLight object on the chosen endpoint
ZigbeeLight zbLight(ZIGBEE_LED_ENDPOINT);
ZigbeeOccupancySensor zbOccupancySensor(ZIGBEE_PIR_ENDPOINT);

/**
 * Sets the relay state:
 * @param state true = ON (HIGH), false = OFF (LOW)
 */
void setRelay(bool state)
{
  Serial.printf("*** Zigbee command received! Setting relay to %s ***\n", state ? "ON" : "OFF");

  // Control both built-in LED and relay for testing
  digitalWrite(LED_BUILTIN, state ? HIGH : LOW);

  Serial.printf("LED_BUILTIN (GPIO %d): %s\n", LED_BUILTIN, state ? "HIGH" : "LOW");
}

// Interrupt service routine for PIR sensor
void IRAM_ATTR onPIRChange()
{
  // Just flag the change. Avoid Serial and Zigbee calls in ISR context.
  g_pirChanged = true;
  g_pirLastIsrMs = millis();
}

void setup()
{
  // Initialize serial first for debugging
  Serial.begin(115200);
  delay(500); // Give serial time to initialize
  Serial.println("\n\n=== Starting Zigbee Relay Example ===");

  // Initialize I/O
  pinMode(LED_BUILTIN, OUTPUT);
  // Use INPUT or INPUT_PULLUP/INPUT_PULLDOWN depending on your PIR wiring
  pinMode(PIR_PIN, INPUT);

  // Attach interrupt to get immediate updates from PIR (handled later in loop)
  attachInterrupt(digitalPinToInterrupt(PIR_PIN), onPIRChange, CHANGE);

  // Test both outputs at startup
  Serial.println("Testing outputs...");
  digitalWrite(LED_BUILTIN, HIGH);
  delay(500);
  digitalWrite(LED_BUILTIN, LOW);
  Serial.println("Output test complete.");

  zbLight.setManufacturerAndModel("ART", "CDM01");
  zbLight.onLightChange(setRelay);

  zbOccupancySensor.setManufacturerAndModel("ART", "CDM01");                               // Required only for main endpoint as HA will only use one
  zbOccupancySensor.setSensorType(ESP_ZB_ZCL_OCCUPANCY_SENSING_OCCUPANCY_SENSOR_TYPE_PIR); // PIR sensor type
  // Add battery/power cluster before registering endpoint (80% @3.0V example)
  zbOccupancySensor.setPowerSource(ZB_POWER_SOURCE_BATTERY, 100 /*%*/, 30 /*3.0V*/);

  // Register the ZigbeeLight endpoint with the Zigbee stack
  Zigbee.addEndpoint(&zbLight);
  Zigbee.addEndpoint(&zbOccupancySensor);

  // Initialize Zigbee (default: End Device mode)
  Serial.println("Initializing Zigbee...");
  if (!Zigbee.begin())
  {
    // If Zigbee fails to start, restart the device
    Serial.println("Zigbee initialization failed! Restarting...");
    delay(1000);
    ESP.restart();
  }

  Serial.println("Zigbee initialized successfully.");
  // Wait until the device connects to the Zigbee network
  while (!Zigbee.connected())
  {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\n=== Zigbee connected to network! ===");
  Serial.println("Ready to receive commands from Home Assistant.");

  // Now that the stack is running, initialize occupancy attribute once
  bool initialOcc = digitalRead(PIR_PIN);
  zbOccupancySensor.setOccupancy(initialOcc);
}

void loop()
{
  // Monitor Zigbee connection status
  static bool wasConnected = true;
  bool isConnected = Zigbee.connected();

  if (isConnected != wasConnected)
  {
    if (isConnected)
    {
      Serial.println("Zigbee reconnected!");
    }
    else
    {
      Serial.println("Zigbee disconnected!");
    }
    wasConnected = isConnected;
  }

  // Handle PIR updates outside ISR with basic debounce (~150 ms)
  static uint32_t lastHandledMs = 0;
  if (g_pirChanged)
  {
    uint32_t now = millis();
    // Simple debounce: handle if 150ms passed since ISR raised the flag
    if (now - g_pirLastIsrMs >= 150 && now - lastHandledMs >= 150)
    {
      g_pirChanged = false;
      lastHandledMs = now;
      bool occ = digitalRead(PIR_PIN);
      Serial.printf("PIR debounced state: %s\n", occ ? "MOTION" : "NO MOTION");
      zbOccupancySensor.setOccupancy(occ);
      // Example periodic battery update (dummy). Real code should sample ADC.
      zbOccupancySensor.setBatteryPercentage(100);
      zbOccupancySensor.setBatteryVoltage(30); // 3.0V
    }

    // Report battery status periodically
    // zbOccupancySensor.setBatteryPercentage(100); // Assume full battery for testing
    // zbOccupancySensor.setBatteryVoltage(30);     // 3.0V
  }

  // Battery reporting every 5 minutes (for testing, set shorter interval if needed)

  delay(50);
}
