// Wi-Fi station (STA) mode initialization

#ifndef WIFI_CONFIG_H_
#define WIFI_CONFIG_H_

#include <stdint.h>
#include <stdbool.h>

#define WIFI_COUNTRY_DOMAIN     "00"                     // Regulatory domain ("00" = world wide)
#define WIFI_RECONNECT_DELAY_MS (5000U)                  // Delay before reconnecting
#define WIFI_DISCONNECT_TIMEOUT_MS (3000U)               // Max wait for the old link to drop
#define WIFI_SSID_MAX_LEN       (32U)                    // Max SSID length in bytes
#define WIFI_PASSWORD_MAX_LEN   (63U)                    // Max password length in bytes
#define WIFI_TASK_PRIORITY      (7U)                     // Wi-Fi task priority
#define WIFI_TASK_STACK_SIZE    (4096U)                  // Wi-Fi task stack size in bytes

int32_t Wifi_Init(void);         // Initialize Wi-Fi in station mode
int32_t Wifi_SetCredentials(const char *ssid, const char *password, uint8_t security);  // Replace credentials and reconnect
bool    Wifi_IsStarted(void);    // True once the Wi-Fi stack (and radio core) has started
bool    Wifi_IsConnected(void);  // True while connected to the access point
bool    Wifi_HasIp(void);        // True while an IP address is assigned

#endif // WIFI_CONFIG_H_
