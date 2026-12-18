// Wi-Fi provisioning GATT service (same layout as TI's SimpleLink Connect demo)

#ifndef BLUETOOTH_PROVISIONING_H_
#define BLUETOOTH_PROVISIONING_H_

#include <stdint.h>

#define BLE_PROV_SVC_UUID16             (0xCC00U)  // Provisioning service
#define BLE_PROV_CHR_SSID_UUID16        (0xCC01U)  // SSID (write)
#define BLE_PROV_CHR_PASSWORD_UUID16    (0xCC02U)  // Password (write)
#define BLE_PROV_CHR_STATUS_UUID16      (0xCC03U)  // Connection status (read, notify)
#define BLE_PROV_CHR_SECURITY_UUID16    (0xCC04U)  // Security type (write)

#define BLE_PROV_STATUS_IDLE            (0x00U)    // No connection attempt
#define BLE_PROV_STATUS_START           (0x01U)    // Connecting
#define BLE_PROV_STATUS_SUCCESS         (0x02U)    // Connected
#define BLE_PROV_STATUS_FAILURE         (0x03U)    // Connection failed

#define BLE_PROV_SSID_MAX_LEN           32U        // Max SSID length in bytes
#define BLE_PROV_PASSWORD_MIN_LEN       8U         // Min password length for secured networks
#define BLE_PROV_PASSWORD_MAX_LEN       63U        // Max password length in bytes

#define BLE_PROV_CONNECT_TIMEOUT_MS     (20000U)   // Max wait for an IP address after new credentials
#define BLE_PROV_POLL_MS                (500U)     // Poll period while waiting for the IP address
#define BLE_PROV_TASK_PRIORITY          (5U)       // Provisioning task priority
#define BLE_PROV_TASK_STACK_SIZE        (2048U)    // Provisioning task stack size in bytes

int32_t BleProv_Init(void);  // Register the service and start the provisioning task; call before the NimBLE host task starts

#endif // BLUETOOTH_PROVISIONING_H_
